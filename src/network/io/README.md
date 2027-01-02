# network-io

基于 epoll 的单线程非阻塞 TCP 服务端，负责连接管理与读写事件分发，协议处理通过回调注入。

## 功能特性

- 水平触发的 epoll 事件循环，监听描述符、唤醒描述符与连接共用同一循环
- 全部描述符设置为 `O_NONBLOCK` 与 `O_CLOEXEC`，`accept` 使用 `accept4` 原子设置
- 每个连接维护独立接收缓冲区与发送队列，`send` 部分写入或遇到 `EAGAIN` 时缓存剩余数据并注册 `EPOLLOUT`
- 所有配置（监听地址、端口、backlog、事件上限、缓冲区大小、连接上限）由调用方通过配置结构传入，无全局可变状态
- 库代码不向标准输出打印内容，错误通过返回值与 `errno` 表达
- 提供回显协议作为回调实现示例，I/O 模型与协议、业务互不耦合

## 快速开始

```c
#include "evnet/echo_protocol.h"

evnet_netio_config config = {0};
config.port = 2000;

evnet_netio_handler handler;
evnet_echo_handler_init(&handler, NULL);

evnet_netio_server *server = NULL;
if (evnet_netio_server_create(&server, &config, &handler) < 0) {
  /* 处理错误，errno 给出原因 */
}
evnet_netio_server_run(server);
evnet_netio_server_destroy(server);
```

命令行示例：

```sh
make
./build/examples/network_io_echo 2000
```

## 目录结构

```text
include/evnet/
├── net_io.h          I/O 模型公共接口
└── echo_protocol.h   回显协议接口
src/network/io/
├── net_io.c          epoll 事件循环与连接管理
└── echo_protocol.c   回显协议回调
examples/
└── network_io_echo.c 命令行回显服务端
```

## 公共接口

- `evnet_netio_config`：监听地址、端口、`backlog`、单次事件上限、接收缓冲区大小、最大连接数
- `evnet_netio_handler`：`on_open`、`on_data`、`on_close` 三个回调与透传指针 `user`
- `evnet_netio_server_create` / `evnet_netio_server_run` / `evnet_netio_server_stop` / `evnet_netio_server_destroy`
- `evnet_netio_server_local_port`：返回实际监听端口，端口传入 0 时用于查询内核分配的端口
- `evnet_netio_conn_send` / `evnet_netio_conn_close` / `evnet_netio_conn_fd`
- `evnet_echo_handler_init`：将处理器初始化为回显协议

## 构建与示例

```sh
make            # 默认构建
make strict     # 加严告警构建，输出到 build/strict
make clean
```

## 设计说明

### 线程模型

事件循环为单线程，全部回调在 `evnet_netio_server_run` 所在线程同步调用。`evnet_netio_conn_send`、`evnet_netio_conn_close` 只能在该线程的回调中调用，不需要额外加锁。`evnet_netio_server_stop` 通过向 `eventfd` 写入计数唤醒阻塞在 `epoll_wait` 的循环，可在其他线程或信号处理函数中调用。

### 生命周期约定

- `on_data` 的 `data` 指向库内部接收缓冲区，仅在回调执行期间有效。
- `evnet_netio_conn_send` 立即复制数据，调用方可在返回后复用原缓冲区。
- 调用 `evnet_netio_conn_close` 后丢弃未发送数据，连接在本轮回调结束后销毁，随后触发 `on_close`。
- 每个已接受连接恰好触发一次 `on_close`；`evnet_netio_server_run` 返回前会关闭剩余连接并触发回调。

### 限制

- 仅支持 IPv4 TCP，单事件循环线程，连接数受 `max_connections` 限制。
- `accept4` 返回描述符耗尽等错误时直接结束本轮 accept，不记录错误也不退避。
- 发送队列无上限，对端长期不读取时内存随待发送数据增长。

## 许可证

[MIT](../../../LICENSE)
