# Boot contract (x86_64, v1)

## Scope
The first boot target is x86_64 using GRUB 2 and Multiboot2. The kernel is a
freestanding C++23 ELF64 image. GRUB loads the ELF and enters the assembly
bootstrap in 32-bit protected mode.

## Entry requirements
The Multiboot2 entry receives magic 0x36d76289 in EAX and the information
structure address in EBX. The bootstrap validates the magic, identity-maps the
first GiB using 2 MiB pages, enables PAE and long mode, enables paging, loads
a small GDT, and transfers control to 64-bit code. It establishes a 64 KiB
stack and calls the C++ entry with the boot magic and information pointer.

## BootInfo
The C++ entry validates the Multiboot2 information block and converts its
command line, bootloader name, and memory-map entries into BootInfo. Memory
map entries are copied into a fixed early-boot array. hhdm_offset is zero;
only the first GiB is identity-mapped at this stage.

## First milestone
The kernel initializes COM1 serial output, prints a boot report, disables
interrupts, and halts. It does not yet initialize an IDT, physical memory
allocator, virtual memory manager, scheduler, VFS, or userspace.

## Automated boot test
GitHub Actions builds the ELF and GRUB ISO, checks the Multiboot2 header with
grub-file, runs the ISO in QEMU, and checks for Status: READY. Passing proves
the initial boot path reaches the serial marker in the CI emulator; it does
not prove hardware compatibility or later OS subsystems.
