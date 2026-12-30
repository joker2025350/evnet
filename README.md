# evnet

面向 Linux 的 C/C++ 网络与并发基础库，基于 epoll 与 Reactor 模式构建。

当前包含 network I/O、Reactor、协程、线程池、内存池、MySQL 连接池、同步原语与死锁诊断组件，后续将补充其他并发同步与诊断模块。

## 组件

| 路径 | 说明 |
|---|---|
| `src/network/buffer` | 环形缓冲区、链式缓冲区与缓冲区驱动的 Reactor 服务端 |
| `src/network/io` | 网络 I/O 模型与 TCP echo 服务端 |
| `src/network/network_buffer` | 基于事件循环与消息缓冲区的 TCP 服务端源码 |
| `src/network/reactor` | 基于 epoll 的 Reactor 服务端，含 HTTP 与 WebSocket 处理 |
| `src/network/timer` | 基于超时时刻有序表的定时器，与事件循环的 `epoll_wait` 超时联动 |
| `src/network/timers` | 最小堆、红黑树、跳表与时间轮等独立定时器实现 |
| `src/coroutine` | 协程上下文切换、I/O 钩子与异步 DNS 客户端 |
| `src/diag/deadlock` | 通过挂钩 `pthread_mutex_lock`/`pthread_mutex_unlock` 维护等待图并检测环路的死锁检测器 |
| `src/pool/thread_pool` | 固定线程数的工作线程池与阻塞队列 |
| `src/pool/memory_pool` | 分块内存池，支持小块切片分配、大块独立分配与整体重置 |
| `src/pool/mysql_conn_pool` | 基于 MySQL C++ Connector 的异步连接池与查询回调 |
| `src/sync/atomic_lock` | 原子操作封装、自旋锁与无锁跳表 |
| `src/sync/queue` | 阻塞队列、单生产者多消费者无锁队列、消息队列与环形缓冲区 |
| `src/client` | 多端口 epoll 压测客户端 |

## 目录结构

```text
.
├── src/
│   ├── client/
│   ├── coroutine/
│   ├── diag/
│   │   └── deadlock/
│   ├── network/
│   │   ├── buffer/
│   │   │   ├── chain_buffer/
│   │   │   └── ring_buffer/
│   │   ├── io/
│   │   ├── network_buffer/
│   │   ├── reactor/
│   │   ├── timer/
│   │   └── timers/
│   ├── pool/
│   │   ├── memory_pool/
│   │   ├── mysql_conn_pool/
│   │   └── thread_pool/
│   └── sync/
│       ├── atomic_lock/
│       └── queue/
├── LICENSE
└── README.md
```

## 许可证

[MIT](LICENSE)
