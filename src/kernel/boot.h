/**
 * @file boot.c
 * @author your name (you@domain.com)
 * @brief Boot sequence control code for managing loading up the user's control code
 * @version 0.1
 * @date 2024-06-09
 *
 * @copyright Copyright (c) 2024
 *
 */

#ifndef __boot_h__
#define __boot_h__

#include <stdint.h>

typedef __attribute__((far)) void (*boot_entry_t)(void);

/**
 * @brief Handle automatic boot from cartridge or SD card.
 *
 */
void autoboot(void);

#endif
