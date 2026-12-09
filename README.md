# def-not-linux

Definitely not Linux. See it yourself if you don't believe me.

An independent operating-system kernel project.

Copyright 2026 (C) alamingamer15-ig or Alamin and contributors

Code inspiration: Linux Kernel (at kernel.org or Linus's kernel repository)

## Current direction
- Architectures: x86_64 first, then 32-bit x86 (i686).
- Kernel languages: C++23 and C, with assembly only where necessary.
- Kernel design: modular monolithic.
- Compatibility goal: Linux userspace first, with Linux driver compatibility treated as a separate and substantially larger project.

## Boot development
The x86_64 kernel boots through **GRUB 2 using Multiboot2**. GRUB enters in
32-bit protected mode; a small assembly trampoline establishes identity-mapped
paging and switches to 64-bit long mode before calling the C++ kernel entry.
The kernel parses the Multiboot2 command line, bootloader name, and memory map,
prints a COM1 serial report, and halts.

## Build
Install g++, GNU binutils, make, grub-pc-bin, grub-common, xorriso, mtools,
and QEMU's x86 system emulator.

    make kernel
    grub-file --is-x86-multiboot2 build/kernel.elf
    make iso
    make run

The GRUB bootable ISO is written to build/def-not-linux.iso.

## Continuous integration
GitHub Actions builds the ELF and GRUB ISO, verifies the Multiboot2 header,
boots the ISO in headless QEMU, and requires the kernel's Status: READY serial
marker. Successful runs upload the ELF, ISO, and serial log as an artifact.

See docs/boot-contract.md for the boot boundary and initialization contract.

Also I like Linux :heart:
I need some Linux seeing this
