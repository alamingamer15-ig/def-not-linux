#pragma once

#include <stdint.h>

namespace dnl::boot::limine {

struct BootloaderInfoResponse {
    uint64_t revision;
    const char* name;
    const char* version;
};

struct BootloaderInfoRequest {
    uint64_t id[4];
    uint64_t revision;
    BootloaderInfoResponse* response;
};

struct CommandLineResponse {
    uint64_t revision;
    const char* command_line;
};

struct CommandLineRequest {
    uint64_t id[4];
    uint64_t revision;
    CommandLineResponse* response;
};

struct HhdmResponse {
    uint64_t revision;
    uint64_t offset;
};

struct HhdmRequest {
    uint64_t id[4];
    uint64_t revision;
    HhdmResponse* response;
};

struct MemoryMapEntry {
    uint64_t base;
    uint64_t length;
    uint64_t type;
};

struct MemoryMapResponse {
    uint64_t revision;
    uint64_t entry_count;
    MemoryMapEntry** entries;
};

struct MemoryMapRequest {
    uint64_t id[4];
    uint64_t revision;
    MemoryMapResponse* response;
};

} // namespace dnl::boot::limine

extern "C" {
extern volatile uint64_t limine_base_revision[3];
extern volatile dnl::boot::limine::BootloaderInfoRequest limine_bootloader_info_request;
extern volatile dnl::boot::limine::CommandLineRequest limine_command_line_request;
extern volatile dnl::boot::limine::HhdmRequest limine_hhdm_request;
extern volatile dnl::boot::limine::MemoryMapRequest limine_memory_map_request;
}
