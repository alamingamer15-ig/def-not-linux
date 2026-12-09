#include "boot/limine_requests.hpp"

#define LIMINE_COMMON_MAGIC \
    0xc7b1dd30df4c8b88ULL, \
    0x0a82e883a194f07bULL

extern "C" {

[[gnu::used, gnu::section(".limine_requests_start"), gnu::aligned(8)]]
const uint64_t limine_requests_start[4] = {
    0xf6b8f4b39de7d1aeULL,
    0xfab91a6940fcb9cfULL,
    0x785c6ed015d3e316ULL,
    0x181e920a7852b9d9ULL
};

[[gnu::used, gnu::section(".limine_requests"), gnu::aligned(8)]]
volatile uint64_t limine_base_revision[3] = {
    0xf9562b2d5c95a6c8ULL,
    0x6a7b384944536bdcULL,
    3
};

[[gnu::used, gnu::section(".limine_requests"), gnu::aligned(8)]]
volatile dnl::boot::limine::BootloaderInfoRequest limine_bootloader_info_request = {
    { LIMINE_COMMON_MAGIC, 0xf55038d8e2a1202fULL, 0x279426fcf5f59740ULL },
    0,
    nullptr
};

[[gnu::used, gnu::section(".limine_requests"), gnu::aligned(8)]]
volatile dnl::boot::limine::CommandLineRequest limine_command_line_request = {
    { LIMINE_COMMON_MAGIC, 0x4b161536e598651eULL, 0xb390ad4a2f1f303aULL },
    0,
    nullptr
};

[[gnu::used, gnu::section(".limine_requests"), gnu::aligned(8)]]
volatile dnl::boot::limine::HhdmRequest limine_hhdm_request = {
    { LIMINE_COMMON_MAGIC, 0x48dcf1cb8ad2b852ULL, 0x63984e959a98244bULL },
    0,
    nullptr
};

[[gnu::used, gnu::section(".limine_requests"), gnu::aligned(8)]]
volatile dnl::boot::limine::MemoryMapRequest limine_memory_map_request = {
    { LIMINE_COMMON_MAGIC, 0x67cf3d9d378a806fULL, 0xe304acdfc50c3c62ULL },
    0,
    nullptr
};

[[gnu::used, gnu::section(".limine_requests_end"), gnu::aligned(8)]]
const uint64_t limine_requests_end[2] = {
    0xadc0e0531bb10d03ULL,
    0x9572709f31764c62ULL
};

} // extern "C"

#undef LIMINE_COMMON_MAGIC
