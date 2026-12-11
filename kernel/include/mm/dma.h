#ifndef DNL_MM_DMA_H
#define DNL_MM_DMA_H

#include <stddef.h>
#include <stdint.h>

/*
 * x86-64 coherent DMA allocation.
 * Returns an identity-mapped CPU pointer and its physical DMA address.
 * The current implementation assumes a coherent platform and has no IOMMU.
 */
void *dnl_dma_alloc_coherent(size_t size, size_t alignment,
                             uint64_t dma_mask, uint64_t *dma_handle);
int dnl_dma_free_coherent(void *cpu_address, size_t size,
                          uint64_t dma_handle);

#endif
