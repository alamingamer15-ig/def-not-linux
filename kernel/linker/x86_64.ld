OUTPUT_FORMAT(elf64-x86-64)
OUTPUT_ARCH(i386:x86-64)
ENTRY(kernel_entry)

KERNEL_VIRTUAL_BASE = 0xffffffff80000000;
KERNEL_PHYSICAL_BASE = 0x100000;

PHDRS
{
    requests PT_LOAD FLAGS(6);
    text     PT_LOAD FLAGS(5);
    rodata   PT_LOAD FLAGS(4);
    data     PT_LOAD FLAGS(6);
}

SECTIONS
{
    . = KERNEL_VIRTUAL_BASE;

    .limine_requests_start ALIGN(8) :
        AT(ADDR(.limine_requests_start) - KERNEL_VIRTUAL_BASE + KERNEL_PHYSICAL_BASE) {
        KEEP(*(.limine_requests_start))
    } :requests

    .limine_requests ALIGN(8) :
        AT(ADDR(.limine_requests) - KERNEL_VIRTUAL_BASE + KERNEL_PHYSICAL_BASE) {
        KEEP(*(.limine_requests))
    } :requests

    .limine_requests_end ALIGN(8) :
        AT(ADDR(.limine_requests_end) - KERNEL_VIRTUAL_BASE + KERNEL_PHYSICAL_BASE) {
        KEEP(*(.limine_requests_end))
    } :requests

    . = ALIGN(0x1000);
    .text : AT(ADDR(.text) - KERNEL_VIRTUAL_BASE + KERNEL_PHYSICAL_BASE) {
        *(.text .text.*)
    } :text

    . = ALIGN(0x1000);
    .rodata : AT(ADDR(.rodata) - KERNEL_VIRTUAL_BASE + KERNEL_PHYSICAL_BASE) {
        *(.rodata .rodata.*)
    } :rodata

    . = ALIGN(0x1000);
    .data : AT(ADDR(.data) - KERNEL_VIRTUAL_BASE + KERNEL_PHYSICAL_BASE) {
        *(.data .data.*)
        *(.got .got.*)
    } :data

    .bss : AT(ADDR(.bss) - KERNEL_VIRTUAL_BASE + KERNEL_PHYSICAL_BASE) {
        __bss_start = .;
        *(COMMON)
        *(.bss .bss.*)
        __bss_end = .;
    } :data

    /DISCARD/ : {
        *(.eh_frame*)
        *(.note*)
        *(.comment)
    }
}
