#include "boot/boot_info.hpp"
#include "boot/limine_requests.hpp"

using namespace dnl::boot;
using namespace dnl::boot::limine;

namespace {

[[noreturn]] void halt_forever() {
    asm volatile("cli" ::: "memory");

    for (;;) {
        asm volatile("hlt");
    }
}

} // namespace

extern "C" [[noreturn]] void kernel_entry() {
    asm volatile("cld" ::: "cc", "memory");

    // Limine sets the third base-revision element to zero when
    // the requested base revision is supported.
    if (limine_base_revision[2] != 0) {
        halt_forever();
    }

    HhdmResponse* hhdm = limine_hhdm_request.response;
    MemoryMapResponse* memory_map = limine_memory_map_request.response;

    if (hhdm == nullptr || memory_map == nullptr ||
        memory_map->entries == nullptr || memory_map->entry_count == 0) {
        halt_forever();
    }

    BootloaderInfoResponse* loader = limine_bootloader_info_request.response;
    CommandLineResponse* command_line = limine_command_line_request.response;

    BootInfo info{};
    info.structure_size = sizeof(BootInfo);
    info.version = BOOT_INFO_VERSION;
    info.architecture = Architecture::X86_64;
    info.hhdm_offset = hhdm->offset;
    info.memory_map_count = memory_map->entry_count;
    info.memory_map =
        reinterpret_cast<MemoryRegion* const*>(memory_map->entries);
    info.bootloader_name = loader ? loader->name : nullptr;
    info.bootloader_version = loader ? loader->version : nullptr;
    info.command_line = command_line ? command_line->command_line : nullptr;

    kernel_main(&info);
}
