# Boot contract (x86_64, v1)

## Scope

The first boot target is x86_64 using the Limine boot protocol. The kernel is a
freestanding C++23 ELF64 image. The bootloader-specific structures are isolated
behind the Limine adapter; the rest of the kernel receives dnl::boot::BootInfo.

## Entry requirements

The ELF entry point is kernel_entry. Limine enters in 64-bit mode using the
System V x86-64 ABI, with paging enabled, interrupts disabled, and a bootloader
stack of at least 64 KiB. The entry function must not return.

The entry code clears the direction flag, validates the requested Limine base
revision and mandatory responses, then constructs the kernel-owned BootInfo
view. The kernel is compiled freestanding without a red zone or FP/SIMD code.

## BootInfo

The initial BootInfo version contains:

- Structure size and version.
- Architecture identifier.
- Higher-half direct-map offset.
- Physical memory map entry count and pointer.
- Bootloader name and version.
- Kernel command line.

The memory map entries are layout-compatible with Limine's memory map
entries. They are borrowed bootloader data, not kernel-owned allocations. The
physical memory manager must copy the entries before bootloader-reclaimable
memory is released.

## Initial requests

The kernel requests bootloader information, executable command line, HHDM
offset, and the physical memory map. HHDM and memory-map responses are
mandatory for this first milestone.

## Build and image

The Makefile compiles the C++23 sources into a higher-half ELF64 kernel using
the x86-64 kernel code model and the custom linker script. The image recipe
packages the kernel and Limine v12.11.3 into a hybrid BIOS/UEFI ISO.

## First milestone behavior

After validating BootInfo, the kernel initializes COM1 serial output, prints a
boot report, disables interrupts, and halts.

This milestone does not yet initialize an IDT, physical memory allocator,
virtual memory manager, scheduler, VFS, or userspace.

## Automated boot test

The GitHub Actions workflow builds the kernel and ISO, runs the ISO in QEMU
with a serial console, and checks for Status: READY. A successful test proves
that this initial entry path reaches the serial marker in the CI emulator; it
does not prove hardware compatibility or later OS subsystems.
