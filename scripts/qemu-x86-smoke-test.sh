#!/usr/bin/env bash
set -euo pipefail
ISO="${1:-build/def-not-linux-x86.iso}"
LOG="build/qemu-serial-x86.log"
mkdir -p build
set +e
timeout --signal=TERM 8s qemu-system-i386 -M pc -cpu qemu32 -m 128M \
  -cdrom "$ISO" -boot d -display none -monitor none -serial "file:$LOG" \
  -no-reboot -no-shutdown
status=$?
set -e
for expected in "Architecture: x86 (32-bit)" "VGA text output: initialized" "Status: READY"; do
  grep -Fq "$expected" "$LOG" || { echo "x86 QEMU test missing: $expected (exit $status)" >&2; cat "$LOG" >&2; exit 1; }
done
echo "QEMU 32-bit x86 boot test passed."
cat "$LOG"
