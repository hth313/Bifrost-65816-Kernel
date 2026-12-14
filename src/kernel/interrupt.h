#ifndef __interrupt_H
#define __interrupt_H

void interrupt_init(void);
void irq_dispatch(void);
void irq_clear(int irq_num);

#endif // __interrupt_H
