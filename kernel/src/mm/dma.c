#include "mm/dma.h"
#include "mm/pmm.h"

static int is_power_of_two(uint64_t value) {
    return value && !(value & (value - 1u));
}

void *dnl_dma_alloc_coherent(size_t size, size_t alignment,
                             uint64_t dma_mask, uint64_t *dma_handle) {
    if (!size || !dma_handle || dma_mask < DNL_PAGE_SIZE)
        return 0;
    if (!alignment)
        alignment = (size_t)DNL_PAGE_SIZE;
    if (alignment < DNL_PAGE_SIZE)
        alignment = (size_t)DNL_PAGE_SIZE;
    if (!is_power_of_two((uint64_t)alignment))
        return 0;

    const uint64_t requested = (uint64_t)size;
    if (requested > UINT64_MAX - (DNL_PAGE_SIZE - 1u))
        return 0;
    const uint64_t pages =
        (requested + DNL_PAGE_SIZE - 1u) / DNL_PAGE_SIZE;
    const uint64_t alignment_pages =
        (uint64_t)alignment / DNL_PAGE_SIZE;
    const uint64_t physical = pmm_alloc_contiguous(
        pages, alignment_pages, dma_mask);
    if (!physical)
        return 0;

    volatile uint64_t *words = (volatile uint64_t *)(uintptr_t)physical;
    const uint64_t word_count = (pages * DNL_PAGE_SIZE) / sizeof(uint64_t);
    for (uint64_t i = 0; i < word_count; ++i)
        words[i] = 0;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);

    *dma_handle = physical;
    return (void *)(uintptr_t)physical;
}

int dnl_dma_free_coherent(void *cpu_address, size_t size,
                          uint64_t dma_handle) {
    if (!cpu_address || !size ||
        (uint64_t)(uintptr_t)cpu_address != dma_handle ||
        (dma_handle & (DNL_PAGE_SIZE - 1u)))
        return -1;
    const uint64_t requested = (uint64_t)size;
    if (requested > UINT64_MAX - (DNL_PAGE_SIZE - 1u))
        return -1;
    const uint64_t pages =
        (requested + DNL_PAGE_SIZE - 1u) / DNL_PAGE_SIZE;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    for (uint64_t i = 0; i < pages; ++i) {
        if (pmm_free_page(dma_handle + i * DNL_PAGE_SIZE) != 0)
            return -1;
    }
    return 0;
}
