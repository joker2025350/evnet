#include "blocking_queue.h"
#include "thread_pool.h"

#include <memory>

ThreadPool::ThreadPool(int threads_num) {
    task_queue_ = std::make_unique<BlockingQueue<std::function<void()>>>();
    for (int i = 0; i < threads_num; ++i) {
        workers_.emplace_back([this] {Worker();});
    }
}

ThreadPool::~ThreadPool() {
    task_queue_->Cancel();
    for(auto &worker : workers_) {
        if (worker.joinable())
            worker.join();
    }
}

void ThreadPool::Post(std::function<void()> task) {
    task_queue_->Push(task);
}

void ThreadPool::Worker() {
    while (true) {
        std::function<void()> task;
        if (!task_queue_->Pop(task)) {
            break;
        }
        task();
    }
}