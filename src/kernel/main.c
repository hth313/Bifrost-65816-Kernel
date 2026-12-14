#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <bifrost.h>
#include <foenix.h>
#include <calypsi/intrinsics65816.h>

#include "interrupt.h"

#if defined(C256)
#include "txt_c256.h"
#elif defined(F256)
#include "txt_f256.h"
#endif

#include "boot.h"
#include "block.h"
#include "channel.h"
#include "console.h"

#include "sdc.h"

#include "fsys.h"
#include "ps2.h"
#include "rtc.h"

#include "fatfs/ff.h"

const char* VolumeStr[FF_VOLUMES] = { "sd0", "sd1" };

extern unsigned long __memory_start;

extern void __farfunc msbasic_start(void);

t_sys_info info;

/*
 * Initialize the kernel systems.
 */
void initialize() {
  long target_jiffies;
  int i;
  int res;

#if defined(C256)
  txt_c256_install();
  //txt_mem_install();
//  txt_init_screen(TXT_SCREEN_MEM_C256);
#elif defined(F256)
  txt_f256_install();
  //txt_mem_install();
//  txt_init_screen(TXT_SCREEN_MEM_F256);
#error Cannot identify screen setup
#endif

  interrupt_init();
  cdev_init_system();   // Initialize the channel device system
  bdev_init_system();   // Initialize the channel device system
  con_install();
  sdc_install();
  ps2_init();

  fsys_init();

#if HAS_COMMON_SERIAL
  ser_init();
  ser_install_all();
#endif
}

SYSTEMCALL uint16_t sys_get_dip(void) {
#if defined(__CALYPSI_TARGET_SYSTEM_C256__)
  return C256_IO.dip_switch;
#elif defined(__CALYPSI_TARGET_SYSTEM_F256__)
  return SystemControl.dip_switch; /* or 0 if not exposed yet */
#else
  return 0;
#endif
}

SYSTEMCALL void sys_enter_debug(void) {
  extern int CalypsiDebugger(void);
  CalypsiDebugger(); // This will not return
}

SYSTEMCALL void sys_warm_boot(void) {
  __disable_interrupts();

  /* Reset stack pointer to top of stack so repeated warm boots never leak stack */
  __asm(".extern _DirectPageStart\n"
        "clc\n"
        "xce\n"
        "rep #0x38\n"
        "lda ##.sectionEnd stack\n"
        "tcs\n"
        "lda ##_DirectPageStart\n"
        "tcd\n");

  initialize();
  __enable_interrupts();

  /* Enter BASIC directly (skipping autoboot) */
  msbasic_start(); /* or sys_enter_debug() until BASIC is linked */
}

void main(int argc, char * argv[]) {

  initialize();
  autoboot();

  sys_enter_debug();
}
