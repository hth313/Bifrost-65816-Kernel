/**
 * Implementation of block device routines
 */

#include <stdio.h>
#include <errno.h>
#include "block.h"

t_dev_block g_block_devs[BDEV_DEVICES_MAX];

//
// Initialize the block driver system
//
void bdev_init_system() {
  int i;

  for (i = 0; i < BDEV_DEVICES_MAX; i++) {
    g_block_devs[i].number = 0;
    g_block_devs[i].name = 0;
  }
}

//
// Register a block device driver
//
SYSTEMCALL short bdev_register(p_dev_block device) {
  short dev;

  dev = device->number;
  if (dev < BDEV_DEVICES_MAX) {
    // Copy the device description into the master table

    p_dev_block bdev = &g_block_devs[dev];
    bdev->number = device->number;
    bdev->name = device->name;
    bdev->data = device->data;
    bdev->init = device->init;
    bdev->read = device->read;
    bdev->write = device->write;
    bdev->status = device->status;
    bdev->flush = device->flush;
    bdev->ioctrl = device->ioctrl;
    return 0;
  } else {
    return -ENODEV;
  }
}

//
// Initialize the device
//
// Inputs:
//  dev = the number of the device
//
// Returns:
//  0 on success, any negative number is an error code
//
int bdev_init(int dev) {
  int ret = -ENODEV;

  if (dev < BDEV_DEVICES_MAX) {
    p_dev_block bdev = &g_block_devs[dev];
    if (bdev->number == dev) {
      ret = bdev->init(bdev);
    }
  }

  return ret;
}

//
// Read a block from the device
//
// Inputs:
//  dev = the number of the device
//  lba = the logical block address of the block to read
//  buffer = the buffer into which to copy the block data
//  size = the size of the buffer.
//
// Returns:
//  number of bytes read, any negative number is an error code
//
size_t bdev_read(int dev, long lba, unsigned char __far * buffer, size_t size) {
  int ret = -ENODEV;

  if (dev < BDEV_DEVICES_MAX) {
    p_dev_block bdev = &g_block_devs[dev];
    if (bdev->number == dev) {
      ret = bdev->read(bdev, lba, buffer, size);
    }
  }

  return ret;
}

//
// Write a block from the device
//
// Inputs:
//  dev = the number of the device
//  lba = the logical block address of the block to write
//  buffer = the buffer containing the data to write
//  size = the size of the buffer.
//
// Returns:
//  number of bytes written, any negative number is an error code
//
SYSTEMCALL size_t bdev_write(int dev, long lba, const unsigned char __far * buffer, size_t size) {
  short ret = -ENODEV;

  if (dev < BDEV_DEVICES_MAX) {
    p_dev_block bdev = &g_block_devs[dev];
    if (bdev->number == dev)
      ret = bdev->write(bdev, lba, buffer, size);
  }

  return ret;
}

//
// Return the status of the block device
//
// Inputs:
//  dev = the number of the device
//
// Returns:
//  the status of the device
//
int bdev_status(int dev) {
  int ret = -ENODEV;

  if (dev < BDEV_DEVICES_MAX) {
    p_dev_block bdev = &g_block_devs[dev];
    if (bdev->number == dev)
      ret = bdev->status(bdev);
  }

  return ret;
}

//
// Ensure that any pending writes to teh device have been completed
//
// Inputs:
//  dev = the number of the device
//
// Returns:
//  0 on success, any negative number is an error code
//
SYSTEMCALL int bdev_flush(int dev) {
  int ret = -ENODEV;

  if (dev < BDEV_DEVICES_MAX) {
    p_dev_block bdev = &g_block_devs[dev];
    if (bdev->number == dev)
      return bdev->flush(bdev);
  }

  return ret;
}

//
// Issue a control command to the device
//
// Inputs:
//  dev = the number of the device
//  command = the number of the command to send
//  buffer = pointer to bytes of additional data for the command
//  size = the size of the buffer
//
// Returns:
//  0 on success, any negative number is an error code
//
SYSTEMCALL int bdev_ioctrl(int dev, short command, unsigned char __far * buffer, size_t size) {
  int ret = -ENODEV;

  if (dev < BDEV_DEVICES_MAX) {
    p_dev_block bdev = &g_block_devs[dev];
    if (bdev->number == dev)
      ret =  bdev->ioctrl(bdev, command, buffer, size);
  }

  return ret;
}
