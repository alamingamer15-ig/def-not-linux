# def-not-linux

Definitely not Linux. See it yourself if you don't believe me.

An independent operating-system kernel project.

## Current direction

- Architectures: x86_64 first, then 32-bit x86 (i686).
- Kernel languages: C++23 and C, with assembly only where necessary.
- Kernel design: modular monolithic.
- Compatibility goal: Linux userspace first, with Linux driver compatibility
  treated as a separate and substantially larger project.

## Boot development

The first boot target is x86_64 using the Limine boot protocol. The current
milestone validates the bootloader responses, prints a COM1 serial report, and
halts. It is intentionally not a full operating system yet.

### Build

Install g++, GNU binutils, make, xorriso, mtools, and QEMU's x86 system
emulator. Download the pinned Limine v12.11.3 binary release from the official
Limine releases and extract its contents into build/limine/.

Then run:

    make kernel
    make iso
    make run

The bootable hybrid BIOS/UEFI ISO is written to
build/def-not-linux.iso. The QEMU serial console displays the initial boot
report.

### Continuous integration

The Kernel build and QEMU boot workflow runs on pushes to main, pull requests,
and manual dispatch. It builds the ELF and hybrid ISO, boots the ISO in
headless QEMU, and requires the kernel's Status: READY serial marker.
Successful runs upload the ELF, ISO, and serial log as a workflow artifact.

See docs/boot-contract.md for the boot boundary and initialization contract.
