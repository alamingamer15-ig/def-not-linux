#include "boot/boot_info.hpp"

using namespace dnl::boot;

namespace {
constexpr uint32_t MULTIBOOT2_BOOT_MAGIC = 0x36d76289;
constexpr uint32_t TAG_CMDLINE = 1;
constexpr uint32_t TAG_BOOTLOADER = 2;
constexpr uint32_t TAG_MEMORY_MAP = 6;
constexpr uint32_t TAG_FRAMEBUFFER = 8;
constexpr uint32_t MAX_MEMORY_REGIONS = 256;

struct MultibootTag { uint32_t type; uint32_t size; };
struct MultibootInfo { uint32_t total_size; uint32_t reserved; };
struct MultibootMemoryMapTag {
    uint32_t type; uint32_t size; uint32_t entry_size; uint32_t entry_version;
};
struct MultibootMemoryMapEntry {
    uint64_t address; uint64_t length; uint32_t type; uint32_t reserved;
};
struct __attribute__((packed)) MultibootFramebufferTag {
    uint32_t type;
    uint32_t size;
    uint64_t address;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t bits_per_pixel;
    uint8_t framebuffer_type;
    uint16_t reserved;
    uint8_t color_info[6];
};

MemoryRegion memory_regions[MAX_MEMORY_REGIONS];
Framebuffer framebuffer{};
bool has_framebuffer = false;
}

extern "C" [[noreturn]] void kernel_entry(uint32_t magic, uintptr_t multiboot_info) {
    if (magic != MULTIBOOT2_BOOT_MAGIC || multiboot_info == 0)
        for (;;) asm volatile("cli; hlt");

    const auto* info = reinterpret_cast<const MultibootInfo*>(multiboot_info);
    if (info->total_size < sizeof(MultibootInfo))
        for (;;) asm volatile("cli; hlt");

    const char* bootloader_name = "GRUB";
    const char* command_line = nullptr;
    uint64_t region_count = 0;
    const uintptr_t end = multiboot_info + info->total_size;
    uintptr_t cursor = multiboot_info + sizeof(MultibootInfo);

    while (cursor + sizeof(MultibootTag) <= end) {
        const auto* tag = reinterpret_cast<const MultibootTag*>(cursor);
        if (tag->size < sizeof(MultibootTag) || cursor + tag->size > end) break;

        if (tag->type == TAG_CMDLINE) {
            command_line = reinterpret_cast<const char*>(cursor + sizeof(MultibootTag));
        } else if (tag->type == TAG_BOOTLOADER) {
            bootloader_name = reinterpret_cast<const char*>(cursor + sizeof(MultibootTag));
        } else if (tag->type == TAG_MEMORY_MAP && tag->size >= sizeof(MultibootMemoryMapTag)) {
            const auto* map = reinterpret_cast<const MultibootMemoryMapTag*>(tag);
            if (map->entry_size >= sizeof(MultibootMemoryMapEntry)) {
                uintptr_t item_address = cursor + sizeof(MultibootMemoryMapTag);
                const uintptr_t tag_end = cursor + tag->size;
                while (item_address + map->entry_size <= tag_end && region_count < MAX_MEMORY_REGIONS) {
                    const auto* item = reinterpret_cast<const MultibootMemoryMapEntry*>(item_address);
                    memory_regions[region_count++] = {item->address, item->length, item->type};
                    item_address += map->entry_size;
                }
            }
        } else if (tag->type == TAG_FRAMEBUFFER && tag->size >= sizeof(MultibootFramebufferTag)) {
            const auto* fb = reinterpret_cast<const MultibootFramebufferTag*>(tag);
            framebuffer.address = fb->address;
            framebuffer.pitch = fb->pitch;
            framebuffer.width = fb->width;
            framebuffer.height = fb->height;
            framebuffer.bits_per_pixel = fb->bits_per_pixel;
            framebuffer.type = fb->framebuffer_type;
            framebuffer.reserved = 0;
            if (fb->framebuffer_type == 1 && fb->size >= 38) {
                framebuffer.red_position = fb->color_info[0];
                framebuffer.red_mask_size = fb->color_info[1];
                framebuffer.green_position = fb->color_info[2];
                framebuffer.green_mask_size = fb->color_info[3];
                framebuffer.blue_position = fb->color_info[4];
                framebuffer.blue_mask_size = fb->color_info[5];
                has_framebuffer = true;
            }
        }

        if (tag->type == 0) break;
        cursor = (cursor + tag->size + 7) & ~static_cast<uintptr_t>(7);
    }

    if (region_count == 0)
        for (;;) asm volatile("cli; hlt");

    BootInfo boot_info{};
    boot_info.structure_size = sizeof(BootInfo);
    boot_info.version = BOOT_INFO_VERSION;
    boot_info.architecture = Architecture::X86_64;
    boot_info.hhdm_offset = 0;
    boot_info.memory_map_count = region_count;
    boot_info.memory_map = memory_regions;
    boot_info.bootloader_name = bootloader_name;
    boot_info.bootloader_version = nullptr;
    boot_info.command_line = command_line;
    boot_info.framebuffer = has_framebuffer ? &framebuffer : nullptr;
    kernel_main(&boot_info);
}
