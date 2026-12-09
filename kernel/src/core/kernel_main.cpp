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
    outb(COM1 + 1, 0x00); outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x03); outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03); outb(COM1 + 2, 0xC7); outb(COM1 + 4, 0x0B);
}
void serial_write_char(char value) {
    while ((inb(COM1 + 5) & 0x20) == 0) asm volatile("pause");
    outb(COM1, static_cast<uint8_t>(value));
}
void serial_write(const char* text) {
    if (!text) return;
    while (*text) {
        if (*text == '\n') serial_write_char('\r');
        serial_write_char(*text++);
    }
}
void serial_write_u64(uint64_t value) {
    char buffer[20]; unsigned int length = 0;
    if (!value) { serial_write_char('0'); return; }
    while (value) { buffer[length++] = static_cast<char>('0' + value % 10); value /= 10; }
    while (length) serial_write_char(buffer[--length]);
}

/* Compact 5x7 glyphs for the boot banner. */
const uint8_t* glyph(char c) {
    static const uint8_t blank[7] = {};
    static const uint8_t letters[26][7] = {
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
        {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
    };
    if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
    static const uint8_t dash[7] = {0,0,0,31,0,0,0};
    static const uint8_t colon[7] = {0,4,4,0,4,4,0};
    if (c == '-') return dash;
    if (c == ':') return colon;
    return blank;
}
void pixel(const Framebuffer& fb, uint32_t x, uint32_t y, uint32_t color) {
    if (x >= fb.width || y >= fb.height || fb.bits_per_pixel != 32) return;
    auto* row = reinterpret_cast<volatile uint32_t*>(fb.address + static_cast<uint64_t>(y) * fb.pitch);
    row[x] = color;
}
void draw_text(const Framebuffer& fb, uint32_t x, uint32_t y, const char* str,
               uint32_t color, uint32_t scale) {
    for (; *str; ++str, x += 6 * scale) {
        const uint8_t* rows = glyph(*str);
        for (uint32_t gy = 0; gy < 7; ++gy)
            for (uint32_t gx = 0; gx < 5; ++gx)
                if (rows[gy] & (1u << (4 - gx)))
                    for (uint32_t sy = 0; sy < scale; ++sy)
                        for (uint32_t sx = 0; sx < scale; ++sx)
                            pixel(fb, x + gx * scale + sx, y + gy * scale + sy, color);
    }
}
void screen_boot_message(const Framebuffer* fb) {
    if (!fb || fb->type != 1 || fb->bits_per_pixel != 32 || !fb->address) return;
    for (uint32_t y = 0; y < fb->height; ++y)
        for (uint32_t x = 0; x < fb->width; ++x)
            pixel(*fb, x, y, 0x00101828);
    const uint32_t scale = fb->width >= 640 ? 4 : 2;
    draw_text(*fb, 32, 32, "DEF-NOT-LINUX", 0x00FFFFFF, scale);
    draw_text(*fb, 32, 32 + 12 * scale, "BOOTED", 0x0000FF80, scale);
    draw_text(*fb, 32, 32 + 25 * scale, "STATUS: READY", 0x00FFFFFF, scale);
}
[[noreturn]] void halt() {
    asm volatile("cli" ::: "memory");
    for (;;) asm volatile("hlt");
}
} // namespace

[[noreturn]] void kernel_main(const BootInfo* info) {
    if (!info || info->structure_size < sizeof(BootInfo) ||
        info->version != BOOT_INFO_VERSION || info->architecture != Architecture::X86_64)
        halt();

    boot_memory_map_count = info->memory_map_count;
    serial_init();
    screen_boot_message(info->framebuffer);

    serial_write("\ndef-not-linux\n-------------------------\n");
    serial_write("Architecture: x86_64\nLanguage: C++23\nBootloader: ");
    serial_write(info->bootloader_name ? info->bootloader_name : "Unknown");
    serial_write("\nMemory map entries: ");
    serial_write_u64(boot_memory_map_count);
    serial_write("\nFramebuffer: ");
    serial_write(info->framebuffer ? "available" : "unavailable");
    serial_write("\nBootInfo: valid\nKernel: initialized\nStatus: READY\n");
    halt();
}
