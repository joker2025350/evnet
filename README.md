# evnet

面向 Linux 的 C/C++ 网络与并发基础库，基于 epoll 与 Reactor 模式构建。

当前包含 network I/O 与 Reactor 组件，后续将补充网络、池式资源、并发同步与诊断模块。

## 组件

| 路径 | 说明 |
|---|---|
| `src/network/io` | 网络 I/O 模型与 TCP echo 服务端 |
| `src/network/reactor` | 基于 epoll 的 Reactor 服务端，含 HTTP 与 WebSocket 处理 |
| `src/client` | 多端口 epoll 压测客户端 |

## 目录结构

```text
.
├── src/
│   ├── client/
│   └── network/
│       ├── io/
│       └── reactor/
├── LICENSE
└── README.md
```

## 许可证

[MIT](LICENSE)
