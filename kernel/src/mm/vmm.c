#include "mm/vmm.h"
#include "mm/pmm.h"

#define PAGE_MASK 0x000ffffffffff000ull
#define PAGE_PRESENT 0x001ull
#define PAGE_WRITABLE 0x002ull
#define PAGE_USER 0x004ull
#define PAGE_LARGE 0x080ull
#define PAGE_NOCACHE 0x010ull

extern uint64_t page_map_level4[];

static uint64_t *root_table;

static void zero_page(uint64_t physical) {
    volatile uint64_t *words = (volatile uint64_t *)(uintptr_t)physical;
    for (unsigned i = 0; i < 512; ++i) words[i] = 0;
}

static int canonical_address(uint64_t address) {
    const uint64_t upper = address >> 48;
    return ((address >> 47) & 1u) ? upper == 0xffffu : upper == 0;
}

static uint64_t *next_table(uint64_t *parent, unsigned index, int create) {
    const uint64_t entry = parent[index];
    if (entry & PAGE_PRESENT) {
        if (entry & PAGE_LARGE) return 0;
        return (uint64_t *)(uintptr_t)(entry & PAGE_MASK);
    }
    if (!create) return 0;

    const uint64_t physical = pmm_alloc_page();
    if (!physical) return 0;
    zero_page(physical);
    parent[index] = physical | PAGE_PRESENT | PAGE_WRITABLE;
    return (uint64_t *)(uintptr_t)physical;
}

void vmm_init(void) {
    root_table = page_map_level4;
}

int vmm_map_page(uint64_t virtual_address, uint64_t physical_address,
                 uint64_t flags) {
    if (!root_table || !canonical_address(virtual_address) ||
        (virtual_address & 0xfffu) || (physical_address & 0xfffu) ||
        (physical_address & ~PAGE_MASK))
        return -1;

    const unsigned pml4_index = (unsigned)((virtual_address >> 39) & 0x1ffu);
    const unsigned pdpt_index = (unsigned)((virtual_address >> 30) & 0x1ffu);
    const unsigned pd_index = (unsigned)((virtual_address >> 21) & 0x1ffu);
    const unsigned pt_index = (unsigned)((virtual_address >> 12) & 0x1ffu);

    uint64_t *pdpt = next_table(root_table, pml4_index, 1);
    if (!pdpt) return -1;
    uint64_t *pd = next_table(pdpt, pdpt_index, 1);
    if (!pd) return -1;
    uint64_t *pt = next_table(pd, pd_index, 1);
    if (!pt || (pt[pt_index] & PAGE_PRESENT)) return -1;

    if (flags & DNL_VM_USER) {
        root_table[pml4_index] |= PAGE_USER;
        pdpt[pdpt_index] |= PAGE_USER;
        pd[pd_index] |= PAGE_USER;
    }

    uint64_t entry_flags = PAGE_PRESENT;
    if (flags & DNL_VM_WRITABLE) entry_flags |= PAGE_WRITABLE;
    if (flags & DNL_VM_USER) entry_flags |= PAGE_USER;
    if (flags & DNL_VM_NOCACHE) entry_flags |= PAGE_NOCACHE;
    pt[pt_index] = (physical_address & PAGE_MASK) | entry_flags;
    __asm__ volatile("invlpg (%0)" : : "r"(virtual_address) : "memory");
    return 0;
}

int vmm_unmap_page(uint64_t virtual_address) {
    if (!root_table || !canonical_address(virtual_address) ||
        (virtual_address & 0xfffu))
        return -1;

    const unsigned a = (unsigned)((virtual_address >> 39) & 0x1ffu);
    const unsigned b = (unsigned)((virtual_address >> 30) & 0x1ffu);
    const unsigned c = (unsigned)((virtual_address >> 21) & 0x1ffu);
    const unsigned d = (unsigned)((virtual_address >> 12) & 0x1ffu);
    uint64_t *pdpt = next_table(root_table, a, 0);
    uint64_t *pd = pdpt ? next_table(pdpt, b, 0) : 0;
    uint64_t *pt = pd ? next_table(pd, c, 0) : 0;
    if (!pt || !(pt[d] & PAGE_PRESENT)) return -1;

    pt[d] = 0;
    __asm__ volatile("invlpg (%0)" : : "r"(virtual_address) : "memory");
    return 0;
}

uint64_t vmm_translate(uint64_t virtual_address) {
    if (!root_table || !canonical_address(virtual_address)) return 0;

    const unsigned a = (unsigned)((virtual_address >> 39) & 0x1ffu);
    const unsigned b = (unsigned)((virtual_address >> 30) & 0x1ffu);
    const unsigned c = (unsigned)((virtual_address >> 21) & 0x1ffu);
    const unsigned d = (unsigned)((virtual_address >> 12) & 0x1ffu);
    uint64_t *pdpt = next_table(root_table, a, 0);
    if (!pdpt || !(pdpt[b] & PAGE_PRESENT)) return 0;
    if (pdpt[b] & PAGE_LARGE)
        return (pdpt[b] & 0x000fffffc0000000ull) |
               (virtual_address & 0x3fffffffull);

    uint64_t *pd = (uint64_t *)(uintptr_t)(pdpt[b] & PAGE_MASK);
    if (!(pd[c] & PAGE_PRESENT)) return 0;
    if (pd[c] & PAGE_LARGE)
        return (pd[c] & 0x000fffffffe00000ull) |
               (virtual_address & 0x1fffffull);

    uint64_t *pt = (uint64_t *)(uintptr_t)(pd[c] & PAGE_MASK);
    if (!(pt[d] & PAGE_PRESENT)) return 0;
    return (pt[d] & PAGE_MASK) | (virtual_address & 0xfffull);
}
