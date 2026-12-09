#!/usr/bin/env bash
set -euo pipefail

KERNEL_PATH="\${1:?usage: make-iso.sh <kernel.elf> <output.iso>}"
OUTPUT_ISO="\${2:?usage: make-iso.sh <kernel.elf> <output.iso>}"
LIMINE_DIR="\${LIMINE_DIR:-build/limine}"
ISO_ROOT="build/iso-root"

for required in limine limine-bios.sys limine-bios-cd.bin limine-uefi-cd.bin BOOTX64.EFI; do
    if [[ ! -f "$LIMINE_DIR/$required" ]]; then
        echo "Missing Limine file: $LIMINE_DIR/$required" >&2
        exit 1
    fi
done

[[ -f "$KERNEL_PATH" ]] || { echo "Kernel ELF not found: $KERNEL_PATH" >&2; exit 1; }

rm -rf "$ISO_ROOT"
mkdir -p "$ISO_ROOT/boot/limine" "$ISO_ROOT/EFI/BOOT"

install -m 0644 "$KERNEL_PATH" "$ISO_ROOT/boot/kernel.elf"
install -m 0644 limine/limine.conf "$ISO_ROOT/boot/limine/limine.conf"
install -m 0644 "$LIMINE_DIR/limine-bios.sys" "$ISO_ROOT/boot/limine/limine-bios.sys"
install -m 0644 "$LIMINE_DIR/limine-bios-cd.bin" "$ISO_ROOT/boot/limine/limine-bios-cd.bin"
install -m 0644 "$LIMINE_DIR/limine-uefi-cd.bin" "$ISO_ROOT/boot/limine/limine-uefi-cd.bin"
install -m 0644 "$LIMINE_DIR/BOOTX64.EFI" "$ISO_ROOT/EFI/BOOT/BOOTX64.EFI"

mkdir -p "$(dirname "$OUTPUT_ISO")"
xorriso -as mkisofs -R -r -J \
    -b boot/limine/limine-bios-cd.bin \
    -no-emul-boot -boot-load-size 4 -boot-info-table \
    -hfsplus -apm-block-size 2048 \
    --efi-boot boot/limine/limine-uefi-cd.bin \
    -efi-boot-part --efi-boot-image --protective-msdos-label \
    "$ISO_ROOT" -o "$OUTPUT_ISO"

"$LIMINE_DIR/limine" bios-install "$OUTPUT_ISO"
echo "Created bootable ISO: $OUTPUT_ISO"
