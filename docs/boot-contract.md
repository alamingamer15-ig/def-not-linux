# Boot contract (x86_64, v1)

## Scope

The first boot target is x86_64 using the Limine boot protocol. The kernel is a
freestanding C++23 ELF64 image. This document describes the boundary between
the bootloader adapter and architecture-independent kernel initialization.

## Entry requirements

The Limine x86_64 entry environment is used. The kernel entry point is
`kernel_entry`. The entry function must not return.

The entry code assumes the bootloader's documented x86_64 execution
environment. It clears the direction flag, validates mandatory boot
responses, and then constructs the kernel-owned `dnl::boot::BootInfo`
view.

## BootInfo

The initial BootInfo version contains:

- Structure size and version.
- Architecture identifier.
- Higher-half direct-map offset.
- Physical memory map entry count and pointer.
- Bootloader name and version.
- Kernel command line.

The memory map entries are layout-compatible with the requested Limine
memory map entries. They are borrowed bootloader data, not kernel-owned
allocations. The physical memory manager must copy the entries before
bootloader-reclaimable memory is released.

## Initial requests

The kernel requests:

- Bootloader information.
- Kernel command line.
- Higher-half direct-map offset.
- Physical memory map.

The memory map and HHDM responses are mandatory for this first prototype.

## First milestone behavior

After validating BootInfo, the kernel initializes COM1 serial output,
prints a boot report, disables interrupts, and halts.

This milestone does not yet initialize an IDT, physical memory allocator,
virtual memory manager, scheduler, VFS, or userspace.

## Next work

1. Add a reproducible cross-compilation toolchain and linker invocation.
2. Add the Limine configuration and bootable image recipe.
3. Add a headless QEMU serial-output smoke test.
4. Implement early exception handling before adding complex initialization.
5. Add the i686 boot target separately.
