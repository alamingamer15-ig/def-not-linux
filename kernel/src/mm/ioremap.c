#include "mm/ioremap.h"
#include "mm/vmm.h"
#include "mm/pmm.h"
#include "sync/spinlock.h"

#define IOREMAP_BASE 0xffffc90000000000ull
#define IOREMAP_PAGE_COUNT 4096u
#define IOREMAP_MAX_MAPPINGS 64u
#define IOREMAP_MAX_PAGES_PER_MAPPING IOREMAP_PAGE_COUNT

typedef struct {
    uintptr_t returned_address;
    uint32_t first_page;
    uint32_t page_count;
    uint8_t active;
} ioremap_record_t;

static uint8_t page_bitmap[IOREMAP_PAGE_COUNT];
static ioremap_record_t mappings[IOREMAP_MAX_MAPPINGS];
static dnl_spinlock_t ioremap_lock = DNL_SPINLOCK_INITIALIZER;

static int reserve_pages(uint32_t count, uint32_t *first) {
    if (!count || count > IOREMAP_MAX_PAGES_PER_MAPPING || !first)
        return -1;
    const uint64_t flags = dnl_spin_lock_irqsave(&ioremap_lock);
    for (uint32_t start = 0; start <= IOREMAP_PAGE_COUNT - count; ++start) {
        uint32_t n = 0;
        while (n < count && !page_bitmap[start + n]) ++n;
        if (n != count) {
            start += n;
            continue;
        }
        for (n = 0; n < count; ++n) page_bitmap[start + n] = 1u;
        dnl_spin_unlock_irqrestore(&ioremap_lock, flags);
        *first = start;
        return 0;
    }
    dnl_spin_unlock_irqrestore(&ioremap_lock, flags);
    return -1;
}

static void release_pages(uint32_t first, uint32_t count) {
    const uint64_t flags = dnl_spin_lock_irqsave(&ioremap_lock);
    if (first <= IOREMAP_PAGE_COUNT && count <= IOREMAP_PAGE_COUNT - first)
        for (uint32_t n = 0; n < count; ++n) page_bitmap[first + n] = 0u;
    dnl_spin_unlock_irqrestore(&ioremap_lock, flags);
}

void *dnl_ioremap(uint64_t physical_address, size_t length) {
    if (!length || physical_address > UINT64_MAX - (uint64_t)length)
        return 0;
    const uint64_t page_offset = physical_address & (DNL_PAGE_SIZE - 1u);
    const uint64_t physical_base = physical_address - page_offset;
    if (physical_base & ~0x000ffffffffff000ull)
        return 0;
    if ((uint64_t)length > UINT64_MAX - page_offset)
        return 0;
    const uint64_t span = page_offset + (uint64_t)length;
    if (span > UINT64_MAX - (DNL_PAGE_SIZE - 1u))
        return 0;
    const uint64_t pages64 = (span + DNL_PAGE_SIZE - 1u) / DNL_PAGE_SIZE;
    if (!pages64 || pages64 > IOREMAP_MAX_PAGES_PER_MAPPING)
        return 0;
    const uint32_t pages = (uint32_t)pages64;

    uint32_t first;
    if (reserve_pages(pages, &first) != 0)
        return 0;

    uintptr_t virtual_base = (uintptr_t)(IOREMAP_BASE +
        (uint64_t)first * DNL_PAGE_SIZE);
    uint32_t mapped = 0;
    for (; mapped < pages; ++mapped) {
        const uint64_t physical = physical_base +
            (uint64_t)mapped * DNL_PAGE_SIZE;
        if (vmm_map_page((uint64_t)virtual_base +
                         (uint64_t)mapped * DNL_PAGE_SIZE,
                         physical, DNL_VM_PRESENT | DNL_VM_WRITABLE |
                         DNL_VM_NOCACHE) != 0)
            break;
    }
    if (mapped != pages) {
        while (mapped) {
            --mapped;
            (void)vmm_unmap_page((uint64_t)virtual_base +
                                 (uint64_t)mapped * DNL_PAGE_SIZE);
        }
        release_pages(first, pages);
        return 0;
    }

    void *returned = (void *)(virtual_base + (uintptr_t)page_offset);
    const uint64_t flags = dnl_spin_lock_irqsave(&ioremap_lock);
    for (uint32_t i = 0; i < IOREMAP_MAX_MAPPINGS; ++i) {
        if (mappings[i].active) continue;
        mappings[i].returned_address = (uintptr_t)returned;
        mappings[i].first_page = first;
        mappings[i].page_count = pages;
        mappings[i].active = 1u;
        dnl_spin_unlock_irqrestore(&ioremap_lock, flags);
        return returned;
    }
    dnl_spin_unlock_irqrestore(&ioremap_lock, flags);

    for (uint32_t n = 0; n < pages; ++n)
        (void)vmm_unmap_page((uint64_t)virtual_base +
                             (uint64_t)n * DNL_PAGE_SIZE);
    release_pages(first, pages);
    return 0;
}

int dnl_iounmap(void *virtual_address) {
    if (!virtual_address) return -1;
    uint32_t first = 0, count = 0;
    const uint64_t flags = dnl_spin_lock_irqsave(&ioremap_lock);
    for (uint32_t i = 0; i < IOREMAP_MAX_MAPPINGS; ++i) {
        if (!mappings[i].active ||
            mappings[i].returned_address != (uintptr_t)virtual_address)
            continue;
        first = mappings[i].first_page;
        count = mappings[i].page_count;
        mappings[i].active = 0u;
        mappings[i].returned_address = 0;
        mappings[i].first_page = 0;
        mappings[i].page_count = 0;
        break;
    }
    dnl_spin_unlock_irqrestore(&ioremap_lock, flags);
    if (!count) return -1;

    const uint64_t base = IOREMAP_BASE + (uint64_t)first * DNL_PAGE_SIZE;
    for (uint32_t n = 0; n < count; ++n) {
        if (vmm_unmap_page(base + (uint64_t)n * DNL_PAGE_SIZE) != 0)
            return -1;
    }
    release_pages(first, count);
    return 0;
}
