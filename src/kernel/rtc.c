/*
 * Definitions for access the bq4802LY real time clock
 */

#include <time.h>
#include <foenix.h>
#include <calypsi/intrinsics65816.h>
#include "interrupt.h"
#include "rtc.h"

static long rtc_ticks;

unsigned to_bcd(unsigned n) {
  return n + (n / 10) * 6;
}

unsigned from_bcd(unsigned bcd) {
  return ((bcd >> 4) * 10) + (bcd & 0x0f);
}

/*
 * Interrupt handler for the real time clock
 */
__farfunc void rtc_handle_int() {
  /* Reading RTC flags clears the bq4802 interrupt flag (clear-on-read) */
  (void) RTC.flags;
  rtc_ticks++;
}

/*
 * Initialize the RTC
 */
void rtc_init() {
  rtc_ticks = 0;

  RTC.rates = RTC_RATE_15ms;

  /* Make sure the RTC is on */
  RTC.control = (RTC.control & 0x07) | RTC_STOP;
  (void) RTC.flags;
  RTC.enables = RTC_PIE;
  irq_set_handler(InterruptRTC, rtc_handle_int);
  irq_enable(InterruptRTC, true);


  /*
   * For the moment: Every so often, the RTC interrupt gets acknowledged
   * without clearing the flags. Until I can sort out why, I will use
   * the SOF A interrupt as a surrogate for the RTC jiffie timer
   */

  // /* Set the periodic interrupt to 15 millisecs */
  // *RTC_RATES = RTC_RATE_15ms;
  //
  // int_register(INT_RTC, rtc_handle_int);
  //
  // /* Enable the periodic interrupt */
  // flags = *RTC_FLAGS;
  // *RTC_ENABLES = RTC_PIE;
  // rtc_ticks = 0;
  //
  // int_enable(INT_RTC);
}

/*
 * Make sure the RTC tick counter is enabled
 */
void rtc_enable_ticks() {
  /* Set the periodic interrupt to 15 millisecs */
  RTC.rates = RTC_RATE_15ms;
  (void) RTC.flags;
  RTC.enables = RTC_PIE;
  irq_enable(InterruptRTC, true);
}

/*
 * Set the time on the RTC
 *
 * Inputs:
 * time = pointer to a t_time record containing the correct time
 */
SYSTEMCALL void rtc_set_time(const struct tm __far * time) {
  unsigned full_year = time->tm_year + 1900;
  unsigned century = full_year / 100;
  unsigned year    = full_year - (century * 100);

  /* Compute the BCD values for the time */

  unsigned century_bcd = to_bcd(century);
  unsigned year_bcd = to_bcd(year);

  /* Temporarily disable updates to the clock */
  RTC.control |= RTC_UTI;

  /* Set the time in the RTC */

  RTC.century = century_bcd;
  RTC.year = year_bcd;
  RTC.month = to_bcd(time->tm_mon + 1);
  RTC.dow = to_bcd(time->tm_wday + 1);
  RTC.time_days = to_bcd(time->tm_mday);
  RTC.time_hours = to_bcd(time->tm_hour);
  RTC.time_minutes = to_bcd(time->tm_min);
  RTC.time_seconds = to_bcd(time->tm_sec);

  RTC.control |= RTC_2412;

  /* Keep oscillator running (STOPn = 1), 24h mode (2412 = 1), and clear UTI (0) */
  RTC.control = (RTC.control & ~RTC_UTI) | RTC_2412 | RTC_STOP;
}

/*
 * Get the time on the RTC
 *
 * Inputs:
 * time = pointer to a t_time record in which to put the current time
 */
SYSTEMCALL void rtc_get_time(struct tm __far *time) {
  unsigned char ctrl;
  unsigned century_bcd, year_bcd, month_bcd, day_bcd;
  unsigned dow_bcd, hour_bcd, min_bcd, sec_bcd;

  /* Temporarily disable updates to the clock for an atomic snapshot */
  ctrl = RTC.control;
  RTC.control = ctrl | RTC_UTI;

  century_bcd = RTC.century;
  year_bcd    = RTC.year;
  month_bcd   = RTC.month;
  day_bcd     = RTC.time_days;
  dow_bcd     = RTC.dow;
  hour_bcd    = RTC.time_hours;
  min_bcd     = RTC.time_minutes;
  sec_bcd     = RTC.time_seconds;

  /* Re-enable updates to the clock (keep oscillator running, clear UTI) */
  RTC.control = (ctrl & ~RTC_UTI) | RTC_STOP;

  /* Fill out the ISO C struct tm record */
  time->tm_year  = (from_bcd(century_bcd) * 100 + from_bcd(year_bcd)) - 1900;
  time->tm_mon   = from_bcd(month_bcd) - 1;
  time->tm_mday  = from_bcd(day_bcd);
  time->tm_wday  = from_bcd(dow_bcd) - 1;
  time->tm_hour  = from_bcd(hour_bcd & 0x3f);
  time->tm_min   = from_bcd(min_bcd);
  time->tm_sec   = from_bcd(sec_bcd);
  time->tm_yday  = 0;
  time->tm_isdst = -1;
}

long rtc_get_jiffies() {
  __interrupt_state_t state = __get_interrupt_state();
  __disable_interrupts();
  long jiffies = rtc_ticks;
  __restore_interrupt_state(state);
  return jiffies;
}
