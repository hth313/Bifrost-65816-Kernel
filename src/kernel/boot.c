#include <stdbool.h>
#include <stdint.h>
#include <bifrost.h>
#include "boot.h"

typedef struct {
  uint8_t signature1;       /* 0xF8 */
  uint8_t signature2;       /* 0x16 */
  uint8_t version;          /* 0x00 */
  uint8_t reserved;
  boot_entry_t start_address;
} boot_record_t;

static bool is_valid_boot_record(const boot_record_t __far *rec) {
  return (rec->signature1 == 0xf8) &&
         (rec->signature2 == 0x16) &&
         (rec->version == 0);
}

void autoboot(void) {
#if defined(__CALYPSI_TARGET_SYSTEM_F256__)
  const boot_record_t __far *cart = (const boot_record_t __far *)0x100000UL;
  if (is_valid_boot_record(cart) && cart->start_address) {
    cart->start_address();
  }
#endif

  long entry = 0;
  if (fsys_load("0:/AUTOEXEC.PGZ", 0, &entry) == 0 && entry) {
    ((boot_entry_t)entry)();
  }
}
