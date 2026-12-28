#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <utility>

// 定时器节点：保存绝对超时时刻与到期回调，由 Timer 持有并在销毁时释放
class TimerNode {
public:
  friend class Timer;

  TimerNode(uint64_t timeout, std::function<void()> callback)
      : timeout_(timeout), callback_(std::move(callback)) {}

private:
  uint64_t timeout_;
  std::function<void()> callback_;
};

// 定时器：以超时时刻升序维护节点，配合 epoll_wait 的超时参数驱动到期回调
class Timer {
public:
  static Timer *GetInstance() {
    static Timer instance;
    return &instance;
  }

  // 单调时钟的毫秒时间戳
  static uint64_t GetCurrentTime() {
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
  }

  // 添加延时 diff 毫秒的定时任务，返回节点指针，可用于 DelTimeout
  TimerNode *AddTimeout(uint64_t diff, std::function<void()> cb) {
    auto *node = new TimerNode(GetCurrentTime() + diff, std::move(cb));
    if (timer_map_.empty() || node->timeout_ < timer_map_.rbegin()->first) {
      auto it = timer_map_.insert(std::make_pair(node->timeout_, node));
      return it->second;
    }
    auto it = timer_map_.emplace_hint(timer_map_.crbegin().base(),
                                      std::make_pair(node->timeout_, node));
    return it->second;
  }

  // 取消未到期的定时任务，节点由调用方释放
  void DelTimeout(TimerNode *node) {
    auto it = timer_map_.equal_range(node->timeout_);
    for (auto iter = it.first; iter != it.second; ++iter) {
      if (iter->second == node) {
        timer_map_.erase(iter);
        break;
      }
    }
  }

  // 距最近一个定时任务到期的毫秒数，无任务返回 -1，已到期返回 0
  int WaitTime() {
    auto iter = timer_map_.begin();
    if (iter == timer_map_.end()) {
      return -1;
    }
    uint64_t now = GetCurrentTime();
    if (iter->first <= now) {
      return 0;
    }
    uint64_t diff = iter->first - now;
    const uint64_t max_wait = static_cast<uint64_t>(std::numeric_limits<int>::max());
    return static_cast<int>(diff > max_wait ? max_wait : diff);
  }

  // 依次执行所有已到期任务的回调，并移除对应节点
  void HandleTimeout() {
    auto iter = timer_map_.begin();
    while (iter != timer_map_.end() && iter->first <= GetCurrentTime()) {
      iter->second->callback_();
      iter = timer_map_.erase(iter);
    }
  }

private:
  std::multimap<uint64_t, TimerNode *> timer_map_;

  Timer() = default;
  Timer(const Timer &) = delete;
  Timer &operator=(const Timer &) = delete;
  Timer(Timer &&) = delete;
  Timer &operator=(Timer &&) = delete;

  ~Timer() {
    for (auto &pair : timer_map_) {
      delete pair.second;
    }
  }
};
