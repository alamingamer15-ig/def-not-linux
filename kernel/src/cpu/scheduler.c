#include "cpu/scheduler.h"

static uint64_t online_cpus;
static volatile uint32_t placement_cursor;

void cpu_scheduler_init(uint64_t online_mask) {
    online_cpus = online_mask ? online_mask : 1ull;
    __atomic_store_n(&placement_cursor, 0u, __ATOMIC_RELEASE);
}

int cpu_scheduler_choose(uint64_t affinity_mask) {
    const uint64_t eligible = __atomic_load_n(&online_cpus, __ATOMIC_ACQUIRE) &
                              affinity_mask;
    if (!eligible)
        return -1;
    const uint32_t start =
        __atomic_fetch_add(&placement_cursor, 1u, __ATOMIC_RELAXED);
    for (uint32_t n = 0; n < DNL_CPU_MAX; ++n) {
        const uint32_t cpu = (start + n) % DNL_CPU_MAX;
        if (eligible & (1ull << cpu))
            return (int)cpu;
    }
    return -1;
}

uint64_t cpu_scheduler_online_mask(void) {
    return __atomic_load_n(&online_cpus, __ATOMIC_ACQUIRE);
}
