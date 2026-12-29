#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <utility>

using namespace std;

struct TimerNodeBase {
  time_t expire;
  uint64_t id;
};

struct TimerNode : public TimerNodeBase {
  using Callback = std::function<void(const TimerNode &node)>;
  Callback func;
  TimerNode(uint64_t node_id, time_t node_expire, Callback cb) : func(std::move(cb)) {
    this->expire = node_expire;
    this->id = node_id;
  }
};

bool operator<(const TimerNodeBase &lhd, const TimerNodeBase &rhd) {
  if (lhd.expire < rhd.expire) {
    return true;
  } else if (lhd.expire > rhd.expire) {
    return false;
  } else
    return lhd.id < rhd.id;
}

class Timer {
public:
  static inline time_t GetTick() {
    return chrono::duration_cast<chrono::milliseconds>(
               chrono::steady_clock::now().time_since_epoch())
        .count();
  }

  TimerNodeBase AddTimer(int msec, TimerNode::Callback func) {
    time_t expire = GetTick() + msec;
    if (timeouts.empty() || expire <= timeouts.crbegin()->expire) {
      auto pairs = timeouts.emplace(GenID(), expire, std::move(func));
      return static_cast<TimerNodeBase>(*pairs.first);
    }
    auto ele = timeouts.emplace_hint(timeouts.crbegin().base(), GenID(), expire, std::move(func));
    return static_cast<TimerNodeBase>(*ele);
  }

  void DelTimer(TimerNodeBase &node) {
    auto iter = timeouts.find(node);
    if (iter != timeouts.end())
      timeouts.erase(iter);
  }

  void HandleTimer(time_t now) {
    auto iter = timeouts.begin();
    while (iter != timeouts.end() && iter->expire <= now) {
      iter->func(*iter);
      iter = timeouts.erase(iter);
    }
  }

public:
  virtual void UpdateTimerfd(const int fd) {
    struct timespec abstime;
    auto iter = timeouts.begin();
    if (iter != timeouts.end()) {
      abstime.tv_sec = iter->expire / 1000;
      abstime.tv_nsec = (iter->expire % 1000) * 1000000;
    } else {
      abstime.tv_sec = 0;
      abstime.tv_nsec = 0;
    }
    struct itimerspec its;
    its.it_interval.tv_sec = 0;
    its.it_interval.tv_nsec = 0;
    its.it_value = abstime;
    timerfd_settime(fd, TFD_TIMER_ABSTIME, &its, nullptr);
  }

private:
  static inline uint64_t GenID() { return gid++; }
  static uint64_t gid;

  set<TimerNode, std::less<>> timeouts;
};
uint64_t Timer::gid = 0;

int main() {
  int epfd = epoll_create(1);

  int timerfd = timerfd_create(CLOCK_MONOTONIC, 0);
  struct epoll_event ev = {};
  ev.events = static_cast<uint32_t>(EPOLLIN | EPOLLET);
  epoll_ctl(epfd, EPOLL_CTL_ADD, timerfd, &ev);

  unique_ptr<Timer> timer = make_unique<Timer>();
  int i = 0;
  timer->AddTimer(1000, [&](const TimerNode &timer_node) {
    cout << Timer::GetTick() << " 节点 id:" << timer_node.id << " 触发次数:" << ++i << endl;
  });

  timer->AddTimer(1000, [&](const TimerNode &timer_node) {
    cout << Timer::GetTick() << " 节点 id:" << timer_node.id << " 触发次数:" << ++i << endl;
  });

  timer->AddTimer(3000, [&](const TimerNode &timer_node) {
    cout << Timer::GetTick() << " 节点 id:" << timer_node.id << " 触发次数:" << ++i << endl;
  });

  auto node = timer->AddTimer(2100, [&](const TimerNode &timer_node) {
    cout << Timer::GetTick() << " 节点 id:" << timer_node.id << " 触发次数:" << ++i << endl;
  });
  timer->DelTimer(node);

  cout << "当前时间:" << Timer::GetTick() << endl;

  struct epoll_event evs[64] = {};
  while (true) {
    timer->UpdateTimerfd(timerfd);
    int n = epoll_wait(epfd, evs, 64, -1);
    time_t now = Timer::GetTick();
    for (int k = 0; k < n; k++) {
      // 此处处理网络事件
    }
    timer->HandleTimer(now);
  }
  epoll_ctl(epfd, EPOLL_CTL_DEL, timerfd, &ev);
  close(timerfd);
  close(epfd);
  return 0;
}
