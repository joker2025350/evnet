# evnet

面向 Linux 的 C/C++ 网络与并发基础库，以 epoll 与 Reactor 模式为核心。

## 特性与适用场景

- 网络 I/O：epoll 事件循环、连接管理、非阻塞读写与发送队列
- 协议与组件：缓冲设计、定时器、Reactor 服务端、协程异步 I/O
- 并发设施：线程池、内存池、MySQL 连接池、原子操作、自旋锁与无锁队列
- 诊断工具：互斥锁死锁检测与内存泄漏检测
- 适用于 Linux 下的网络服务与并发基础组件学习、原型开发与复用

## 组件

| 路径 | 说明 |
|---|---|
| [src/network/io](src/network/io/README.md) | 基于 epoll 的非阻塞 TCP 服务端与回显协议 |
| [src/network/buffer](src/network/buffer) | 环形缓冲区、链式缓冲区与缓冲区驱动的 Reactor 服务端 |
| [src/network/network_buffer](src/network/network_buffer) | 基于事件循环与消息缓冲区的 TCP 服务端 |
| [src/network/reactor](src/network/reactor) | 基于 epoll 的 Reactor 服务端，含 HTTP 与 WebSocket 处理 |
| [src/network/timer](src/network/timer) | 基于超时时刻有序表的定时器，与事件循环 `epoll_wait` 超时联动 |
| [src/network/timers](src/network/timers) | 最小堆、红黑树、跳表与时间轮等独立定时器实现 |
| [src/coroutine](src/coroutine) | 协程上下文切换、I/O 钩子与异步 DNS 客户端 |
| [src/diag/deadlock](src/diag/deadlock) | 通过挂钩 `pthread_mutex_lock`/`pthread_mutex_unlock` 维护等待图并检测环路的死锁检测器 |
| [src/pool/thread_pool](src/pool/thread_pool) | 固定线程数的工作线程池与阻塞队列 |
| [src/pool/memory_pool](src/pool/memory_pool) | 分块内存池，支持小块切片分配、大块独立分配与整体重置 |
| [src/pool/mysql_conn_pool](src/pool/mysql_conn_pool) | 基于 MySQL C++ Connector 的异步连接池与查询回调 |
| [src/sync/atomic_lock](src/sync/atomic_lock) | 原子操作封装、自旋锁与无锁跳表 |
| [src/sync/queue](src/sync/queue) | 阻塞队列、单生产者多消费者无锁队列、消息队列与环形缓冲区 |
| [src/client](src/client) | 多端口 epoll 压测客户端 |

## 目录结构

```text
.
├── include/evnet/          公共头文件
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
├── examples/               最小可运行示例
├── Makefile
├── LICENSE
└── README.md
```

## 快速开始

```sh
make
./build/examples/network_io_echo 2000
```

`make` 生成静态库 `build/libevnet.a` 与示例程序；`make strict` 使用加严告警选项在 `build/strict` 下重新构建。

## 平台与依赖

- 平台：Linux，内核需支持 `epoll`、`eventfd`、`accept4`
- 工具链：gcc 或 clang，C11 编译器；Make 与 ar
- 其他组件依赖见各自目录说明

## 文档

- 组件说明见各组件目录下的 `README.md`
- [network-io 组件文档](src/network/io/README.md)

## 许可证

[MIT](LICENSE)
