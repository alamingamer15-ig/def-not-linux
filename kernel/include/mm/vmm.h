#ifndef DNL_MM_VMM_H
#define DNL_MM_VMM_H

#include <stdint.h>

#define DNL_VM_PRESENT  (1ull << 0)
#define DNL_VM_WRITABLE (1ull << 1)
#define DNL_VM_USER     (1ull << 2)
#define DNL_VM_NOCACHE  (1ull << 4)

void vmm_init(void);
int vmm_map_page(uint64_t virtual_address, uint64_t physical_address,
                 uint64_t flags);
int vmm_unmap_page(uint64_t virtual_address);
uint64_t vmm_translate(uint64_t virtual_address);

#endif
