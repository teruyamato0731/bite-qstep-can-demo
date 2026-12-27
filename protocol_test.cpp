#include "protocol.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

using namespace protocol;

#define CHECK(expression)                                           \
  do {                                                              \
    if (!(expression)) {                                            \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #expression); \
      std::abort();                                                 \
    }                                                               \
  } while (false)

template <class Message, std::size_t N>
void expect_bytes(const Message& message, std::array<std::byte, N> expected) {
  std::array<std::byte, max_payload> buffer{};
  const auto count = bite::encode(message, buffer);
  CHECK(count && *count == N);
  CHECK(std::ranges::equal(std::span{buffer}.first(*count), expected));
  const auto decoded = bite::decode<Message>(expected);
  CHECK(decoded && decoded->sequence == message.sequence);
  CHECK(decoded->message.index() == message.message.index());
  std::array<std::byte, N> roundtrip{};
  CHECK(bite::encode(*decoded, roundtrip) == N);
  CHECK(roundtrip == expected);
  CHECK(!bite::decode<Message>(std::span{buffer}.first(*count - 1)));
  CHECK(!bite::decode<Message>(std::span{buffer}.first(*count + 1)));
}

int main() {
  using B = std::byte;
  const HostPacket config{0x1234, Config{2, true}};
  const HostPacket command{0x1235, Command{147}};
  expect_bytes(config, std::array{B{0x34}, B{0x12}, B{0}, B{2}, B{0}, B{1}});
  expect_bytes(command, std::array{B{0x35}, B{0x12}, B{1}, B{0x93}, B{0}});
  expect_bytes(DevicePacket{0x1234, Heartbeat{true}},
               std::array{B{0x34}, B{0x12}, B{0}, B{1}});
  // 0.9 * (147 * 0.125) + 0.25 = 16.7875 -> 134 codes.
  expect_bytes(DevicePacket{0x1235, Feedback{134}},
               std::array{B{0x35}, B{0x12}, B{1}, B{0x86}, B{0}});
  const auto decoded_config = bite::decode<HostPacket>(
      std::array{B{0x34}, B{0x12}, B{0}, B{2}, B{0}, B{1}});
  CHECK(decoded_config &&
        std::get<Config>(decoded_config->message).offset_code == 2);
  CHECK(std::get<Config>(decoded_config->message).enabled);
  const auto decoded_command = bite::decode<HostPacket>(
      std::array{B{0x35}, B{0x12}, B{1}, B{0x9d}, B{0xff}});
  CHECK(decoded_command &&
        std::get<Command>(decoded_command->message).target_code == -99);
  CHECK(!bite::decode<HostPacket>(std::array{B{0}, B{0}, B{2}}));
  CHECK(!bite::decode<HostPacket>(
      std::array{B{0}, B{0}, B{0}, B{0}, B{0}, B{2}}));
  SimulatedDevice device;
  CHECK(!device.handle(command));  // disabled before valid configuration
  const auto heartbeat = device.handle(config);
  CHECK(heartbeat && heartbeat->sequence == config.sequence);
  CHECK(std::get<Heartbeat>(heartbeat->message).enabled);
  CHECK(!device.handle(HostPacket{5, Config{81, false}}));
  const auto feedback = device.handle(command);
  CHECK(feedback && feedback->sequence == command.sequence);
  CHECK(std::get<Feedback>(feedback->message).measured_code == 134);
  CHECK(!device.handle(HostPacket{6, Command{801}}));
  CHECK(device.handle(HostPacket{7, Config{2, false}}));
  CHECK(!device.handle(command));
  std::puts(
      "Protocol golden bytes, variants, malformed payloads and range checks "
      "passed.");
}
