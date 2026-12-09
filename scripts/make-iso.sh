#!/usr/bin/env bash
set -euo pipefail

KERNEL_PATH="${1:?usage: make-iso.sh <kernel.elf> <output.iso>}"
OUTPUT_ISO="${2:?usage: make-iso.sh <kernel.elf> <output.iso>}"
ISO_ROOT="build/iso-root"

[[ -f "$KERNEL_PATH" ]] || { echo "Kernel ELF not found: $KERNEL_PATH" >&2; exit 1; }
command -v grub-mkrescue >/dev/null || { echo "grub-mkrescue is required (install grub-pc-bin, grub-common, xorriso)." >&2; exit 1; }

rm -rf "$ISO_ROOT"
mkdir -p "$ISO_ROOT/boot/grub"
install -m 0644 "$KERNEL_PATH" "$ISO_ROOT/boot/kernel.elf"
install -m 0644 grub/grub.cfg "$ISO_ROOT/boot/grub/grub.cfg"

grub-mkrescue -o "$OUTPUT_ISO" "$ISO_ROOT"
echo "Created GRUB bootable ISO: $OUTPUT_ISO"
