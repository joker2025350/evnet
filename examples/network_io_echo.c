#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "evnet/echo_protocol.h"
#include "evnet/net_io.h"

static evnet_netio_server *g_server = NULL;

static void on_signal(int signo) {
  (void)signo;
  if (g_server != NULL) {
    evnet_netio_server_stop(g_server);
  }
}

static void on_open(void *user, evnet_netio_conn *conn) {
  (void)user;
  printf("连接建立: fd=%d\n", evnet_netio_conn_fd(conn));
}

static void on_close(void *user, evnet_netio_conn *conn) {
  (void)user;
  printf("连接关闭: fd=%d\n", evnet_netio_conn_fd(conn));
}

static int parse_port(const char *text, uint16_t *port) {
  char *end = NULL;
  unsigned long value;
  errno = 0;
  value = strtoul(text, &end, 10);
  if (errno != 0 || end == text || *end != '\0' || value == 0 || value > 65535UL) {
    return -1;
  }
  *port = (uint16_t)value;
  return 0;
}

int main(int argc, char **argv) {
  uint16_t port = 2000;
  evnet_netio_config config;
  evnet_netio_handler handler;
  evnet_netio_server *server = NULL;
  struct sigaction sa;
  int rc;

  if (argc > 2) {
    fprintf(stderr, "用法: %s [端口]\n", argv[0]);
    return 1;
  }
  if (argc == 2 && parse_port(argv[1], &port) < 0) {
    fprintf(stderr, "无效端口: %s\n", argv[1]);
    return 1;
  }

  memset(&config, 0, sizeof(config));
  config.port = port;
  evnet_echo_handler_init(&handler, NULL);
  handler.on_open = on_open;
  handler.on_close = on_close;

  if (evnet_netio_server_create(&server, &config, &handler) < 0) {
    fprintf(stderr, "创建服务端失败: %s\n", strerror(errno));
    return 1;
  }
  g_server = server;
  printf("监听端口: %d\n", evnet_netio_server_local_port(server));
  fflush(stdout);

  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = on_signal;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGINT, &sa, NULL);
  sigaction(SIGTERM, &sa, NULL);

  rc = evnet_netio_server_run(server);
  if (rc < 0) {
    fprintf(stderr, "事件循环失败: %s\n", strerror(errno));
  }
  evnet_netio_server_destroy(server);
  g_server = NULL;
  return rc < 0 ? 1 : 0;
}
