/*
 * Declarations for access the bq4802LY real time clock
 */

#ifndef __RTC_H
#define __RTC_H

#include <bifrost.h>
//#include "sys_macros.h"
#include "sys_types.h"

extern unsigned to_bcd(unsigned n);
extern unsigned from_bcd(unsigned bcd);

/*
 * Initialize the RTC
 */
extern void rtc_init();

/*
 * Make sure the RTC tick counter is enabled
 */
extern void rtc_enable_ticks();

/*
 * Get the number of jiffies since the system last booted.
 *
 * NOTE: a jiffie is 1/60 of a second. This timer will not be
 *       100% precise, so it should be used for timeout purposes
 *       where precision is not critical.
 *
 * Returns:
 * the number of jiffies since the last reset
 */
extern long rtc_get_jiffies();

#endif // __RTC_H
