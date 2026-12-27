#pragma once

#include <array>
#include <bite/bite.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <qstep/qstep.hpp>
#include <span>
#include <tuple>
#include <variant>

// Transport-independent wire schema: no Linux, ROS, or MCU headers.
namespace protocol {
inline constexpr std::size_t max_payload = 8;  // Classical CAN payload limit.
inline constexpr qstep::code_range<std::int16_t> temperature_codes{-800, 800};
inline constexpr qstep::code_range<std::int16_t> offset_codes{-80, 80};
inline constexpr auto temperature =
    qstep::make_scaled<std::int16_t>(0.125, 0.0, temperature_codes);
inline constexpr auto offset =
    qstep::make_scaled<std::int16_t>(0.125, 0.0, offset_codes);
static_assert(temperature && offset);

struct Config {
  std::int16_t offset_code{};
  bool enabled{};
  constexpr auto bite_fields(this auto& self) noexcept {
    return std::tie(self.offset_code, self.enabled);
  }
};

struct Command {
  std::int16_t target_code{};
  constexpr auto bite_fields(this auto& self) noexcept {
    return std::tie(self.target_code);
  }
};

struct Heartbeat {
  bool enabled{};
  constexpr auto bite_fields(this auto& self) noexcept {
    return std::tie(self.enabled);
  }
};

struct Feedback {
  std::int16_t measured_code{};
  constexpr auto bite_fields(this auto& self) noexcept {
    return std::tie(self.measured_code);
  }
};

// Alternative order is part of the wire protocol; never reorder existing types.
using HostMessage = std::variant<Config, Command>;
using DeviceMessage = std::variant<Heartbeat, Feedback>;

template <class Message>
struct Packet {
  std::uint16_t sequence{};
  Message message{};
  constexpr auto bite_fields(this auto& self) noexcept {
    return std::tie(self.sequence, self.message);
  }
};

using HostPacket = Packet<HostMessage>;
using DevicePacket = Packet<DeviceMessage>;
static_assert(bite::max_encoded_size_v<HostPacket> == 6);
static_assert(bite::max_encoded_size_v<DevicePacket> == 5);
static_assert(bite::max_encoded_size_v<HostPacket> <= max_payload);
static_assert(bite::max_encoded_size_v<DevicePacket> <= max_payload);

template <class... F>
struct Overloaded : F... {
  using F::operator()...;
};

// Stand-in for a sensor only. No hardware or actuator commands.
class SimulatedDevice {
  double offset_{};
  bool enabled_{};

 public:
  auto handle(const HostPacket& packet) -> std::optional<DevicePacket> {
    return std::visit(
        Overloaded{
            [&](const Config& config) -> std::optional<DevicePacket> {
              const auto value = offset->dequantize(config.offset_code);
              if (!value) return std::nullopt;
              offset_ = *value;
              enabled_ = config.enabled;
              return DevicePacket{packet.sequence, Heartbeat{enabled_}};
            },
            [&](const Command& command) -> std::optional<DevicePacket> {
              const auto target = temperature->dequantize(command.target_code);
              if (!enabled_ || !target) return std::nullopt;
              const auto measurement =
                  temperature->quantize(0.9 * *target + offset_);
              if (!measurement) return std::nullopt;
              return DevicePacket{packet.sequence, Feedback{*measurement}};
            },
        },
        packet.message);
  }
};
}  // namespace protocol
