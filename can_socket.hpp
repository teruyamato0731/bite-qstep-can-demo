#pragma once

#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

#include "protocol.hpp"

// Linux host transport only. The protocol above is independent of this class.
namespace transport {
inline constexpr canid_t host_to_device = 0x101;
inline constexpr canid_t device_to_host = 0x102;

class CanSocket {
  int fd_ = -1;

  [[noreturn]] static void fail(const char* what) {
    throw std::system_error(errno, std::generic_category(), what);
  }

 public:
  CanSocket(std::string_view interface, canid_t receive_id) {
    // This example accepts explicitly named virtual test interfaces only.
    if (!interface.starts_with("vcan") || interface.size() == 4 ||
        !std::ranges::all_of(interface.substr(4),
                             [](char c) { return c >= '0' && c <= '9'; })) {
      throw std::invalid_argument(
          "Choose a disposable vcan interface, e.g. vcan0.");
    }
    const auto index = if_nametoindex(std::string(interface).c_str());
    if (!index) fail("if_nametoindex");
    fd_ = socket(PF_CAN, SOCK_RAW | SOCK_CLOEXEC, CAN_RAW);
    if (fd_ < 0) fail("socket");
    try {
      // Ordinary standard-ID data frames only. Error frames use
      // CAN_RAW_ERR_FILTER, which is disabled by default; CAN_ERR_FLAG is not a
      // normal ID mask bit.
      const can_filter filter{receive_id,
                              CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG};
      if (setsockopt(fd_, SOL_CAN_RAW, CAN_RAW_FILTER, &filter,
                     sizeof(filter)) < 0) {
        fail("CAN_RAW_FILTER");
      }
      sockaddr_can address{};
      address.can_family = AF_CAN;
      address.can_ifindex = static_cast<int>(index);
      // The socket API defines this cast. It is not a payload type-pun.
      if (bind(fd_, reinterpret_cast<const sockaddr*>(&address),
               sizeof(address)) < 0) {
        fail("bind");
      }
    } catch (...) {
      close(fd_);
      throw;
    }
  }

  ~CanSocket() { close(fd_); }
  CanSocket(const CanSocket&) = delete;
  auto operator=(const CanSocket&) -> CanSocket& = delete;

  void send(canid_t id, std::span<const std::byte> payload) const {
    if (payload.size() > CAN_MAX_DLEN || id > CAN_SFF_MASK) {
      throw std::invalid_argument("invalid Classical CAN payload or ID");
    }
    can_frame frame{};
    frame.can_id = id;
    frame.len = static_cast<decltype(frame.len)>(payload.size());
    std::ranges::copy(payload,
                      std::as_writable_bytes(std::span{frame.data}).begin());
    const auto written = write(fd_, &frame, sizeof(frame));
    if (written < 0) fail("write");
    if (written != sizeof(frame))
      throw std::runtime_error("short CAN frame write");
  }

  template <class Message>
  void send(canid_t id, const Message& message) const {
    std::array<std::byte, bite::max_encoded_size_v<Message>> payload{};
    const auto size = bite::encode(message, payload);
    if (!size) throw std::runtime_error("bite encode failed");
    send(id, std::span<const std::byte>{payload}.first(*size));
  }

  auto receive(std::chrono::milliseconds timeout) const
      -> std::optional<can_frame> {
    pollfd event{fd_, POLLIN, 0};
    const int result = poll(&event, 1, static_cast<int>(timeout.count()));
    if (result < 0) {
      if (errno == EINTR) return std::nullopt;
      fail("poll");
    }
    if (!result) return std::nullopt;
    if (!(event.revents & POLLIN)) throw std::runtime_error("CAN socket error");
    can_frame frame{};
    const auto size = read(fd_, &frame, sizeof(frame));
    if (size < 0) fail("read");
    if (size != sizeof(frame) || frame.len > CAN_MAX_DLEN) {
      throw std::runtime_error("invalid Classical CAN frame");
    }
    return frame;
  }
};

inline auto bytes(const can_frame& frame) {
  return std::as_bytes(std::span{frame.data}).first(frame.len);
}
}  // namespace transport
