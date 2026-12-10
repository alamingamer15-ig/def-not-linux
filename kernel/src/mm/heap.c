#include "mm/heap.h"

#define HEAP_MAGIC 0xD31F4A9B7C205E61ull
#define HEAP_ALLOCATED 1ull
#define HEAP_FLAG_MASK 0xfull
#define HEAP_BIN_COUNT 16u
#define HEAP_MIN_BLOCK 64u

typedef struct heap_block {
    uint64_t size_flags;
    uint64_t previous_size;
    uint64_t magic;
    struct heap_block *free_previous;
    struct heap_block *free_next;
    uint64_t reserved;
} heap_block_t;

static uint8_t heap_storage[DNL_HEAP_CAPACITY] __attribute__((aligned(4096)));
static heap_block_t *free_bins[HEAP_BIN_COUNT];
static uint64_t free_bytes;
static uint64_t used_bytes;
static int heap_ready;

static volatile uint32_t heap_lock_word;
static uint64_t irq_save(void) {
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0" : "=r"(flags) : : "memory");
    for (;;) {
        while (__atomic_load_n(&heap_lock_word, __ATOMIC_ACQUIRE))
            __asm__ volatile("pause");
        __asm__ volatile("cli" ::: "memory");
        uint32_t expected = 0;
        if (__atomic_compare_exchange_n(&heap_lock_word, &expected, 1u, 0,
                                        __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
            return flags;
        if (flags & (1ull << 9))
            __asm__ volatile("sti" ::: "memory");
    }
}

static void irq_restore(uint64_t flags) {
    __atomic_store_n(&heap_lock_word, 0u, __ATOMIC_RELEASE);
    if (flags & (1ull << 9))
        __asm__ volatile("sti" ::: "memory");
}

static uint64_t block_size(const heap_block_t *block) {
    return block->size_flags & ~HEAP_FLAG_MASK;
}

static unsigned bin_for(uint64_t size) {
    unsigned bin = 0;
    uint64_t scaled = size >> 6;
    while (scaled > 1 && bin + 1 < HEAP_BIN_COUNT) {
        scaled >>= 1;
        ++bin;
    }
    return bin;
}

static void bin_remove(heap_block_t *block) {
    const unsigned bin = bin_for(block_size(block));
    if (block->free_previous)
        block->free_previous->free_next = block->free_next;
    else
        free_bins[bin] = block->free_next;
    if (block->free_next)
        block->free_next->free_previous = block->free_previous;
    block->free_previous = 0;
    block->free_next = 0;
}

static void bin_insert(heap_block_t *block) {
    const unsigned bin = bin_for(block_size(block));
    block->free_previous = 0;
    block->free_next = free_bins[bin];
    if (block->free_next)
        block->free_next->free_previous = block;
    free_bins[bin] = block;
}

static void update_next_previous_size(heap_block_t *block) {
    uint8_t *next_address = (uint8_t *)block + block_size(block);
    uint8_t *heap_end = heap_storage + DNL_HEAP_CAPACITY;
    if (next_address < heap_end)
        ((heap_block_t *)next_address)->previous_size = block_size(block);
}

void heap_init(void) {
    const uint64_t flags = irq_save();
    for (unsigned i = 0; i < HEAP_BIN_COUNT; ++i)
        free_bins[i] = 0;

    heap_block_t *first = (heap_block_t *)heap_storage;
    first->size_flags = DNL_HEAP_CAPACITY;
    first->previous_size = 0;
    first->magic = HEAP_MAGIC;
    first->free_previous = 0;
    first->free_next = 0;
    first->reserved = 0;
    bin_insert(first);
    free_bytes = DNL_HEAP_CAPACITY;
    used_bytes = 0;
    heap_ready = 1;
    irq_restore(flags);
}

void *kmalloc(size_t requested) {
    if (!requested || !heap_ready)
        return 0;

    const uint64_t overhead = sizeof(heap_block_t);
    if ((uint64_t)requested > DNL_HEAP_CAPACITY - overhead)
        return 0;

    uint64_t needed = ((uint64_t)requested + overhead + 15ull) & ~15ull;
    if (needed < HEAP_MIN_BLOCK)
        needed = HEAP_MIN_BLOCK;

    const uint64_t flags = irq_save();
    heap_block_t *chosen = 0;
    for (unsigned bin = bin_for(needed); bin < HEAP_BIN_COUNT && !chosen; ++bin) {
        for (heap_block_t *it = free_bins[bin]; it; it = it->free_next) {
            if (block_size(it) >= needed) {
                chosen = it;
                break;
            }
        }
    }
    if (!chosen) {
        irq_restore(flags);
        return 0;
    }

    bin_remove(chosen);
    const uint64_t original_size = block_size(chosen);
    uint64_t actual_size = original_size;
    if (original_size - needed >= HEAP_MIN_BLOCK) {
        actual_size = needed;
        heap_block_t *remainder =
            (heap_block_t *)((uint8_t *)chosen + needed);
        remainder->size_flags = original_size - needed;
        remainder->previous_size = needed;
        remainder->magic = HEAP_MAGIC;
        remainder->free_previous = 0;
        remainder->free_next = 0;
        remainder->reserved = 0;
        update_next_previous_size(remainder);
        bin_insert(remainder);
    }

    chosen->size_flags = actual_size | HEAP_ALLOCATED;
    chosen->magic = HEAP_MAGIC;
    chosen->free_previous = 0;
    chosen->free_next = 0;
    free_bytes -= actual_size;
    used_bytes += actual_size;
    irq_restore(flags);
    return (uint8_t *)chosen + sizeof(heap_block_t);
}

void *kcalloc(size_t count, size_t size) {
    if (!count || !size || count > (size_t)-1 / size)
        return 0;
    const size_t total = count * size;
    uint8_t *memory = (uint8_t *)kmalloc(total);
    if (!memory)
        return 0;
    for (size_t i = 0; i < total; ++i)
        memory[i] = 0;
    return memory;
}

int kfree(void *pointer) {
    if (!pointer)
        return 0;

    uint8_t *payload = (uint8_t *)pointer;
    if (payload < heap_storage + sizeof(heap_block_t) ||
        payload >= heap_storage + DNL_HEAP_CAPACITY)
        return -1;

    const uint64_t flags = irq_save();
    heap_block_t *block = (heap_block_t *)(payload - sizeof(heap_block_t));
    if (block->magic != HEAP_MAGIC ||
        !(block->size_flags & HEAP_ALLOCATED)) {
        irq_restore(flags);
        return -1;
    }

    uint64_t size = block_size(block);
    block->size_flags = size;
    used_bytes -= size;
    free_bytes += size;

    uint8_t *heap_end = heap_storage + DNL_HEAP_CAPACITY;
    heap_block_t *next = (heap_block_t *)((uint8_t *)block + size);
    if ((uint8_t *)next < heap_end && next->magic == HEAP_MAGIC &&
        !(next->size_flags & HEAP_ALLOCATED)) {
        bin_remove(next);
        const uint64_t next_size = block_size(next);
        block->size_flags = size + next_size;
        size += next_size;
    }

    if (block->previous_size) {
        heap_block_t *previous =
            (heap_block_t *)((uint8_t *)block - block->previous_size);
        if (previous->magic == HEAP_MAGIC &&
            !(previous->size_flags & HEAP_ALLOCATED)) {
            bin_remove(previous);
            previous->size_flags = block_size(previous) + size;
            block = previous;
            size = block_size(block);
        }
    }

    update_next_previous_size(block);
    bin_insert(block);
    irq_restore(flags);
    return 0;
}

void *krealloc(void *pointer, size_t size) {
    if (!pointer)
        return kmalloc(size);
    if (!size) {
        (void)kfree(pointer);
        return 0;
    }

    uint8_t *payload = (uint8_t *)pointer;
    if (payload < heap_storage + sizeof(heap_block_t) ||
        payload >= heap_storage + DNL_HEAP_CAPACITY)
        return 0;

    const heap_block_t *block =
        (const heap_block_t *)(payload - sizeof(heap_block_t));
    if (block->magic != HEAP_MAGIC ||
        !(block->size_flags & HEAP_ALLOCATED))
        return 0;

    const uint64_t old_capacity = block_size(block) - sizeof(heap_block_t);
    if ((uint64_t)size <= old_capacity)
        return pointer;

    void *replacement = kmalloc(size);
    if (!replacement)
        return 0;
    uint8_t *destination = (uint8_t *)replacement;
    const uint8_t *source = (const uint8_t *)pointer;
    for (uint64_t i = 0; i < old_capacity; ++i)
        destination[i] = source[i];
    (void)kfree(pointer);
    return replacement;
}

uint64_t heap_free_bytes(void) {
    const uint64_t flags = irq_save();
    const uint64_t value = free_bytes;
    irq_restore(flags);
    return value;
}

uint64_t heap_used_bytes(void) {
    const uint64_t flags = irq_save();
    const uint64_t value = used_bytes;
    irq_restore(flags);
    return value;
}
