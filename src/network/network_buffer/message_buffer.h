#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <errno.h>
#include <sys/uio.h>
#include <utility>
#include <vector>

// 消息缓冲区：以读写下标维护连续内存，支持免搬移写入与按行解析
class MessageBuffer {
public:
  MessageBuffer() : rpos_(0), wpos_(0) {
    buffer_.resize(4096);
  }

  explicit MessageBuffer(std::size_t size) : rpos_(0), wpos_(0) {
    buffer_.resize(size);
  }

  // 不允许拷贝
  MessageBuffer(const MessageBuffer &) = delete;
  MessageBuffer &operator=(const MessageBuffer &) = delete;

  // 允许移动
  MessageBuffer(MessageBuffer &&other) noexcept
      : buffer_(std::move(other.buffer_)), rpos_(other.rpos_), wpos_(other.wpos_) {
    other.rpos_ = 0;
    other.wpos_ = 0;
  }

  MessageBuffer &operator=(MessageBuffer &&other) noexcept {
    if (this != &other) {
      buffer_ = std::move(other.buffer_);
      rpos_ = other.rpos_;
      wpos_ = other.wpos_;
      other.rpos_ = 0;
      other.wpos_ = 0;
    }
    return *this;
  }

  uint8_t *GetBasePointer() {
    return buffer_.data();
  }

  uint8_t *GetReadPointer() {
    return buffer_.data() + rpos_;
  }

  uint8_t *GetWritePointer() {
    return buffer_.data() + wpos_;
  }

  void ReadCompleted(std::size_t size) {
    rpos_ += size;
  }

  void WriteCompleted(std::size_t size) {
    wpos_ += size;
  }

  std::size_t GetActiveSize() const {
    return wpos_ - rpos_;
  }

  std::size_t GetFreeSize() const {
    return buffer_.size() - wpos_;
  }

  std::size_t GetBufferSize() const {
    return buffer_.size();
  }

  // 将未读数据前移，释放读下标之前的空间
  void Normalize() {
    if (rpos_ > 0) {
      std::memmove(buffer_.data(), buffer_.data() + rpos_, GetActiveSize());
      wpos_ -= rpos_;
      rpos_ = 0;
    }
  }

  // 保证可写空间不少于 size 字节
  void EnsureFreeSpace(std::size_t size) {
    if (GetBufferSize() - GetActiveSize() < size) {
      Normalize();
      buffer_.resize(buffer_.size() + std::max(size, buffer_.size() / 2));
    } else if (GetFreeSize() < size) {
      Normalize();
    }
  }

  // 向缓冲区尾部追加数据
  void Write(const uint8_t *data, std::size_t size) {
    if (size > 0) {
      EnsureFreeSpace(size);
      std::memcpy(GetWritePointer(), data, size);
      WriteCompleted(size);
    }
  }

  std::pair<uint8_t *, std::size_t> GetAllData() {
    return {GetReadPointer(), GetActiveSize()};
  }

  // 获取第一个 \r\n 之前的数据的指针和大小（若未找到返回 nullptr 和 0）
  std::pair<uint8_t *, std::size_t> GetDataUntilCRLF() {
    uint8_t *data = GetReadPointer();
    std::size_t active_size = GetActiveSize();
    for (std::size_t i = 0; i < active_size - 1; ++i) {
      if (data[i] == '\r' && data[i + 1] == '\n') {
        return {data, i}; // 数据长度为 i，不包含 \r\n
      }
    }
    return {nullptr, 0}; // 未找到
  }

  // 使用 readv 将数据直接读入缓冲区，超出可写空间的部分经栈上临时区转入
  int Recv(int fd, int *err) {
    char extra[65535];
    struct iovec iov[2];
    iov[0].iov_base = GetWritePointer();
    iov[0].iov_len = GetFreeSize();
    iov[1].iov_base = extra;
    iov[1].iov_len = sizeof(extra);
    ssize_t n = readv(fd, iov, 2);
    if (n < 0) {
      *err = errno;
      return static_cast<int>(n);
    } else if (n == 0) {
      *err = ECONNRESET;
      return 0;
    }
    std::size_t received = static_cast<std::size_t>(n);
    if (received <= GetFreeSize()) {
      WriteCompleted(received);
      return static_cast<int>(received);
    } else {
      // GetFreeSize() 会被 WriteCompleted() 更新，extra_size 需要提前计算
      std::size_t extra_size = received - GetFreeSize();
      WriteCompleted(GetFreeSize());
      Write(reinterpret_cast<uint8_t *>(extra), extra_size);
      return static_cast<int>(received);
    }
  }

private:
  std::vector<uint8_t> buffer_;
  std::size_t rpos_;
  std::size_t wpos_;
};
