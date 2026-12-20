# evnet

面向 Linux 的 C/C++ 网络与并发基础库，基于 epoll 与 Reactor 模式构建。

当前包含 network I/O、Reactor、协程与线程池组件，后续将补充其他池式资源、并发同步与诊断模块。

## 组件

| 路径 | 说明 |
|---|---|
| `src/network/io` | 网络 I/O 模型与 TCP echo 服务端 |
| `src/network/reactor` | 基于 epoll 的 Reactor 服务端，含 HTTP 与 WebSocket 处理 |
| `src/coroutine` | 协程上下文切换、I/O 钩子与异步 DNS 客户端 |
| `src/pool/thread_pool` | 固定线程数的工作线程池与阻塞队列 |
| `src/client` | 多端口 epoll 压测客户端 |

## 目录结构

```text
.
├── src/
│   ├── client/
│   ├── coroutine/
│   ├── network/
│   │   ├── io/
│   │   └── reactor/
│   └── pool/
│       └── thread_pool/
├── LICENSE
└── README.md
```

## 许可证

[MIT](LICENSE)
