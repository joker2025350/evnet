#define _GNU_SOURCE

#include "evnet/net_io.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <unistd.h>

#define EVNET_NETIO_DEFAULT_BACKLOG 128
#define EVNET_NETIO_DEFAULT_MAX_EVENTS 64
#define EVNET_NETIO_DEFAULT_BUFFER_SIZE 4096
#define EVNET_NETIO_DEFAULT_MAX_CONNECTIONS 1024
#define EVNET_NETIO_OUT_INITIAL_CAP 1024

typedef enum evnet_netio_source_kind {
  EVNET_NETIO_SOURCE_LISTEN = 0,
  EVNET_NETIO_SOURCE_WAKE = 1,
  EVNET_NETIO_SOURCE_CONN = 2
} evnet_netio_source_kind;

/* epoll 事件通过 data.ptr 指向该结构，按首成员 kind 区分来源。 */
typedef struct evnet_netio_source {
  evnet_netio_source_kind kind;
} evnet_netio_source;

struct evnet_netio_conn {
  evnet_netio_source source; /* 必须为首成员 */
  evnet_netio_server *server;
  int fd;
  unsigned char *read_buf;
  unsigned char *out_buf;
  size_t out_cap;
  size_t out_off;
  size_t out_len;
  uint32_t armed_events;
  int closing;
  evnet_netio_conn *prev;
  evnet_netio_conn *next;
};

struct evnet_netio_server {
  evnet_netio_source listen_source;
  evnet_netio_source wake_source;
  int epfd;
  int listen_fd;
  int wake_fd;
  int max_events;
  uint16_t port;
  size_t buffer_size;
  size_t max_connections;
  size_t conn_count;
  evnet_netio_handler handler;
  evnet_netio_conn *head;
};

static void conn_unlink(evnet_netio_server *server, evnet_netio_conn *conn) {
  if (conn->prev != NULL) {
    conn->prev->next = conn->next;
  } else {
    server->head = conn->next;
  }
  if (conn->next != NULL) {
    conn->next->prev = conn->prev;
  }
  conn->prev = NULL;
  conn->next = NULL;
}

static void conn_link(evnet_netio_server *server, evnet_netio_conn *conn) {
  conn->prev = NULL;
  conn->next = server->head;
  if (server->head != NULL) {
    server->head->prev = conn;
  }
  server->head = conn;
}

static evnet_netio_conn *conn_create(evnet_netio_server *server, int fd) {
  evnet_netio_conn *conn = calloc(1, sizeof(*conn));
  if (conn == NULL) {
    return NULL;
  }
  conn->source.kind = EVNET_NETIO_SOURCE_CONN;
  conn->server = server;
  conn->fd = fd;
  conn->armed_events = EPOLLIN;
  return conn;
}

/* 销毁连接：先从 epoll 摘除并关闭描述符，再通知回调，最后释放内存。 */
static void conn_destroy(evnet_netio_server *server, evnet_netio_conn *conn) {
  conn->closing = 1;
  conn_unlink(server, conn);
  server->conn_count--;
  (void)epoll_ctl(server->epfd, EPOLL_CTL_DEL, conn->fd, NULL);
  close(conn->fd);
  if (server->handler.on_close != NULL) {
    server->handler.on_close(server->handler.user, conn);
  }
  free(conn->read_buf);
  free(conn->out_buf);
  free(conn);
}

/* 根据待发送数据量同步 epoll 关注的事件：有剩余数据时关注可写，否则只关注可读。 */
static int conn_arm(evnet_netio_conn *conn) {
  uint32_t want = EPOLLIN;
  struct epoll_event ev;
  if (conn->out_len > conn->out_off) {
    want |= EPOLLOUT;
  }
  if (want == conn->armed_events) {
    return 0;
  }
  memset(&ev, 0, sizeof(ev));
  ev.events = want;
  ev.data.ptr = &conn->source;
  if (epoll_ctl(conn->server->epfd, EPOLL_CTL_MOD, conn->fd, &ev) < 0) {
    return -1;
  }
  conn->armed_events = want;
  return 0;
}

/* 保证发送缓冲区还能容纳 extra 字节，必要时先搬移未发送数据再扩容。 */
static int conn_reserve_output(evnet_netio_conn *conn, size_t extra) {
  size_t pending = conn->out_len - conn->out_off;
  size_t need;
  size_t cap;
  unsigned char *buf;

  if (extra <= conn->out_cap - pending) {
    if (conn->out_off > 0) {
      memmove(conn->out_buf, conn->out_buf + conn->out_off, pending);
      conn->out_off = 0;
      conn->out_len = pending;
    }
    return 0;
  }
  if (extra > SIZE_MAX - pending) {
    errno = ENOMEM;
    return -1;
  }
  need = pending + extra;
  cap = conn->out_cap > 0 ? conn->out_cap : EVNET_NETIO_OUT_INITIAL_CAP;
  while (cap < need) {
    if (cap > SIZE_MAX / 2) {
      cap = need;
      break;
    }
    cap *= 2;
  }
  buf = realloc(conn->out_buf, cap);
  if (buf == NULL) {
    errno = ENOMEM;
    return -1;
  }
  if (conn->out_off > 0) {
    memmove(buf, buf + conn->out_off, pending);
  }
  conn->out_buf = buf;
  conn->out_cap = cap;
  conn->out_off = 0;
  conn->out_len = pending;
  return 0;
}

/* 尽可能发送队列中的数据，阻塞等价错误 EAGAIN 视为成功。 */
static int conn_flush(evnet_netio_conn *conn) {
  while (conn->out_off < conn->out_len) {
    size_t remaining = conn->out_len - conn->out_off;
    ssize_t n = send(conn->fd, conn->out_buf + conn->out_off, remaining, MSG_NOSIGNAL);
    if (n > 0) {
      conn->out_off += (size_t)n;
      continue;
    }
    if (n < 0 && errno == EINTR) {
      continue;
    }
    if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
      return 0;
    }
    return -1;
  }
  conn->out_off = 0;
  conn->out_len = 0;
  return 0;
}

/* 处理连接上的可读/可写事件；需要关闭时设置 closing，由事件循环统一销毁。 */
static void conn_handle_event(evnet_netio_server *server, evnet_netio_conn *conn,
                              uint32_t events) {
  if ((events & EPOLLIN) != 0 && conn->closing == 0) {
    if (conn->read_buf == NULL) {
      conn->read_buf = malloc(server->buffer_size);
      if (conn->read_buf == NULL) {
        conn->closing = 1;
        return;
      }
    }
    for (;;) {
      ssize_t n = recv(conn->fd, conn->read_buf, server->buffer_size, 0);
      if (n > 0) {
        if (server->handler.on_data != NULL) {
          server->handler.on_data(server->handler.user, conn, conn->read_buf, (size_t)n);
        }
        if (conn->closing != 0) {
          break;
        }
        continue;
      }
      if (n == 0) {
        conn->closing = 1;
        break;
      }
      if (errno == EINTR) {
        continue;
      }
      if (errno != EAGAIN && errno != EWOULDBLOCK) {
        conn->closing = 1;
      }
      break;
    }
  }
  if (conn->closing != 0) {
    return;
  }
  if ((events & EPOLLOUT) != 0) {
    if (conn_flush(conn) < 0) {
      conn->closing = 1;
      return;
    }
  }
  if (conn_arm(conn) < 0) {
    conn->closing = 1;
    return;
  }
  if ((events & (EPOLLERR | EPOLLHUP)) != 0) {
    conn->closing = 1;
  }
}

static void server_accept_clients(evnet_netio_server *server) {
  for (;;) {
    int fd = accept4(server->listen_fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    evnet_netio_conn *conn;
    struct epoll_event ev;

    if (fd < 0) {
      if (errno == EINTR || errno == ECONNABORTED) {
        continue;
      }
      return;
    }
    if (server->conn_count >= server->max_connections) {
      close(fd);
      continue;
    }
    conn = conn_create(server, fd);
    if (conn == NULL) {
      close(fd);
      continue;
    }
    memset(&ev, 0, sizeof(ev));
    ev.events = EPOLLIN;
    ev.data.ptr = &conn->source;
    if (epoll_ctl(server->epfd, EPOLL_CTL_ADD, fd, &ev) < 0) {
      close(fd);
      free(conn);
      continue;
    }
    conn_link(server, conn);
    server->conn_count++;
    if (server->handler.on_open != NULL) {
      server->handler.on_open(server->handler.user, conn);
    }
    if (conn->closing != 0) {
      conn_destroy(server, conn);
    }
  }
}

static void server_drain_wake(evnet_netio_server *server) {
  uint64_t value = 0;
  while (read(server->wake_fd, &value, sizeof(value)) > 0) {
  }
}

int evnet_netio_server_create(evnet_netio_server **out, const evnet_netio_config *config,
                              const evnet_netio_handler *handler) {
  evnet_netio_config cfg;
  evnet_netio_server *server;
  struct sockaddr_in addr;
  struct sockaddr_in bound;
  socklen_t bound_len = sizeof(bound);
  struct epoll_event ev;
  int saved_errno;

  if (out == NULL) {
    errno = EINVAL;
    return -1;
  }
  *out = NULL;
  memset(&cfg, 0, sizeof(cfg));
  if (config != NULL) {
    cfg = *config;
  }
  if (cfg.backlog <= 0) {
    cfg.backlog = EVNET_NETIO_DEFAULT_BACKLOG;
  }
  if (cfg.max_events <= 0) {
    cfg.max_events = EVNET_NETIO_DEFAULT_MAX_EVENTS;
  }
  if (cfg.buffer_size == 0) {
    cfg.buffer_size = EVNET_NETIO_DEFAULT_BUFFER_SIZE;
  }
  if (cfg.max_connections == 0) {
    cfg.max_connections = EVNET_NETIO_DEFAULT_MAX_CONNECTIONS;
  }

  server = calloc(1, sizeof(*server));
  if (server == NULL) {
    return -1;
  }
  server->epfd = -1;
  server->listen_fd = -1;
  server->wake_fd = -1;
  server->listen_source.kind = EVNET_NETIO_SOURCE_LISTEN;
  server->wake_source.kind = EVNET_NETIO_SOURCE_WAKE;
  server->max_events = cfg.max_events;
  server->buffer_size = cfg.buffer_size;
  server->max_connections = cfg.max_connections;
  if (handler != NULL) {
    server->handler = *handler;
  }

  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(cfg.port);
  if (cfg.bind_addr != NULL) {
    if (inet_pton(AF_INET, cfg.bind_addr, &addr.sin_addr) != 1) {
      errno = EINVAL;
      goto fail;
    }
  } else {
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
  }

  server->listen_fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if (server->listen_fd < 0) {
    goto fail;
  }
  {
    int reuse = 1;
    if (setsockopt(server->listen_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
      goto fail;
    }
  }
  if (bind(server->listen_fd, (const struct sockaddr *)&addr, sizeof(addr)) < 0) {
    goto fail;
  }
  if (listen(server->listen_fd, cfg.backlog) < 0) {
    goto fail;
  }
  if (getsockname(server->listen_fd, (struct sockaddr *)&bound, &bound_len) < 0) {
    goto fail;
  }
  server->port = ntohs(bound.sin_port);

  server->epfd = epoll_create1(EPOLL_CLOEXEC);
  if (server->epfd < 0) {
    goto fail;
  }
  server->wake_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (server->wake_fd < 0) {
    goto fail;
  }
  memset(&ev, 0, sizeof(ev));
  ev.events = EPOLLIN;
  ev.data.ptr = &server->listen_source;
  if (epoll_ctl(server->epfd, EPOLL_CTL_ADD, server->listen_fd, &ev) < 0) {
    goto fail;
  }
  ev.data.ptr = &server->wake_source;
  if (epoll_ctl(server->epfd, EPOLL_CTL_ADD, server->wake_fd, &ev) < 0) {
    goto fail;
  }
  *out = server;
  return 0;

fail:
  saved_errno = errno;
  if (server->wake_fd >= 0) {
    close(server->wake_fd);
  }
  if (server->epfd >= 0) {
    close(server->epfd);
  }
  if (server->listen_fd >= 0) {
    close(server->listen_fd);
  }
  free(server);
  errno = saved_errno;
  return -1;
}

int evnet_netio_server_local_port(const evnet_netio_server *server) {
  if (server == NULL) {
    errno = EINVAL;
    return -1;
  }
  return (int)server->port;
}

int evnet_netio_server_run(evnet_netio_server *server) {
  struct epoll_event *events;
  int rc = 0;
  int stop = 0;

  if (server == NULL) {
    errno = EINVAL;
    return -1;
  }
  events = calloc((size_t)server->max_events, sizeof(*events));
  if (events == NULL) {
    return -1;
  }
  while (stop == 0) {
    int n = epoll_wait(server->epfd, events, server->max_events, -1);
    int i;
    if (n < 0) {
      if (errno == EINTR) {
        continue;
      }
      rc = -1;
      break;
    }
    for (i = 0; i < n && stop == 0; i++) {
      evnet_netio_source *source = events[i].data.ptr;
      if (source->kind == EVNET_NETIO_SOURCE_LISTEN) {
        server_accept_clients(server);
      } else if (source->kind == EVNET_NETIO_SOURCE_WAKE) {
        server_drain_wake(server);
        stop = 1;
      } else {
        evnet_netio_conn *conn = (evnet_netio_conn *)source;
        conn_handle_event(server, conn, events[i].events);
        if (conn->closing != 0) {
          conn_destroy(server, conn);
        }
      }
    }
  }
  while (server->head != NULL) {
    conn_destroy(server, server->head);
  }
  free(events);
  return rc;
}

void evnet_netio_server_stop(evnet_netio_server *server) {
  uint64_t one = 1;
  if (server == NULL) {
    return;
  }
  if (write(server->wake_fd, &one, sizeof(one)) < 0) {
    /* 唤醒计数已饱和时事件循环仍会因旧计数被唤醒，无需额外处理 */
  }
}

void evnet_netio_server_destroy(evnet_netio_server *server) {
  if (server == NULL) {
    return;
  }
  while (server->head != NULL) {
    conn_destroy(server, server->head);
  }
  close(server->wake_fd);
  close(server->epfd);
  close(server->listen_fd);
  free(server);
}

int evnet_netio_conn_send(evnet_netio_conn *conn, const void *data, size_t len) {
  if (conn == NULL || (data == NULL && len > 0)) {
    errno = EINVAL;
    return -1;
  }
  if (conn->closing != 0) {
    errno = ECANCELED;
    return -1;
  }
  if (len == 0) {
    return 0;
  }
  if (conn_reserve_output(conn, len) < 0) {
    return -1;
  }
  memcpy(conn->out_buf + conn->out_len, data, len);
  conn->out_len += len;
  if (conn_flush(conn) < 0) {
    conn->closing = 1;
    return -1;
  }
  if (conn_arm(conn) < 0) {
    conn->closing = 1;
    return -1;
  }
  return 0;
}

void evnet_netio_conn_close(evnet_netio_conn *conn) {
  if (conn != NULL) {
    conn->closing = 1;
  }
}

int evnet_netio_conn_fd(const evnet_netio_conn *conn) {
  if (conn == NULL) {
    errno = EINVAL;
    return -1;
  }
  return conn->fd;
}
