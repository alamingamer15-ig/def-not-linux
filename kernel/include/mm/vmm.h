#ifndef DNL_MM_VMM_H
#define DNL_MM_VMM_H

#include <stdint.h>

#define DNL_VM_PRESENT  (1ull << 0)
#define DNL_VM_WRITABLE (1ull << 1)
#define DNL_VM_USER     (1ull << 2)
#define DNL_VM_NOCACHE  (1ull << 4)

#define DNL_USER_VIRTUAL_BASE 0x0000000100000000ull
#define DNL_USER_VIRTUAL_LIMIT 0x0000008000000000ull

typedef struct {
    uint64_t root_physical;
} dnl_address_space_t;

void vmm_init(void);
int vmm_map_page(uint64_t virtual_address, uint64_t physical_address,
                 uint64_t flags);
int vmm_unmap_page(uint64_t virtual_address);
uint64_t vmm_translate(uint64_t virtual_address);

int vmm_address_space_create(dnl_address_space_t *space);
void vmm_address_space_destroy(dnl_address_space_t *space);
int vmm_address_space_map_page(dnl_address_space_t *space,
                               uint64_t virtual_address,
                               uint64_t physical_address, uint64_t flags);
int vmm_address_space_unmap_page(dnl_address_space_t *space,
                                 uint64_t virtual_address);
uint64_t vmm_address_space_translate(const dnl_address_space_t *space,
                                     uint64_t virtual_address);
int vmm_user_range_valid(const dnl_address_space_t *space,
                         uint64_t address, uint64_t length, int write);
int vmm_address_space_activate(const dnl_address_space_t *space);
void vmm_activate_kernel(void);

#endif
