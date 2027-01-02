#ifndef EVNET_NET_IO_H
#define EVNET_NET_IO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct evnet_netio_server evnet_netio_server;
typedef struct evnet_netio_conn evnet_netio_conn;

/* 服务端配置。零值字段使用默认值，由调用方填充后传入创建接口。 */
typedef struct evnet_netio_config {
  const char *bind_addr;   /* 点分十进制 IPv4 地址；NULL 表示监听 0.0.0.0 */
  uint16_t port;           /* 主机字节序端口；0 表示由内核分配临时端口 */
  int backlog;             /* listen 队列长度；<= 0 使用默认值 128 */
  int max_events;          /* 单次 epoll_wait 返回事件上限；<= 0 使用默认值 64 */
  size_t buffer_size;      /* 每连接接收缓冲区字节数；0 使用默认值 4096 */
  size_t max_connections;  /* 最大并发连接数；0 使用默认值 1024 */
} evnet_netio_config;

/*
 * 事件回调。所有回调都在事件循环所在线程中同步调用。
 * 回调可为 NULL；回调内只能操作当前回调传入的连接。
 */
typedef struct evnet_netio_handler {
  void *user; /* 透传指针，回调第一个参数原样返回 */
  void (*on_open)(void *user, evnet_netio_conn *conn);
  /* data 指向库内部读缓冲区，仅在回调执行期间有效，回调返回后不得继续引用 */
  void (*on_data)(void *user, evnet_netio_conn *conn, const unsigned char *data, size_t len);
  /* 每个已接受连接恰好触发一次；触发时底层描述符已关闭，回调中不得再发送数据 */
  void (*on_close)(void *user, evnet_netio_conn *conn);
} evnet_netio_handler;

/*
 * 创建并监听服务端，成功返回 0 并写出服务端对象，失败返回 -1 并设置 errno。
 * config 为 NULL 时全部使用默认值；handler 为 NULL 时不触发任何回调。
 */
int evnet_netio_server_create(evnet_netio_server **out, const evnet_netio_config *config,
                              const evnet_netio_handler *handler);

/* 返回实际监听端口（主机字节序），失败返回 -1 并设置 errno。 */
int evnet_netio_server_local_port(const evnet_netio_server *server);

/*
 * 运行事件循环直到调用 evnet_netio_server_stop。
 * 返回 0 表示正常停止，返回 -1 表示事件循环出错并设置 errno。
 * 返回前会关闭全部剩余连接并触发对应的 on_close。
 */
int evnet_netio_server_run(evnet_netio_server *server);

/*
 * 请求事件循环停止。可在其他线程或信号处理函数中调用；
 * 未进入 run 前调用时，run 会立即返回。
 */
void evnet_netio_server_stop(evnet_netio_server *server);

/* 释放服务端对象；如仍有未关闭连接会先关闭并触发 on_close。 */
void evnet_netio_server_destroy(evnet_netio_server *server);

/*
 * 向连接追加发送数据，数据先复制到连接发送队列，不阻塞调用方。
 * 只能在事件循环线程的回调中调用。成功返回 0；失败返回 -1 并设置 errno：
 * EINVAL 参数无效，ECANCELED 连接正在关闭，ENOMEM 发送队列扩容失败；
 * 底层 send 出错时返回 -1 并保留该 errno。
 */
int evnet_netio_conn_send(evnet_netio_conn *conn, const void *data, size_t len);

/* 请求关闭连接，未发送完的数据被丢弃；连接在本轮回调结束后关闭。 */
void evnet_netio_conn_close(evnet_netio_conn *conn);

/* 返回连接描述符，连接关闭后该值仅用作日志标识。 */
int evnet_netio_conn_fd(const evnet_netio_conn *conn);

#ifdef __cplusplus
}
#endif

#endif /* EVNET_NET_IO_H */
