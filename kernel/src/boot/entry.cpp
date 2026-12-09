#include "boot/boot_info.hpp"

using namespace dnl::boot;

namespace {
constexpr uint32_t MULTIBOOT2_BOOT_MAGIC = 0x36d76289;
constexpr uint32_t TAG_CMDLINE = 1;
constexpr uint32_t TAG_BOOTLOADER = 2;
constexpr uint32_t TAG_MEMORY_MAP = 6;
constexpr uint32_t MAX_MEMORY_REGIONS = 256;

struct MultibootTag {
    uint32_t type;
    uint32_t size;
};

struct MultibootInfo {
    uint32_t total_size;
    uint32_t reserved;
};

struct MultibootMemoryMapTag {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
};

struct MultibootMemoryMapEntry {
    uint64_t address;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
};

MemoryRegion memory_regions[MAX_MEMORY_REGIONS];
}

extern "C" [[noreturn]] void kernel_entry(uint32_t magic, uintptr_t multiboot_info) {
    if (magic != MULTIBOOT2_BOOT_MAGIC || multiboot_info == 0) {
        for (;;) asm volatile("cli; hlt");
    }

    const auto* info = reinterpret_cast<const MultibootInfo*>(multiboot_info);
    if (info->total_size < sizeof(MultibootInfo)) {
        for (;;) asm volatile("cli; hlt");
    }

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
                uintptr_t entry = cursor + sizeof(MultibootMemoryMapTag);
                const uintptr_t tag_end = cursor + tag->size;
                while (entry + map->entry_size <= tag_end && region_count < MAX_MEMORY_REGIONS) {
                    const auto* item = reinterpret_cast<const MultibootMemoryMapEntry*>(entry);
                    memory_regions[region_count++] = {item->address, item->length, item->type};
                    entry += map->entry_size;
                }
            }
        }

        if (tag->type == 0) break;
        cursor = (cursor + tag->size + 7) & ~static_cast<uintptr_t>(7);
    }

    if (region_count == 0) {
        for (;;) asm volatile("cli; hlt");
    }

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

    kernel_main(&boot_info);
}
