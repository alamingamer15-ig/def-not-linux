#!/usr/bin/env bash
set -euo pipefail

ISO="\${1:-build/def-not-linux.iso}"
LOG="build/qemu-serial.log"
mkdir -p build

set +e
timeout --signal=TERM 15s qemu-system-x86_64 \
    -M q35 -cpu qemu64 -m 256M \
    -cdrom "$ISO" -boot d \
    -display none -monitor none -serial stdio \
    -no-reboot -no-shutdown >"$LOG" 2>&1
qemu_status=$?
set -e

if grep -Fq "Status: READY" "$LOG"; then
    echo "QEMU boot smoke test passed."
    cat "$LOG"
    exit 0
fi

echo "QEMU did not reach the kernel READY marker (QEMU exit: $qemu_status)." >&2
cat "$LOG" >&2
exit 1
