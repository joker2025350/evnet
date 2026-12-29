#include <sys/epoll.h>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <utility>

using namespace std;

struct TimerNodeBase {
  time_t expire;
  int64_t id;
};

struct TimerNode : public TimerNodeBase {
  using Callback = std::function<void(const TimerNode &node)>;
  Callback func;
  TimerNode(int64_t node_id, time_t node_expire, Callback cb) : func(std::move(cb)) {
    this->expire = node_expire;
    this->id = node_id;
  }
};

bool operator<(const TimerNodeBase &lhd, const TimerNodeBase &rhd) {
  if (lhd.expire < rhd.expire)
    return true;
  else if (lhd.expire > rhd.expire)
    return false;
  return lhd.id < rhd.id;
}

class Timer {
public:
  static time_t GetTick() {
    auto sc = chrono::time_point_cast<chrono::milliseconds>(chrono::steady_clock::now());
    auto temp = chrono::duration_cast<chrono::milliseconds>(sc.time_since_epoch());
    return temp.count();
  }

  TimerNodeBase AddTimer(time_t msec, TimerNode::Callback func) {
    time_t expire = GetTick() + msec;
    if (timeouts.empty() || expire <= timeouts.crbegin()->expire) {
      auto pairs = timeouts.emplace(GenID(), expire, std::move(func));
      return static_cast<TimerNodeBase>(*pairs.first);
    }
    auto ele = timeouts.emplace_hint(timeouts.crbegin().base(), GenID(), expire, std::move(func));
    return static_cast<TimerNodeBase>(*ele);
  }

  bool DelTimer(TimerNodeBase &node) {
    auto iter = timeouts.find(node);
    if (iter != timeouts.end()) {
      timeouts.erase(iter);
      return true;
    }
    return false;
  }

  void HandleTimer(time_t now) {
    auto iter = timeouts.begin();
    while (iter != timeouts.end() && iter->expire <= now) {
      iter->func(*iter);
      iter = timeouts.erase(iter);
    }
  }

  time_t TimeToSleep() {
    auto iter = timeouts.begin();
    if (iter == timeouts.end()) {
      return -1;
    }
    time_t diss = iter->expire - GetTick();
    return diss > 0 ? diss : 0;
  }

private:
  static int64_t GenID() { return gid++; }
  static int64_t gid;
  set<TimerNode, std::less<>> timeouts;
};
int64_t Timer::gid = 0;

int main() {
  int epfd = epoll_create(1);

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
  epoll_event ev[64] = {};

  while (true) {
    int n = epoll_wait(epfd, ev, 64, static_cast<int>(timer->TimeToSleep()));
    time_t now = Timer::GetTick();
    for (int k = 0; k < n; k++) {
    }
    /* 处理定时事件 */
    timer->HandleTimer(now);
  }

  return 0;
}
