#include <chrono>
#include <iostream>
#include <string_view>

#include "can_socket.hpp"

int main(int argc, char** argv) try {
  using namespace std::chrono_literals;
  transport::CanSocket can(argc > 1 ? argv[1] : "vcan0",
                           transport::host_to_device);
  protocol::SimulatedDevice sensor;
  std::cout << "Simulated device ready" << std::endl;
  while (true) {
    const auto frame = can.receive(2s);
    if (!frame) continue;
    const auto request =
        bite::decode<protocol::HostPacket>(transport::bytes(*frame));
    if (!request) continue;
    if (const auto response = sensor.handle(*request)) {
      can.send(transport::device_to_host, *response);
    }
  }
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
