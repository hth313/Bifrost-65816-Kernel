#include <stdbool.h>
#include <bifrost.h>
#include <foenix.h>
#include <calypsi/intrinsics65816.h>

static __farfunc void empty_handler() {}

irq_handler_t handler[24] = {
  empty_handler, empty_handler, empty_handler, empty_handler,
  empty_handler, empty_handler, empty_handler, empty_handler,
  empty_handler, empty_handler, empty_handler, empty_handler,
  empty_handler, empty_handler, empty_handler, empty_handler,
  empty_handler, empty_handler, empty_handler, empty_handler,
  empty_handler, empty_handler, empty_handler, empty_handler
};

__attribute__((saveds)) __attribute__((interrupt(0xffee)))
void irq_dispatch(void) {
  uint16_t mask_bits;
  unsigned index = 0;
  mask_bits = Interrupt.pending.reg0 & ~Interrupt.mask.reg0;
  Interrupt.pending.reg0 = mask_bits;
  while ((mask_bits)) {
    if ((mask_bits & 1) != 0) {
      handler[index]();
    }
    mask_bits >>= 1;
    index++;
  }
  index = 8;
  mask_bits = Interrupt.pending.reg1 & ~Interrupt.mask.reg1;
  Interrupt.pending.reg1 = mask_bits;
  while ((mask_bits)) {
    if ((mask_bits & 1) != 0) {
      handler[index]();
    }
    mask_bits >>= 1;
    index++;
  }
  index = 16;
  mask_bits = Interrupt.pending.reg2 & ~Interrupt.mask.reg2;
  Interrupt.pending.reg2 = mask_bits;
  while ((mask_bits)) {
    if ((mask_bits & 1) != 0) {
      handler[index]();
    }
    mask_bits >>= 1;
    index++;
  }
}

void interrupt_init(void) {
  Interrupt.mask.reg0 = 0xff;
  Interrupt.mask.reg1 = 0xff;
  Interrupt.mask.reg2 = 0xff;
  Interrupt.pending.reg0 = 0xff;
  Interrupt.pending.reg1 = 0xff;
  Interrupt.pending.reg2 = 0xff;
}

SYSTEMCALL irq_handler_t irq_set_handler(int irq_num, irq_handler_t fn) {
  __interrupt_state_t state = __get_interrupt_state();
  __disable_interrupts();
  irq_handler_t old = handler[irq_num];
  handler[irq_num] = fn ? fn : empty_handler;
  __restore_interrupt_state(state);
  return old;
}

SYSTEMCALL void irq_enable(int irq_num, bool enable) {
  __interrupt_state_t state = __get_interrupt_state();
  __disable_interrupts();
  if (irq_num < 8) {
    if (enable) {
      Interrupt.mask.reg0 &= ~(1 << irq_num);
    } else {
      Interrupt.mask.reg0 |= 1 << irq_num;
    }
  }
  else if (irq_num < 16) {
    irq_num -= 8;
    if (enable) {
      Interrupt.mask.reg1 &= ~(1 << irq_num);
    } else {
      Interrupt.mask.reg1 |= 1 << irq_num;
    }
  }
  else if (irq_num < 24) {
    irq_num -= 16;
    if (enable) {
      Interrupt.mask.reg2 &= ~(1 << irq_num);
    } else {
      Interrupt.mask.reg2 |= 1 << irq_num;
    }
  }
  __restore_interrupt_state(state);
}

void irq_clear(int irq_num) {
  if (irq_num < 8) {
    Interrupt.pending.reg0 = 1 << irq_num;
  } else if (irq_num < 16) {
    Interrupt.pending.reg1 = 1 << (irq_num - 8);
  } else if (irq_num < 24) {
    Interrupt.pending.reg2 = 1 << (irq_num - 16);
  }
}
