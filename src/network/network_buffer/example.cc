#include "event_loop.h"
#include "tcp_connection.h"
#include "tcp_server.h"
#include <iostream>

// 最小回显示例：每收到一行文本即原样回发
int main() {
  EventLoop evloop;
  TcpServer server(evloop);

  server.Start(8989, [](TcpConn::Ptr conn) {
    std::cout << "New connection established" << std::endl;

    conn->SetReadCallback([conn]() {
      std::cout << "Received: " << conn->GetDataUntilCrLf() << std::endl;
      conn->Send("Hello World!\r\n", 15);
    });
  });

  evloop.Run();
  return 0;
}
