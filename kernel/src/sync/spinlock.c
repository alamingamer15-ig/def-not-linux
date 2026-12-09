#include "sync/spinlock.h"
void dnl_spinlock_init(dnl_spinlock_t *l){if(l)__atomic_store_n(&l->value,0u,__ATOMIC_RELAXED);}
uint64_t dnl_spin_lock_irqsave(dnl_spinlock_t *l){uint64_t f;__asm__ volatile("pushfq; popq %0; cli":"=r"(f)::"memory");if(!l)return f;while(__atomic_exchange_n(&l->value,1u,__ATOMIC_ACQUIRE))__asm__ volatile("pause");return f;}
void dnl_spin_unlock_irqrestore(dnl_spinlock_t *l,uint64_t f){if(l)__atomic_store_n(&l->value,0u,__ATOMIC_RELEASE);if(f&(1ull<<9))__asm__ volatile("sti":::"memory");}
