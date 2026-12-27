#include <chrono>
#include <iostream>

#include "can_socket.hpp"

int main(int argc, char** argv) try {
  using namespace std::chrono_literals;
  using namespace protocol;
  transport::CanSocket can(argc > 1 ? argv[1] : "vcan0",
                           transport::device_to_host);
  auto exchange = [&](const HostPacket& message) -> DevicePacket {
    can.send(transport::host_to_device, message);
    const auto frame = can.receive(2s);
    if (!frame) throw std::runtime_error("No device response");
    const auto response = bite::decode<DevicePacket>(transport::bytes(*frame));
    if (!response || response->sequence != message.sequence) {
      throw std::runtime_error("Invalid response or mismatched sequence");
    }
    return *response;
  };
  const auto offset_code = offset->quantize(0.25);
  if (!offset_code) return 1;
  const auto heartbeat = exchange({0, Config{*offset_code, true}});
  const auto* state = std::get_if<Heartbeat>(&heartbeat.message);
  if (!state || !state->enabled)
    throw std::runtime_error("Configuration not acknowledged");
  std::cout << "Heartbeat: simulated sensor enabled\n";
  // Invalid alternative and out-of-range command must not produce feedback.
  const std::array malformed{std::byte{0}, std::byte{0}, std::byte{2}};
  can.send(transport::host_to_device, std::span<const std::byte>{malformed});
  if (can.receive(150ms))
    throw std::runtime_error("Malformed variant was accepted");
  can.send(transport::host_to_device, HostPacket{0, Command{801}});
  if (can.receive(150ms))
    throw std::runtime_error("Out-of-range command was accepted");

  struct Sample {
    double target;
    std::int16_t target_code;
    std::int16_t measured_code;
  };
  constexpr std::array samples{
      Sample{18.37, 147, 134},
      Sample{-12.4, -99, -87},
      Sample{0.0, 0, 2},
      Sample{100.0, 800, 722},
  };
  std::uint16_t seq = 1;
  for (const auto [target, target_code, measured_code] : samples) {
    const auto code = temperature->quantize(target);
    if (!code || *code != target_code)
      throw std::runtime_error("Unexpected command quantization");
    const auto feedback = exchange({seq++, Command{*code}});
    const auto* value = std::get_if<Feedback>(&feedback.message);
    if (!value || value->measured_code != measured_code) {
      throw std::runtime_error("Unexpected Feedback code");
    }
    const auto measured = temperature->dequantize(value->measured_code);
    if (!measured) throw std::runtime_error("Invalid measurement code");
    std::cout << "requested=" << target << " C, code=" << *code
              << ", measured=" << *measured << " C\n";
  }
  const auto disabled = exchange({seq++, Config{*offset_code, false}});
  const auto* confirmed = std::get_if<Heartbeat>(&disabled.message);
  if (!confirmed || confirmed->enabled) return 1;
  can.send(transport::host_to_device, HostPacket{seq, Command{0}});
  if (can.receive(150ms)) throw std::runtime_error("Disabled device replied");
  std::cout << "VCAN_DEMO_PASS\n";
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
