#include "time/timer.h"
#include "sched/task.h"
static dnl_timer_t *timers[DNL_TIMER_MAX];
static uint64_t irq_save(void){uint64_t f;__asm__ volatile("pushfq; popq %0; cli":"=r"(f)::"memory");return f;}
static void irq_restore(uint64_t f){if(f&(1ull<<9))__asm__ volatile("sti":::"memory");}
static void timer_object_destroy(dnl_kernel_object_t *object){
 dnl_timer_t *timer=(dnl_timer_t *)object;uint64_t f=irq_save();
 for(uint32_t i=0;i<DNL_TIMER_MAX;i++)if(timers[i]==timer){timers[i]=0;break;}
 timer->armed=0;irq_restore(f);
}
int dnl_timer_init(dnl_timer_t *t){
 if(!t)return -1;dnl_object_init(&t->object,DNL_OBJECT_TIMER,timer_object_destroy);
 t->deadline=0;t->armed=0;t->expired=0;wait_queue_init(&t->waiters);
 uint64_t f=irq_save();for(uint32_t i=0;i<DNL_TIMER_MAX;i++)if(!timers[i]){timers[i]=t;irq_restore(f);return 0;}
 irq_restore(f);return -1;
}
int dnl_timer_arm(dnl_timer_t *t,uint64_t delay){if(!t||!delay)return -1;uint64_t f=irq_save();t->deadline=scheduler_ticks()+delay;t->expired=0;t->armed=1;irq_restore(f);return 0;}
int dnl_timer_cancel(dnl_timer_t *t){if(!t)return -1;uint64_t f=irq_save();t->armed=0;t->expired=0;irq_restore(f);return 0;}
int dnl_timer_wait(dnl_timer_t *t){if(!t)return -1;for(;;){uint64_t f=irq_save();if(t->expired){irq_restore(f);return 0;}if(!t->armed){irq_restore(f);return -1;}int r=wait_queue_sleep(&t->waiters);irq_restore(f);if(r!=0)return -1;}}
void dnl_timer_tick(uint64_t now){for(uint32_t i=0;i<DNL_TIMER_MAX;i++){dnl_timer_t *t=timers[i];if(t&&t->armed&&now>=t->deadline){t->armed=0;t->expired=1;(void)wait_queue_wake_all(&t->waiters);}}}
