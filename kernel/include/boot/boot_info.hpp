#pragma once

#include <stdint.h>

namespace dnl::boot {

inline constexpr uint64_t BOOT_INFO_VERSION = 1;

enum class Architecture : uint32_t { X86_64 = 1 };

struct MemoryRegion {
    uint64_t base;
    uint64_t length;
    uint64_t type;
};

struct BootInfo {
    uint64_t structure_size;
    uint64_t version;
    Architecture architecture;
    uint64_t hhdm_offset;
    uint64_t memory_map_count;
    const MemoryRegion* memory_map;
    const char* bootloader_name;
    const char* bootloader_version;
    const char* command_line;
};

} // namespace dnl::boot

extern "C" [[noreturn]] void kernel_entry(uint32_t magic, uintptr_t multiboot_info);
[[noreturn]] void kernel_main(const dnl::boot::BootInfo* info);
