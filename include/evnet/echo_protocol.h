#ifndef EVNET_ECHO_PROTOCOL_H
#define EVNET_ECHO_PROTOCOL_H

#include "evnet/net_io.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 回显协议：收到多少字节就原样回写多少字节，不做分帧与编码转换。
 * 回写失败时关闭连接，不在本层记录错误。
 */
void evnet_echo_on_data(void *user, evnet_netio_conn *conn, const unsigned char *data, size_t len);

/* 将 handler 初始化为只启用回显 on_data 回调，其余回调置空，user 设为传入值。 */
void evnet_echo_handler_init(evnet_netio_handler *handler, void *user);

#ifdef __cplusplus
}
#endif

#endif /* EVNET_ECHO_PROTOCOL_H */
