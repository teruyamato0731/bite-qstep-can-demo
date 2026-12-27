#!/usr/bin/env bash
set -euo pipefail

build="${1:-build}"
interface="${2:-vcan0}"
# The caller creates and owns the disposable vcan interface.
ip -details link show dev "$interface" | grep -qw vcan
log=$(mktemp)
device_pid=
cleanup() {
  if [[ -n "$device_pid" ]]; then
    kill "$device_pid" 2>/dev/null || true
    wait "$device_pid" 2>/dev/null || true
  fi
  cat "$log"
  rm -f "$log"
}
trap cleanup EXIT

"$build/device" "$interface" >"$log" 2>&1 &
device_pid=$!
for _ in {1..50}; do
  if grep -q 'Simulated device ready' "$log"; then
    timeout 15s "$build/host" "$interface"
    exit 0
  fi
  kill -0 "$device_pid"
  sleep 0.1
done
echo 'Simulated device did not become ready' >&2
exit 1
