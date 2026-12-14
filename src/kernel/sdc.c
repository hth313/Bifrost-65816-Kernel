/**
 * Implementation of the SDC device driver
 */

#if defined(__CALYPSI_TARGET_SYSTEM_C256__)

#include <foenix.h>
#include <errno.h>
#include "indicators.h"
#include "interrupt.h"
#include "block.h"
#include "rtc.h"
#include "sdc.h"

//
// Constants
//

#define SDC_TIMEOUT_JF 20           /* Timeout in jiffies (1/60 second) */

unsigned char g_sdc_status = SDC_STAT_NOINIT;
unsigned char g_sdc_error = 0;

/*
 * Handle insertion of an SD card
 */
__farfunc void sdc_handler() {
  /* Very simple... just flag it as uninitialized */
  g_sdc_status = SDC_STAT_NOINIT;
}

//
// Attempt to reset the SD controller
//
void sdc_reset() {
  short delay;

  // NOTE: I haven't quite figured out reset on this block... setting the reset bit
  // seems to leave the controller in an odd state.

  // *SDC_CONTROL_REG = 1;
}

//
// Return true if there is an SD card in the slot
//
short sdc_detected() {
  return (C256_IO.sdc_stat & GABE_SDC_PRESENT) == 0;
}

//
// Return true if there is an SD card is protected
//
short sdc_protected() {
  return (C256_IO.sdc_stat & GABE_SDC_WPROT) != 0;
}

//
// Turn the SDC LED on or off
//
// Inputs:
//  is_on = if 0, turn the LED off, otherwise turn the LED on
//
void sdc_set_led(short is_on) {
  ind_set(IND_SDC, is_on);
}

//
// Wait for the SDC to complete its transaction
//
// Returns:
//  0 on success, -ETIMEDOUT on timeout
//
int sdc_wait_busy() {
  long timer_ticks;
  unsigned char status;

  timer_ticks = rtc_get_jiffies() + SDC_TIMEOUT_JF;
  do {
    if (rtc_get_jiffies() > timer_ticks) {
      // If we have run out of tries, return a TIMEOUT error
      return -ETIMEDOUT;
    }
    status = SDC.trans_status;
  } while ((status & SDC_TRANS_BUSY) == SDC_TRANS_BUSY);

  return 0;
}

//
// Initialize the SDC
//
// Returns:
//  0 on success, any negative number is an error code
//
int sdc_init() {
  // Check for presence of the card

  if (!sdc_detected()) {
    // SDC_DETECTED is active 0... 1 means there is no card
    g_sdc_status = SDC_STAT_NOINIT;
    return -ENODEV;
  }

  SDC.trans_type = SDC_TRANS_INIT_SD;        // Start the INIT_SD transaction
  SDC.trans_control =SDC_TRANS_START;

  if (sdc_wait_busy() == 0) {                     // Wait for it to complete
    g_sdc_error = SDC.trans_error;         // Check for any error condition
    if (g_sdc_error == 0) {
      g_sdc_status = 0;                       // Flag that the SD has been initialized
      return 0;

    } else {
      g_sdc_status = SDC_STAT_NOINIT;
      return -EIO;
    }

  } else {
    g_sdc_status = SDC_STAT_NOINIT;
    return -ETIMEDOUT;
  }
}

//
// Read a block from the SDC
//
// Inputs:
//  lba = the logical block address of the block to read
//  buffer = the buffer into which to copy the block data
//  size = the size of the buffer.
//
// Returns:
//  number of bytes read, any negative number is an error code
//
int sdc_read(struct s_dev_block *dev, long lba, unsigned char __far * buffer, size_t size) {
  (void)dev;
  // Check for presence of the card

  if (!sdc_detected()) {
    // SDC_DETECTED is active 0... 1 means there is no card
    g_sdc_status = SDC_STAT_NOINIT;
    return -ENODEV;
  }

  /* Turn on the SDC LED */
  ind_set(IND_SDC, IND_ON);

  // Send the LBA to the SDC
  SDC.sd_addr = lba << 9;

  // Start the READ transaction

  SDC.trans_type = SDC_TRANS_READ_BLK;   // Set the transaction type to READ
  SDC.trans_control = SDC_TRANS_START;   // Start the transaction

  if (sdc_wait_busy() == 0) {                 // Wait for the transaction to complete
    g_sdc_error = SDC.trans_error;     // Check for errors

    if (g_sdc_error != 0) {
      /* Turn off the SDC LED */
      ind_set(IND_SDC, IND_OFF);
      return -EIO;

    } else {
      short count;
      short i;

      // Get the number of bytes to be read and make sure there is room
      count = SDC.rx_fifo_cnt_hi << 8 | SDC.rx_fifo_cnt_lo;
      if (count > size) {
        /* Turn off the SDC LED */
        ind_set(IND_SDC, IND_OFF);
        return -EINVAL;
      }

      for (i = 0; i < count; i++) {        // Fetch the bytes from the SDC
        buffer[i] = SDC.rx_fifo_data;
      }

      sdc_set_led(0);                     // Turn off the SDC LED

      g_sdc_error = SDC.trans_error;      // Check for errors
      if (g_sdc_error != 0) {
        /* Turn off the SDC LED */
        ind_set(IND_SDC, IND_OFF);
        return -EIO;
      } else {
        /* Turn off the SDC LED */
        ind_set(IND_SDC, IND_OFF);

        // Success: return the byte count
        return count;
      }
    }
  } else {
    /* Turn off the SDC LED */
    ind_set(IND_SDC, IND_OFF);

    return -ETIMEDOUT;
  }
}

//
// Write a block to the SDC
//
// Inputs:
//  lba = the TRACEical block address of the block to write
//  buffer = the buffer containing the data to write
//  size = the size of the buffer.
//
// Returns:
//  number of bytes written, any negative number is an error code
//
int sdc_write(struct s_dev_block *dev, long lba, const unsigned char __far * buffer, size_t size) {
  (void)dev;
  long adjusted_lba;
  short i;

  // Check for presence of the card

  if (!sdc_detected()) {
    // SDC_DETECTED is active 0... 1 means there is no card
    g_sdc_status = SDC_STAT_NOINIT;
    return -ENODEV;
  }

  /* Turn on the SDC LED */
  ind_set(IND_SDC, IND_ON);

  if (size <= SDC_SECTOR_SIZE) {
    // Copy the data to the SDC, if there isn't too much...
    for (i = 0; i < size; i++) {
      SDC.tx_fifo_data = buffer[i];
    }

    if (size < SDC_SECTOR_SIZE) {
      // If we copied less than a block's worth, pad the rest with 0s...
      for (i = 0; i < SDC_SECTOR_SIZE - size; i++) {
        SDC.tx_fifo_data = 0;
      }
    }

  } else {
    /* Turn off the SDC LED */
    ind_set(IND_SDC, IND_OFF);

    // If size is too big, return a BOUNDS error
    return -EINVAL;
  }

  // Send the LBA to the SDC
  SDC.sd_addr = lba << 9;

  // Start the WRITE transaction

  SDC.trans_type = SDC_TRANS_WRITE_BLK;  // Set the transaction type to WRITE
  SDC.trans_control = SDC_TRANS_START;   // Start the transaction

  if (sdc_wait_busy() == 0) {            // Wait for the transaction to complete
    g_sdc_error = SDC.trans_error;       // Check for errors

    if (g_sdc_error != 0) {
      /* Turn off the SDC LED */
      ind_set(IND_SDC, IND_OFF);

      return -EIO;

    } else {
      /* Turn off the SDC LED */
      ind_set(IND_SDC, IND_OFF);

      // Success: return the byte count
      return size;
    }
  } else {
    /* Turn off the SDC LED */
    ind_set(IND_SDC, IND_OFF);

    return -ETIMEDOUT;
  }
}

//
// Return the status of the SDC
//
// Returns:
//  the status of the device
//
int sdc_status() {
  int status = g_sdc_status;

  if (sdc_detected()) {
    // Add the PRESENT flag, if the card is inserted
    status |= SDC_STAT_PRESENT;
  }

  if (sdc_protected()) {
    // Add the PROTECTED flag, if the card is write-protected
    status |= SDC_STAT_PROTECTED;
  }

  return status;
}

//
// Return any error code of the SDC
//
// Returns:
//  the error code of the device
//
short sdc_error() {
  return g_sdc_error;
}

//
// Ensure that any pending writes to teh device have been completed
//
// Returns:
//  0 on success, any negative number is an error code
//
int sdc_flush() {
  return 0;           // We don't buffer writes... always return success
}

//
// Return the count of sectors in this SD card
//
short sdc_sector_count() {
  // TODO: implement this!
  return 1000;
}

#define SDC_GET_SECTOR_COUNT 1
#define SDC_GET_SECTOR_SIZE 2
#define SDC_GET_BLOCK_SIZE 3

//
// Issue a control command to the device
//
// Inputs:
//  command = the number of the command to send
//  buffer = pointer to bytes of additional data for the command
//  size = the size of the buffer
//
// Returns:
//  0 on success, any negative number is an error code
//
int sdc_ioctrl(struct s_dev_block *dev, short command, unsigned char __far * buffer, size_t size) {
  (void)dev;
  unsigned long *p_dword;
  unsigned short *p_word;
  unsigned long *p_lba_word;

  switch (command) {
  case SDC_GET_SECTOR_COUNT:
    p_lba_word = (unsigned long *)buffer;
    *p_lba_word = sdc_sector_count();
    break;

  case SDC_GET_SECTOR_SIZE:
    // Return the size of a sector... always 512
    p_word = (unsigned short *)buffer;
    *p_word = SDC_SECTOR_SIZE;
    break;

  case SDC_GET_BLOCK_SIZE:
    // We don't know what the block size is... return 1
    p_dword = (unsigned long *)buffer;
    *p_dword = 1;
    break;

  default:
    break;
  }

  return 0;
}

//
// Install the SDC driver
//
int sdc_install() {
  t_dev_block dev;                    // bdev_register copies the data, so we'll allocate this on the stack

  /* Install an interrupt handler to catch insertion of a card */
  irq_set_handler(InterruptSD, sdc_handler);
  irq_enable(InterruptSD, true);

  sdc_reset();

  dev.number = BDEV_SD0;
  dev.name = "SD0";
  dev.init = sdc_init;
  dev.read = sdc_read;
  dev.write = sdc_write;
  dev.flush = sdc_flush;
  dev.status = sdc_status;
  dev.ioctrl = sdc_ioctrl;

  return bdev_register(&dev);
}

#endif // __CALYPSI_TARGET_SYSTEM_C256__
