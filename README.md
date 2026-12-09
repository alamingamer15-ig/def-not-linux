# def-not-linux

Definitely not Linux. See it yourself if you don't believe me.

An independent operating-system kernel project.

Copyright 2026 (C) alamingamer15-ig or Alamin and contributors

Code inspiration: Linux Kernel (at kernel.org or Linus's kernel repository)

## Drivers
Most of the drivers in the repo will most probably be from the Linux kernel
Copyright (C) 1991 Linus Tourvalds, Linux kernel foundation and people who made the drivers

## Current direction
- Architectures: x86_64, i686 (32-bit x86), and AArch64 (arm64). No ARMv7 target.
- Kernel languages: C and assembly only.
- Kernel design: modular monolithic.
- Compatibility goal: Linux userspace first, with Linux driver compatibility treated as a separate and substantially larger project.

## Boot development
The x86_64 and i686 kernels boot through **GRUB 2 using Multiboot2**. The AArch64
bring-up image uses the arm64 Image header and QEMU's AArch64 `virt` machine.
The x86_64 kernel parses the Multiboot2 command line, bootloader name, and memory
map, initializes its current memory, interrupt and scheduler foundations, and
prints a COM1 report. The i686 target currently provides a separate 32-bit
VGA/serial boot bring-up. The AArch64 target currently provides an independent
AArch64 Image boot path and PL011 serial bring-up; it is not yet feature-equivalent
to x86_64.

## Build
Install GCC, GNU binutils, make, GRUB tools, xorriso, mtools, QEMU x86 and ARM
system emulators, and the AArch64 cross compiler/binutils.

    make kernel kernel-i686 kernel-aarch64 image-aarch64
    make iso iso-i686
    make run

The GRUB bootable ISO is written to build/def-not-linux.iso. The AArch64 raw
Image is written to build/kernel-aarch64.img.

## Continuous integration
GitHub Actions builds all three architecture targets, verifies ELF/Image headers,
boots x86_64 BIOS+UEFI, i686 BIOS, and AArch64 virt in QEMU, and requires each
target's Status: READY serial marker. Successful runs upload the kernel outputs
and serial logs as an artifact.

See docs/boot-contract.md for the boot boundary and initialization contract.

Also I like Linux :heart:
I need some Linux seeing this
