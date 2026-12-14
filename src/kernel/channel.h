/**
 * Definitions support low level channel device drivers
 *
 * A channel or stream is a sequence of bytes that may be read or written to.
 *
 * Examples include: console, serial port, an open file, etc.
 */

#ifndef __CHANNEL_H
#define __CHANNEL_H

#include <bifrost.h>
//#include "constants.h"
//#include "sys_macros.h"
#include "sys_types.h"

/*
 * Preset channel device numbers
 */

#define CDEV_DEVICES_MAX    8       // The maximum number of channel devices we will support
#define CHAN_MAX            16      // The maximum number of open channels we will support
#define CHAN_DATA_SIZE      32      // The number of bytes in the channel's data area

/*
 * Channel devices
 */

#define CDEV_CONSOLE 0
#define CDEV_EVID 1
#define CDEV_COM1 2
#define CDEV_COM2 3
#define CDEV_LPT 4
#define CDEV_MIDI 5
#define CDEV_FILE 6

/*
 * Channel status bits
 */

#define CDEV_STAT_EOF       0x01    // The channel has reached the end of the data
#define CDEV_STAT_ERROR     0x02    // The channel has encountered some error
#define CDEV_STAT_READABLE  0x04    // The channel has data to read (read will not block)
#define CDEV_STAT_WRITABLE  0x08    // The channel can accept data (write will not block)

/*
 * Initialize the channel driver system
 */
extern void cdev_init_system();

/*
 * Register a channel device driver
 *
 * Inputs:
 * p_dev_chan = pointer to the description of the channel device
 */
extern int cdev_register(const p_dev_chan device);

/*
 * Get a free channel
 *
 * Inputs:
 * the device to associate with the channel
 *
 * Returns:
 * A pointer to the free channel, 0 if none are available.
 */
extern p_channel chan_alloc(int dev);

/*
 * Return a channel to the pool of unused channels
 *
 * Inputs:
 * chan = a pointer to the channel record to return to the kernel
 */
extern void chan_free(p_channel chan);

/*
 * Return a pointer to the channel record for a given channel handle.
 *
 * Inputs:
 * c = the number of the channel
 *
 * Returns:
 * a pointer to the channel record.
 */
extern p_channel chan_get_record(short c);

/*
 * Initialize the device
 *
 * Inputs:
 *  dev = the number of the device
 *
 * Returns:
 *  0 on success, any negative number is an error code
 */
extern short cdev_init(short dev);

/*
 * Open a channel
 *
 * Inputs:
 * dev = the device number to have a channel opened
 * path = a "path" describing how the device is to be open
 * mode = is the device to be read, written, both?
 *
 * Returns:
 * the number of the channel opened, negative number on error
 */
extern int chan_open(int dev, const uint8_t __far * path, int mode);

/*
 * Close a channel
 *
 * Inputs:
 * chan = the number of the channel to close
 *
 * Returns:
 * nothing useful
 */
extern int chan_close(int chan);

/*
 * Read a line from the channel
 *
 * Inputs:
 *  channel = the number of the channel
 *  buffer = the buffer into which to copy the channel data
 *  size = the size of the buffer.
 *
 * Returns:
 *  number of bytes read, any negative number is an error code
 */
extern int chan_readline(int channel, uint8_t __far * buffer, size_t size);

/*
 * Read a single uint8_t from the channel
 *
 * Inputs:
 *  channel = the number of the channel
 *
 * Returns:
 *  the value read (if negative, error)
 */
extern int chan_read_b(int channel);

/*
 * Write a single uint8_t to the device
 *
 * Inputs:
 *  channel = the number of the channel
 *  b = the uint8_t to write
 *
 * Returns:
 *  0 on success, a negative value on error
 */
extern int chan_write_b(short channel, uint8_t b);

/*
 * Return the status of the channel device
 *
 * Inputs:
 *  channel = the number of the channel
 *
 * Returns:
 *  the status of the device
 */
extern int chan_status(short channel);

/*
 * Issue a control command to the device
 *
 * Inputs:
 *  channel = the number of the channel
 *  command = the number of the command to send
 *  buffer = pointer to bytes of additional data for the command
 *  size = the size of the buffer
 *
 * Returns:
 *  0 on success, any negative number is an error code
 */
extern int chan_ioctrl(short channel, short command, uint8_t * buffer, short size);

/**
 * Return the device associated with the channel
 *
 * @param channel the ID of the channel to query
 * @return the ID of the device associated with the channel, negative number for error
 */
extern int chan_device(short channel);

/**
 * Swap the channel ID assignments for two channels
 *
 * Before call: channel1 = "Channel A", channel2 = "Channel B"
 * After call: channel1 = "Channel B", channel2 = "Channel A"
 *
 * @param channel1 the ID of one of the channels
 * @param channel2 the ID of the other channel
 * @return 0 on success, any other number is an error
 */
extern int chan_swap(short channel1, short channel2);

#endif
