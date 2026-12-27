<h1 align="center">bite-qstep-can-demo</h1>

<p align="center">Type-safe binary payloads and numerical quantization over Linux SocketCAN.</p>

<p align="center">
  <a href="https://github.com/teruyamato0731/bite-qstep-can-demo/actions/workflows/ci.yml"><img src="https://github.com/teruyamato0731/bite-qstep-can-demo/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-67ac09.svg" alt="MIT"></a>
</p>

A C++23 example of a PC exchanging configuration, commands, heartbeats and
simulated sensor feedback with an embedded-style endpoint. Both programs run on
Linux using a virtual CAN interface (`vcan`); no microcontroller, sensor,
physical CAN bus, ROS installation or Python package is needed.

```text
PC host  <-- Classical CAN / vcan -->  Simulated device
          bite: typed wire payload
          qstep: range-checked quantization
```

- [bite-cpp](https://github.com/teruyamato0731/bite-cpp) serializes explicit
  fields and `std::variant` alternatives without copying raw struct layouts.
- [qstep-cpp](https://github.com/teruyamato0731/qstep-cpp) converts numerical
  values to bounded integer codes and back.
- SocketCAN supplies the message boundary and CAN ID. No COBS is required for
  this framed transport. The separate [UART demo](https://github.com/teruyamato0731/bite-qstep-serial-demo)
  illustrates byte-stream framing instead.

## Run

On Ubuntu 26.04, install CMake, GCC 15 and iproute2 if needed. The Linux kernel
must support `vcan` (this may be unavailable in some containers or WSL kernels).

```sh
sudo apt install cmake g++-15 iproute2
cmake -S . -B build -DCMAKE_CXX_COMPILER=g++-15
cmake --build build --parallel
ctest --test-dir build --output-on-failure

sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set up vcan0
bash scripts/test-vcan.sh build vcan0
```

The script starts the device, runs the host, checks exact feedback codes and
rejects malformed input, then stops its own device process. For interactive
inspection, run `build/device vcan0` and `build/host vcan0` in two terminals.
Afterward, remove the virtual interface you created:
`sudo ip link del dev vcan0`. Never use this example on a live robot bus.

## Wire schema

[`protocol.hpp`](protocol.hpp) contains the transport-independent C++ schema.
The two directions use different standard (11-bit) CAN IDs.

| CAN ID | Variant | Payload bytes |
|---|---|---:|
| `0x101` PC → device | `Config` / `Command` | 6 / 5 |
| `0x102` device → PC | `Heartbeat` / `Feedback` | 4 / 5 |

Every payload begins with a little-endian `uint16_t` sequence number and a
one-byte variant index (0 or 1). The remaining bytes hold the fields of the
chosen alternative. The alternative order is part of the protocol, not a
runtime enum to be manually kept in sync with a union. The maximum lengths
are checked at compile time against the Classical CAN limit of eight bytes.

Quantization uses signed 16-bit codes, step 0.125 °C, zero offset,
temperature range −100…100 °C and calibration range −10…10 °C. For example,
18.37 °C becomes code 147 (18.375 °C). With sequence 0x1235 the command wire
bytes are:

```text
35 12 01 93 00
```

The simulated device computes 0.9 × the decoded target + the configured
offset; with an offset of 0.25 °C it returns code 134 (16.75 °C).
Invalid variant tags, sizes, boolean values and out-of-range codes are
rejected. No physical temperature control or safety logic is implemented.

The same bounded payload schema could be reused in a ROS 2 host or firmware
with a different CAN driver; neither ROS 2 nor STM32 firmware is implemented
in this demo.

## Development

C++ formatting follows bite-cpp and qstep-cpp (clang-format 22).

```sh
clang-format-22 -i *.cpp *.hpp
```

## License

[MIT](LICENSE). The dependencies are fetched from pinned release archives
with SHA-256 verification.
