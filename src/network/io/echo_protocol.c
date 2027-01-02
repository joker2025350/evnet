#include "evnet/echo_protocol.h"

void evnet_echo_on_data(void *user, evnet_netio_conn *conn, const unsigned char *data, size_t len) {
  (void)user;
  if (evnet_netio_conn_send(conn, data, len) < 0) {
    evnet_netio_conn_close(conn);
  }
}

void evnet_echo_handler_init(evnet_netio_handler *handler, void *user) {
  if (handler == NULL) {
    return;
  }
  handler->user = user;
  handler->on_open = NULL;
  handler->on_data = evnet_echo_on_data;
  handler->on_close = NULL;
}
