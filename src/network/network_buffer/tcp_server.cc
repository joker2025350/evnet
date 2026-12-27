#include "tcp_server.h"
#include "event_loop.h"
#include "tcp_connection.h"
#include <cerrno>
#include <cstdint>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

TcpServer::TcpServer(EventLoop &evloop)
    : evloop_(evloop), listen_fd_(-1) {
}

TcpServer::~TcpServer() {
  if (listen_fd_ != -1) {
    evloop_.DelEvent(listen_fd_);
    close(listen_fd_);
  }
}

void TcpServer::Start(uint16_t port, NewConnCallback cb) {
  new_conn_cb_ = cb;
  listen_fd_ = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
  if (listen_fd_ == -1) {
    std::cerr << "socket error: " << errno << std::endl;
    return;
  }

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = INADDR_ANY;
  addr.sin_port = htons(port);

  int opt = 1;
  if (setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt,
                 static_cast<socklen_t>(sizeof(opt))) == -1) {
    std::cerr << "setsockopt error: " << errno << std::endl;
    close(listen_fd_);
    return;
  }
  if (setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEPORT, &opt,
                 static_cast<socklen_t>(sizeof(opt))) == -1) {
    std::cerr << "setsockopt error: " << errno << std::endl;
    close(listen_fd_);
    return;
  }

  if (::bind(listen_fd_, reinterpret_cast<sockaddr *>(&addr),
             static_cast<socklen_t>(sizeof(addr))) == -1) {
    std::cerr << "bind error: " << errno << std::endl;
    close(listen_fd_);
    return;
  }

  if (::listen(listen_fd_, SOMAXCONN) == -1) {
    std::cerr << "listen error: " << errno << std::endl;
    close(listen_fd_);
    return;
  }

  accept_handler_ = [this](uint32_t events) { HandleAccept(events); };
  evloop_.AddEvent(listen_fd_, static_cast<uint32_t>(EPOLLIN), &accept_handler_);
  std::cout << "Server started on port " << port << std::endl;
}

void TcpServer::HandleAccept(uint32_t events) {
  (void)events;
  sockaddr_in client_addr{};
  socklen_t len = static_cast<socklen_t>(sizeof(client_addr));
  int conn_fd = ::accept4(listen_fd_, reinterpret_cast<sockaddr *>(&client_addr), &len,
                          SOCK_NONBLOCK);
  if (conn_fd == -1) {
    return;
  }

  auto conn = std::make_shared<TcpConn>(conn_fd, evloop_);
  if (new_conn_cb_) {
    new_conn_cb_(conn);
  }
}
