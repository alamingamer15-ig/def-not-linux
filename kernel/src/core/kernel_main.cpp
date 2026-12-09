#include "boot/boot_info.hpp"

using namespace dnl::boot;

namespace {

constexpr uint16_t COM1 = 0x3F8;
volatile uint64_t boot_memory_map_count = 0;

inline void outb(uint16_t port, uint8_t value) {
    asm volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

inline uint8_t inb(uint16_t port) {
    uint8_t value;
    asm volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

void serial_init() {
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x03);
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);
}

void serial_write_char(char value) {
    while ((inb(COM1 + 5) & 0x20) == 0) {
        asm volatile("pause");
    }
    outb(COM1, static_cast<uint8_t>(value));
}

void serial_write(const char* text) {
    if (text == nullptr) {
        return;
    }

    while (*text != '\0') {
        if (*text == '\n') {
            serial_write_char('\r');
        }
        serial_write_char(*text++);
    }
}

void serial_write_u64(uint64_t value) {
    char buffer[20];
    unsigned int length = 0;

    if (value == 0) {
        serial_write_char('0');
        return;
    }

    while (value != 0) {
        buffer[length++] = static_cast<char>('0' + (value % 10));
        value /= 10;
    }

    while (length != 0) {
        serial_write_char(buffer[--length]);
    }
}

[[noreturn]] void halt() {
    asm volatile("cli" ::: "memory");
    for (;;) {
        asm volatile("hlt");
    }
}

} // namespace

[[noreturn]] void kernel_main(const BootInfo* info) {
    if (info == nullptr ||
        info->structure_size < sizeof(BootInfo) ||
        info->version != BOOT_INFO_VERSION ||
        info->architecture != Architecture::X86_64) {
        halt();
    }

    boot_memory_map_count = info->memory_map_count;
    serial_init();

    serial_write("\ndef-not-linux\n");
    serial_write("-------------------------\n");
    serial_write("Architecture: x86_64\n");
    serial_write("Language: C++23\n");
    serial_write("Bootloader: ");
    serial_write(info->bootloader_name ? info->bootloader_name : "Unknown");
    serial_write("\nMemory map entries: ");
    serial_write_u64(boot_memory_map_count);
    serial_write("\nBootInfo: valid\n");
    serial_write("Kernel: initialized\n");
    serial_write("Status: READY\n");

    halt();
}
