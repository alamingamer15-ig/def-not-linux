#include "ipc/event.h"
static uint64_t irq_save(void){uint64_t f;__asm__ volatile("pushfq; popq %0; cli":"=r"(f)::"memory");return f;}
static void irq_restore(uint64_t f){if(f&(1ull<<9))__asm__ volatile("sti":::"memory");}
void dnl_event_init(dnl_event_t *e,int manual,int initial){if(!e)return;dnl_object_init(&e->object,DNL_OBJECT_EVENT,0);e->signaled=initial?1u:0u;e->manual_reset=manual?1u:0u;wait_queue_init(&e->waiters);}
int dnl_event_signal(dnl_event_t *e){if(!e)return -1;uint64_t f=irq_save();e->signaled=1u;if(e->manual_reset)(void)wait_queue_wake_all(&e->waiters);else (void)wait_queue_wake_one(&e->waiters);irq_restore(f);return 0;}
int dnl_event_reset(dnl_event_t *e){if(!e)return -1;uint64_t f=irq_save();e->signaled=0u;irq_restore(f);return 0;}
int dnl_event_wait(dnl_event_t *e){if(!e)return -1;for(;;){uint64_t f=irq_save();if(e->signaled){if(!e->manual_reset)e->signaled=0u;irq_restore(f);return 0;}int r=wait_queue_sleep(&e->waiters);irq_restore(f);if(r!=0)return -1;}}
