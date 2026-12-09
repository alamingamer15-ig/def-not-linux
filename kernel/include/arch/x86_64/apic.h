#ifndef DNL_X86_64_APIC_H
#define DNL_X86_64_APIC_H

#include <stdint.h>

int lapic_init(void);
int lapic_is_available(void);
void lapic_eoi(void);

#endif
