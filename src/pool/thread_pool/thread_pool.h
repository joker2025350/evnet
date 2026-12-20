#pragma once

#include <thread>
#include <functional>
#include <memory>
#include <vector>

// 前置声明
// blockingqueue 仅仅只能用作指针或引用

template <typename T>
class BlockingQueue;

class ThreadPool {
public:
    // 初始化线程池
    explicit ThreadPool(int threads_num);

    // 停止线程池
    ~ThreadPool();

    // 发布任务到线程池
    void Post(std::function<void()> task);

private:
    void Worker();
    std::unique_ptr<BlockingQueue<std::function<void()>>> task_queue_;
    std::vector<std::thread> workers_;
};