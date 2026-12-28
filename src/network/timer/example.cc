#include "event_loop.h"
#include "tcp_connection.h"
#include "tcp_server.h"
#include "timer.h"

#include <iostream>

int main() {
  EventLoop evloop;
  TcpServer server(evloop);

  server.Start(8989, [](TcpConn::Ptr conn) {
    std::cout << "新连接建立" << std::endl;
    conn->SetReadCallback([conn]() {
      std::cout << "收到: " << conn->GetDataUntilCrLf() << std::endl;
      conn->Send("Hello World!\r\n", 15);
      Timer::GetInstance()->AddTimeout(1000, [conn]() {
        std::cout << "1 秒定时到期" << std::endl;
        conn->Send("Hello after 1 second!\r\n", 24);
      });
    });
  });

  evloop.Run();
  return 0;
}
