#include "ipc/port.h"
static uint64_t irq_save(void){uint64_t f;__asm__ volatile("pushfq; popq %0; cli":"=r"(f)::"memory");return f;}
static void irq_restore(uint64_t f){if(f&(1ull<<9))__asm__ volatile("sti":::"memory");}
void dnl_port_init(dnl_port_t *p){if(!p)return;dnl_object_init(&p->object,DNL_OBJECT_PORT,0);p->head=0;p->count=0;wait_queue_init(&p->receivers);}
int dnl_port_send(dnl_port_t *p,const dnl_message_t *m){if(!p||!m||m->length>DNL_PORT_MESSAGE_BYTES)return -1;uint64_t f=irq_save();if(p->count==DNL_PORT_CAPACITY){irq_restore(f);return -2;}uint32_t tail=(p->head+p->count)%DNL_PORT_CAPACITY;p->messages[tail]=*m;++p->count;(void)wait_queue_wake_one(&p->receivers);irq_restore(f);return 0;}
int dnl_port_receive(dnl_port_t *p,dnl_message_t *m){if(!p||!m)return -1;for(;;){uint64_t f=irq_save();if(p->count){*m=p->messages[p->head];p->head=(p->head+1u)%DNL_PORT_CAPACITY;--p->count;irq_restore(f);return 0;}int r=wait_queue_sleep(&p->receivers);irq_restore(f);if(r!=0)return -1;}}
