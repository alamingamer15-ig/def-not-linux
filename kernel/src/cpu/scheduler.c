#include "cpu/scheduler.h"

static uint64_t online_cpus;

void cpu_scheduler_init(uint64_t online_mask) {
    online_cpus = online_mask ? online_mask : 1ull;
}

int cpu_scheduler_choose(uint64_t affinity_mask) {
    const uint64_t eligible = online_cpus & affinity_mask;
    if (!eligible)
        return -1;

    /* Initial bring-up is uniprocessor; SMP load balancing comes later. */
    for (uint32_t cpu = 0; cpu < DNL_CPU_MAX; ++cpu) {
        if (eligible & (1ull << cpu))
            return (int)cpu;
    }
    return -1;
}

uint64_t cpu_scheduler_online_mask(void) {
    return online_cpus;
}
