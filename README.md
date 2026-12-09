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

The initial boot contract and x86_64 Limine request adapter are documented in
[docs/boot-contract.md](docs/boot-contract.md).

The first milestone is a freestanding kernel that validates boot information,
writes a serial boot report, and halts. Build and QEMU integration are the next
steps; the current source is an initial implementation skeleton, not yet a
verified bootable image.
