#ifndef DNL_COMPAT_LINUX_SLAB_H
#define DNL_COMPAT_LINUX_SLAB_H

#include <stddef.h>
#include "mm/heap.h"
#include "compat/linux/gfp.h"

static inline void *kmalloc(size_t size, gfp_t flags) {
    (void)flags;
    return kmalloc(size);
}
static inline void *kzalloc(size_t size, gfp_t flags) {
    (void)flags;
    return kcalloc(1u, size);
}
static inline void *kcalloc(size_t count, size_t size, gfp_t flags) {
    (void)flags;
    return kcalloc(count, size);
}
static inline void kfree(const void *pointer) {
    (void)kfree((void *)pointer);
}

#endif
