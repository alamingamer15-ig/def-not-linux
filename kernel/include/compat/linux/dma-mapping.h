#ifndef DNL_COMPAT_LINUX_DMA_MAPPING_H
#define DNL_COMPAT_LINUX_DMA_MAPPING_H

#include <stddef.h>
#include <stdint.h>
#include "mm/dma.h"

#ifndef DNL_LINUX_DMA_ADDR_T_DEFINED
#define DNL_LINUX_DMA_ADDR_T_DEFINED
typedef uint64_t dma_addr_t;
#endif
#ifndef DNL_LINUX_GFP_T_DEFINED
#define DNL_LINUX_GFP_T_DEFINED
typedef unsigned int gfp_t;
#endif

/* Minimal DMA-facing device description; not the full Linux device model. */
#ifndef DNL_LINUX_DEVICE_DMA_FIELDS
#define DNL_LINUX_DEVICE_DMA_FIELDS
struct device {
    uint64_t *dma_mask;
    uint64_t coherent_dma_mask;
};
#endif

#define DMA_BIDIRECTIONAL DNL_DMA_BIDIRECTIONAL
#define DMA_TO_DEVICE DNL_DMA_TO_DEVICE
#define DMA_FROM_DEVICE DNL_DMA_FROM_DEVICE
#define DMA_NONE 3

static inline uint64_t dnl_linux_device_dma_mask(struct device *device) {
    if (!device) return 0;
    if (device->coherent_dma_mask) return device->coherent_dma_mask;
    return device->dma_mask ? *device->dma_mask : 0;
}

static inline void *dma_alloc_coherent(struct device *device, size_t size,
                                       dma_addr_t *handle, gfp_t flags) {
    (void)flags;
    const uint64_t mask = dnl_linux_device_dma_mask(device);
    if (!mask) return 0;
    return dnl_dma_alloc_coherent(size, 4096u, mask, handle);
}

static inline void dma_free_coherent(struct device *device, size_t size,
                                     void *cpu_address, dma_addr_t handle) {
    (void)device;
    (void)dnl_dma_free_coherent(cpu_address, size, handle);
}

static inline dma_addr_t dma_map_single(struct device *device, void *address,
                                        size_t size, int direction) {
    const uint64_t mask = dnl_linux_device_dma_mask(device);
    uint64_t handle = 0;
    if (!mask || direction < DMA_BIDIRECTIONAL ||
        direction > DMA_FROM_DEVICE ||
        dnl_dma_map_single(address, size, mask,
            (dnl_dma_direction_t)direction, &handle) != 0)
        return 0;
    return handle;
}

static inline int dma_mapping_error(struct device *device,
                                    dma_addr_t address) {
    (void)device;
    return address == 0;
}

static inline void dma_unmap_single(struct device *device,
                                    dma_addr_t handle, size_t size,
                                    int direction) {
    (void)device;
    if (direction >= DMA_BIDIRECTIONAL && direction <= DMA_FROM_DEVICE)
        (void)dnl_dma_unmap_single(handle, size,
                                  (dnl_dma_direction_t)direction);
}

static inline void dma_sync_single_for_cpu(struct device *device,
                                           dma_addr_t handle, size_t size,
                                           int direction) {
    (void)device;
    if (direction >= DMA_BIDIRECTIONAL && direction <= DMA_FROM_DEVICE)
        (void)dnl_dma_sync_single_for_cpu(handle, size,
                                         (dnl_dma_direction_t)direction);
}

static inline void dma_sync_single_for_device(struct device *device,
                                              dma_addr_t handle, size_t size,
                                              int direction) {
    (void)device;
    if (direction >= DMA_BIDIRECTIONAL && direction <= DMA_FROM_DEVICE)
        (void)dnl_dma_sync_single_for_device(handle, size,
                                            (dnl_dma_direction_t)direction);
}

#endif
