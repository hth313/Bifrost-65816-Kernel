/**
 * Kernel calls for file system access
 *
 * This version will be a wrapper around the FATfs file system.
 * In theory, there could be other implementations.
 *
 */

#include <ctype.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include <bifrost.h>

#include "block.h"
#include "channel.h"
#if HAS_FLOPPY
#include "dev/fdc.h"
#endif
#include "fsys.h"
#include "fatfs/ff.h"

#define MAX_DRIVES      8       /* Maximum number of drives */
#define MAX_DIRECTORIES 8       /* Maximum number of open directories */
#define MAX_FILES       8       /* Maximum number of open files */
#define MAX_LOADERS     10      /* Maximum number of file loaders */
#define MAX_EXT         4

/*
 * Types
 */

typedef struct s_loader_record {
  unsigned char status;                   /* Is the loader registered or not */
  char extension[MAX_EXT];                /* The file extension for this file loader */
  p_file_loader loader;                   /* Pointer to the loader */
} t_loader_record, *p_loader_record;

/**
 * Module variables
 */

FATFS g_drive[MAX_DRIVES];                  /* File system for each logical drive */
unsigned char g_dir_state[MAX_DIRECTORIES]; /* Whether or not a directory record is allocated */
DIR g_directory[MAX_DIRECTORIES];           /* The directory information records */
unsigned char g_fil_state[MAX_FILES];       /* Whether or not a file descriptor is allocated */
FIL g_file[MAX_FILES];                      /* The file descriptors */
t_dev_chan g_file_dev;                      /* The descriptor to use for the file channels */
t_loader_record g_file_loader[MAX_LOADERS]; /* Array of file types the loader will understand */
char g_current_directory[MAX_PATH_LEN];     /* Our current working directory */

static int strcicmp(const char *a, const char *b) {
  while (1) {
    int d = tolower(*a) - tolower(*b);
    if (d != 0 || !*a) return d;
    a++;
    b++;
  }
}

/**
 * Convert a FATFS FRESULT code to errno codes
 *
 * Inputs:
 * r = the FRESULT code from a FATFS call
 *
 * Output:
 * The corresponding errno (0 on success)
 */
static int fresult_to_errno(FRESULT r) {
  switch (r) {
  case FR_OK:                  return 0;
  case FR_DISK_ERR:            return -EIO;
  case FR_INT_ERR:             return -EIO;
  case FR_NOT_READY:           return -EBUSY;     /* or -ENODEV */
  case FR_NO_FILE:             return -ENOENT;
  case FR_NO_PATH:             return -ENOENT;
  case FR_INVALID_NAME:        return -EINVAL;
  case FR_DENIED:              return -EACCES;
  case FR_EXIST:               return -EEXIST;
  case FR_INVALID_OBJECT:      return -EBADF;
  case FR_WRITE_PROTECTED:     return -EROFS;
  case FR_INVALID_DRIVE:       return -ENODEV;
  case FR_NOT_ENABLED:         return -ENODEV;
  case FR_NO_FILESYSTEM:       return -ENODEV;    /* or -EINVAL */
  case FR_MKFS_ABORTED:        return -EIO;
  case FR_TIMEOUT:             return -ETIMEDOUT; /* or -EBUSY */
  case FR_LOCKED:              return -EACCES;
  case FR_NOT_ENOUGH_CORE:     return -ENOMEM;
  case FR_TOO_MANY_OPEN_FILES: return -EMFILE;
  case FR_INVALID_PARAMETER:   return -EINVAL;
  default:                     return -EIO;
  }
}

/**
 * Make sure the status of the drive is up to date for the given path
 *
 * @param path
 */
void fsys_update_stat(const char * path) {
  char buffer[20];
  int i;

  if (path[0] != '/') {
    // The root was not specified... get it from the current working directory
    strncpy(buffer, g_current_directory, 20);
  } else {
    // The root was specified... work with the data in the path
    strncpy(buffer, path, 20);
  }

  // Make sure the path is lower case
  for (i = 0; i < strlen(buffer); i++) {
    char c = buffer[i];
    if ((c >= 'A') && (c <= 'Z')) {
      buffer[i] = tolower(c);
    }
  }

#if HAS_FLOPPY
  if (strncmp(buffer, "/fd", 3) == 0) {
    // If the drive is the floppy drive, force the drive to spin up and check for a disk change
    // this will update the fdc_status, which will be seen by FatFS and treated appropriately
    bdev_ioctrl(BDEV_FD0, FDC_CTRL_CHECK_CHANGE, 0, 0);
  }
#endif
}

/**
 * Attempt to open a file given the path to the file and the mode.
 *
 * Inputs:
 * path = the ASCIIZ string containing the path to the file.
 * mode = the mode (e.g. r/w/create)
 *
 * Returns:
 * the channel ID for the open file (negative if error)
 */
SYSTEMCALL int fsys_open(const char __far * path, int mode) {
  p_channel chan = 0;
  int fd = -1;

  // If the file being opened is on the floppy drive, make sure the FDC status
  // is updated correctly for disk change by spinning up the motor and checking the DIR register
  fsys_update_stat(path);

  /* Allocate a file handle */

  for (unsigned i = 0; i < MAX_FILES; i++) {
    if (g_fil_state[i] == 0) {
      g_fil_state[i] = 1;
      fd = i;
      break;
    }
  }

  if (fd < 0) {
    return -EMFILE;
  }

  /* Allocate a channel */

  chan = chan_alloc(CDEV_FILE);
  if (chan) {
    chan->dev = CDEV_FILE;
    FRESULT result = f_open(&g_file[fd], path, mode);
    if (result == 0) {
      chan->data[0] = fd & 0xff;      /* file handle in the channel data block */
      return chan->number;
    } else {
      /* There was an error... deallocate the channel and file descriptor */
      g_fil_state[fd] = 0;
      chan_free(chan);
      return fresult_to_errno(result);
    }

  } else {
    /* We couldn't allocate a channel... return our file descriptor */
    g_fil_state[fd] = 0;
    return -EMFILE;
  }
}

/**
 * Close access to a previously open file.
 *
 * Inputs:
 * c = the channel ID for the file
 *
 * Returns:
 * 0 on success, negative number on failure
 */
SYSTEMCALL int fsys_close(int c) {
  p_channel chan = 0;
  int fd = 0;

  chan = chan_get_record(c);          /* Get the channel record */
  fd = chan->data[0];                 /* Get the file descriptor number */

  f_close(&g_file[fd]);               /* Close the file in FATFS */
  chan_free(chan);                    /* Return the channel to the pool */
  g_fil_state[fd] = 0;                /* Return the file descriptor to the pool. */

  return 0;
}

/**
 * N.B.: fsys_open returns a channel ID, and fsys_close accepts a channel ID.
 * read and write access, seek, eof status, etc. will be handled by the channel
 * calls.
 */

/**
 * Attempt to open a directory for scanning
 *
 * Inputs:
 * path = the path to the directory to open
 *
 * Returns:
 * the handle to the directory if >= 0. An error if < 0
 */
SYSTEMCALL int fsys_opendir(const char __far * path) {
  int dir = -1;
  FRESULT fres;

  // Make sure our status is updated for the drive indicated by the path
  fsys_update_stat(path);

  /* Allocate a directory handle */
  for (unsigned i = 0; i < MAX_DIRECTORIES; i++) {
    if (g_dir_state[i] == 0) {
      g_dir_state[i] = 1;
      dir = i;
      break;
    }
  }

  if (dir < 0) {
    return -EMFILE;
  } else {
    /* Try to open the directory */
    if (path[0] == 0) {
      char cwd[128];
      fsys_get_cwd(cwd, 128);
      fres = f_opendir(&g_directory[dir], cwd);
    } else {
      fres = f_opendir(&g_directory[dir], path);
    }
    if (fres != FR_OK) {
      /* If there was a problem, return an error number */
      return fresult_to_errno(fres);
    } else {
      /* Otherwise, allocate and return the handle */
      g_dir_state[dir] = 1;
      return dir;
    }
  }
}

/**
 * Close a previously open directory
 *
 * Inputs:
 * dir = the directory handle to close
 *
 * Returns:
 * 0 on success, negative number on error
 */
SYSTEMCALL int fsys_closedir(int dir) {
  if (g_dir_state[dir]) {
    /* Close and deallocate the handle */
    f_closedir(&g_directory[dir]);
    g_dir_state[dir] = 0;
  }

  return 0;
}

/**
 * Attempt to read an entry from an open directory
 *
 * Inputs:
 * dir = the handle of the open directory
 * file = pointer to the t_file_info structure to fill out.
 *
 * Returns:
 * 0 on success, negative number on failure
 */
SYSTEMCALL int fsys_readdir(int dir, t_file_info __far * file) {
  FILINFO finfo;

  if (g_dir_state[dir]) {
    FRESULT fres = f_readdir(&g_directory[dir], &finfo);
    if (fres != FR_OK) {
      return fresult_to_errno(fres);
    } else {
      int i;

      /* Copy file information into the kernel table */
      file->size = finfo.fsize;
      file->date = finfo.fdate;
      file->time = finfo.ftime;
      file->attributes = finfo.fattrib;

      for (i = 0; i < MAX_PATH_LEN; i++) {
        file->name[i] = finfo.fname[i];
        if (file->name[i] == 0) {
          break;
        }
      }

      return 0;
    }
  } else {
    return -EBADF;
  }
}

/**
 * Check to see if the file is present.
 * If it is not, return a file not found error.
 * If it is, populate the file info record
 *
 * Inputs:
 * path = the path to the file to check
 * file = pointer to a file info record to fill in, if the file is found.
 */
SYSTEMCALL int fsys_stat(const char __far * path, t_file_info __far * file) {
  FRESULT fres;
  FILINFO finfo;
  char match1[10], match2[10];
  int i = 0;

  // If the file being checked is on the floppy drive, make sure the FDC status
  // is updated correctly for disk change by spinning up the motor and checking the DIR register
  fsys_update_stat(path);

  // FatFS's f_stat function does not handle root directories so bodge this in...
  // For each drive...
  for (i = 0; i < FF_VOLUMES; i++) {
    // Compute two legitimate paths to it
    strcpy(match1, "/");
    strcat(match1, (char *)VolumeStr[i]);
    strcpy(match2, match1);
    strcat(match2, "/");

    // Check to see if the path is the same (barring letter case)
    if ((strcicmp(path, match1) == 0) || (strcicmp(path, match2) == 0)) {
      // It's a match... return the record for it
      file->size = 0;
      file->date = 0;
      file->time = 0;
      file->attributes = FSYS_AM_DIR;
      strcpy(file->name, (char *)VolumeStr[i]);
      return 0;
    }
  }

  fres = f_stat(path, &finfo);
  if (fres == FR_OK) {
    int i;

    /* Copy file information into the kernel table */
    file->size = finfo.fsize;
    file->date = finfo.fdate;
    file->time = finfo.ftime;
    file->attributes = finfo.fattrib;

    for (i = 0; i < MAX_PATH_LEN; i++) {
      file->name[i] = finfo.fname[i];
      if (file->name[i] == 0) {
        break;
      }
    }

    return 0;

  } else {
    /* There was an error... return it to the caller */
    return fresult_to_errno(fres);
  }
}

/**
 * Open a directory given the path and search for the first file matching the pattern.
 *
 * Inputs:
 * path = the path to the directory to search
 * pattern = the file name pattern to search for
 * file = pointer to the t_file_info structure to fill out
 *
 * Returns:
 * the directory handle to use for subsequent calls if >= 0, error if negative
 */
SYSTEMCALL int fsys_findfirst(const char __far * path, const char __far * pattern, t_file_info __far * file) {
  FILINFO finfo;
  FRESULT fres = -1;
  int dir = 0;

  // If the path being queried is on the floppy drive, make sure the FDC status
  // is updated correctly for disk change by spinning up the motor and checking the DIR register
  fsys_update_stat(path);

  /* Allocate a directory handle */
  for (unsigned i = 0; i < MAX_DIRECTORIES; i++) {
    if (g_dir_state[i] == 0) {
      g_dir_state[i] = 1;
      dir = i;
      break;
    }
  }

  if (dir < 0) {
    return -EMFILE;

  } else {
    fres = f_findfirst(&g_directory[dir], &finfo, path, pattern);
    if (fres != FR_OK) {
      return fresult_to_errno(fres);

    } else {
      int i;

      /* Copy file information into the kernel table */
      file->size = finfo.fsize;
      file->date = finfo.fdate;
      file->time = finfo.ftime;
      file->attributes = finfo.fattrib;

      for (i = 0; i < MAX_PATH_LEN; i++) {
        file->name[i] = finfo.fname[i];
        if (file->name[i] == 0) {
          break;
        }
      }

      return dir;
    }
  }
}

/**
 * Open a directory given the path and search for the first file matching the pattern.
 *
 * Inputs:
 * dir = the handle to the directory (returned by fsys_findfirst) to search
 * file = pointer to the t_file_info structure to fill out
 *
 * Returns:
 * 0 on success, error if negative
 */
SYSTEMCALL int fsys_findnext(int dir, t_file_info __far * file) {
  FILINFO finfo;
  FRESULT fres;

  if (g_dir_state[dir]) {
    fres = f_findnext(&g_directory[dir], &finfo);
    if (fres != FR_OK) {
      return fresult_to_errno(fres);

    } else {
      int i;

      /* Copy file information into the kernel table */
      file->size = finfo.fsize;
      file->date = finfo.fdate;
      file->time = finfo.ftime;
      file->attributes = finfo.fattrib;

      for (i = 0; i < MAX_PATH_LEN; i++) {
        file->name[i] = finfo.fname[i];
        if (file->name[i] == 0) {
          break;
        }
      }

      return 0;
    }
  } else {
    return -EBADF;
  }
}

/**
 * Create a directory
 *
 * Inputs:
 * path = the path of the directory to create.
 *
 * Returns:
 * 0 on success, negative number on failure.
 */
SYSTEMCALL int fsys_mkdir(const char __far * path) {
  FRESULT result;

  // If the directory being created is on the floppy drive, make sure the FDC status
  // is updated correctly for disk change by spinning up the motor and checking the DIR register
  fsys_update_stat(path);

  result = f_mkdir(path);
  if (result == FR_OK) {
    return 0;
  } else {
    return fresult_to_errno(result);
  }
}

/**
 * Delete a file or directory
 *
 * Inputs:
 * path = the path of the file or directory to delete.
 *
 * Returns:
 * 0 on success, negative number on failure.
 */
SYSTEMCALL int fsys_delete(const char __far * path) {
  FRESULT result;

  // If the path being deleted is on the floppy drive, make sure the FDC status
  // is updated correctly for disk change by spinning up the motor and checking the DIR register
  fsys_update_stat(path);

  result = f_unlink(path);
  if (result == FR_OK) {
    return 0;
  } else {
    return fresult_to_errno(result);
  }
}

/**
 * Rename a file or directory
 *
 * Inputs:
 * old_path = the current path to the file
 * new_path = the new path for the file
 *
 * Returns:
 * 0 on success, negative number on failure.
 */
SYSTEMCALL int fsys_rename(const char __far * old_path, const char __far * new_path) {
  FRESULT fres;

  // If the path being renamed is on the floppy drive, make sure the FDC status
  // is updated correctly for disk change by spinning up the motor and checking the DIR register
  fsys_update_stat(old_path);

  fres = f_rename(old_path, new_path);
  if (fres != 0) {
    return fresult_to_errno(fres);
  } else {
    return 0;
  }
}

/**
 * Change the current working directory (and drive)
 *
 * Inputs:
 * path = the path that should be the new current
 *
 * Returns:
 * 0 on success, negative number on failure.
 */
SYSTEMCALL int fsys_set_cwd(const char __far * path) {
  FRESULT result;

  /* Send the path to FatFS */
  result = f_chdir(path);
  if (result == FR_OK) {
    /* Set our copy of the current directory */
    f_getcwd(g_current_directory, MAX_PATH_LEN);
    return 0;
  } else {
    return fresult_to_errno(result);
  }
}

/**
 * Get the current working drive and directory
 *
 * Inputs:
 * path = the buffer in which to store the directory
 * size = the size of the buffer in bytes
 *
 * Returns:
 * 0 on success, negative number on failure.
 */
SYSTEMCALL int fsys_get_cwd(char __far * path, size_t size) {
  strncpy(path, g_current_directory, size);
  return 0;
}

int fchan_init() {
  /* Nothing needed here */
  return 0;
}

/**
 * Channel driver routines for files.
 */
FIL * fchan_to_file(t_channel * chan) {
  short fd;

  fd = chan->data[0];         /* Get the file descriptor number */
  if (fd < MAX_FILES) {
    return &g_file[fd];     /* Return the pointer to the file descriptor */
  } else {
    return 0;               /* Return NULL if fd is out of range */
  }
}

/**
 * Read a a buffer from the device
 */
size_t fchan_read(t_channel * chan, uint8_t __far * buffer, size_t size) {
  FIL * file;
  FRESULT result;
  unsigned total_read;

  file = fchan_to_file(chan);
  if (file) {
    result = f_read(file, buffer, size, &total_read);
    if (result == FR_OK) {
      return total_read;
    } else {
      return fresult_to_errno(result);
    }
  }

  return -EBADF;
}

/**
 * Read a line of text from the device
 */
int fchan_readline(t_channel * chan, uint8_t __far * buffer, size_t size) {
  FIL * file;
  char * result;
  int total_read;
  char *char_buffer = (char*) buffer;

  file = fchan_to_file(chan);
  if (file) {
    result = f_gets(char_buffer, size, file);
    if (result) {
      return strlen(char_buffer);
    } else {
      return fresult_to_errno(f_error(file));
    }
  }

  return -EBADF;
}

/**
 * read a single byte from the device
 */
int fchan_read_b(t_channel * chan) {
  FRESULT result;
  FIL * file;
  unsigned total_read;
  char buffer[2];

  file = fchan_to_file(chan);
  if (file) {
    result = f_read(file, buffer, 1, &total_read);
    if (result == FR_OK) {
      return buffer[0] & 0x00ff;
    } else {
      return fresult_to_errno(result);
    }
  }

  return -EBADF;

  return 0;
}

/**
 * Write a buffer to the device
 */
size_t fchan_write(p_channel chan, const uint8_t __far * buffer, size_t size) {
  FIL * file;
  FRESULT result;
  unsigned total_written;

  file = fchan_to_file(chan);
  if (file) {
    result = f_write(file, buffer, size, &total_written);
    if (result == FR_OK) {
      return (short)total_written;
    } else {
      return fresult_to_errno(result);
    }
  }

  return -EBADF;
}

/**
 * Write a single unsigned char to the device
 */
int fchan_write_b(t_channel * chan, const unsigned char b) {
  FIL * file;
  FRESULT result;
  unsigned total_written;
  unsigned char buffer[1];

  file = fchan_to_file(chan);
  if (file) {
    buffer[0] = b;
    result = f_write(file, buffer, 1, &total_written);
    if (result == FR_OK) {
      return (short)total_written;
    } else {
      return fresult_to_errno(result);
    }
  }

  return -EBADF;
}

/**
 * Get the status of the device
 */
int fchan_status(t_channel * chan) {
  FIL * file;
  FRESULT result;
  int total_written;

  file = fchan_to_file(chan);
  if (file) {
    int status = 0;

    if (f_eof(file)) {
      status |= CDEV_STAT_EOF;
    }

    if (f_error(file) != FR_OK) {
      status |= CDEV_STAT_ERROR;
    }

    return status;
  }

  return -EBADF;
}

/**
 * Ensure that any pending writes to the device have been completed
 */
int fchan_flush(t_channel * chan) {
  FIL * file;
  FRESULT result;
  int total_written;

  file = fchan_to_file(chan);
  if (file) {
    result = f_sync(file);
    return fresult_to_errno(result);
  }

  return -EBADF;
}

/**
 * Attempt to move the "cursor" position in the channel
 */
long fchan_seek(t_channel * chan, long position, int whence) {
  FIL * file;
  FRESULT result;
  FSIZE_t new_position;

  file = fchan_to_file(chan);
  if (file) {
    if (whence == SEEK_SET) {
      /* Position relative to the start of the file */
      result = f_lseek(file, position);
      return fresult_to_errno(result);

    } else if (whence == SEEK_CUR) {
      /* Position relative to the current position */
      long current = f_tell(file);
      result = f_lseek(file, current + position);
      return fresult_to_errno(result);

    } else if (whence == SEEK_END) {
      /* Position relative to the end of the file */
      result = f_lseek(file, f_size(file) + position);
      return fresult_to_errno(result);
    } else {
      return -EINVAL;
    }
  }

  return -EBADF;
}

/**
 * Issue a control command to the device
 */
int fchan_ioctrl(t_channel * chan, short command, unsigned char * buffer, short size) {
  return 0;
}

/*
 * Mount, or remount the block device
 *
 * For the hard drive, this need be called only once, but for removable
 * devices, this should be called whenever the media has changed.
 *
 * Inputs:
 * bdev = the number of the block device to mount or re-mount
 *
 * Returns:
 * 0 on success, any other number is an error
 */
short fsys_mount(int bdev) {
  FRESULT fres;
  char drive[3];
  drive[0] = '0' + (char)bdev;
  drive[1] = ':';
  drive[2] = 0;

  fres = f_mount(&g_drive[bdev], drive, 0);
  if (fres != FR_OK) {
    return fresult_to_errno(fres);
  } else {
    return 0;
  }
}

/*
 * Get the label for the drive holding the path
 *
 * Inputs:
 * path = path to the drive
 * label = buffer that will hold the label... should be at least 35 bytes
 */
int fsys_get_label(const char __far * path, char __far * label) {
  // If the drive being queried is the floppy drive, make sure the FDC status
  // is updated correctly for disk change by spinning up the motor and checking the DIR register
  fsys_update_stat(path);

  FRESULT fres = f_getlabel(path, label, 0);
  if (fres != FR_OK) {
    return fresult_to_errno(fres);
  } else {
    return 0;
  }
}

/*
 * Set the label for the drive holding the path
 *
 * Inputs:
 * drive = drive number
 * label = buffer that holds the label
 */
int fsys_set_label(int drive, const char __far * label) {
  FRESULT fres;
  char buffer[80];

  // If the drive being labeled is on the floppy drive, make sure the FDC status
  // is updated correctly for disk change by spinning up the motor and checking the DIR register
#if HAS_FLOPPY
  if (drive == BDEV_FD0) {
    bdev_ioctrl(BDEV_FD0, FDC_CTRL_CHECK_CHANGE, 0, 0);
  }
#endif

  sprintf(buffer, "%d:%s", drive, label);
  fres = f_setlabel(buffer);
  if (fres != FR_OK) {
    return fresult_to_errno(fres);
  } else {
    return 0;
  }
}

unsigned char workspace[FF_MAX_SS * 4];

/*
 * Format a drive
 *
 * Inputs:
 * drive = drive number
 * label = the label to apply to the drive
 */
SYSTEMCALL int fsys_mkfs(int drive, const char __far * label) {
  char buffer[80];
  FRESULT fres;

  sprintf(buffer, "%d:", drive);
  fres = f_mkfs(buffer, 0, workspace, FF_MAX_SS * 4);
  if (fres != FR_OK) {
    return fresult_to_errno(fres);
  } else {
    return 0;
  }
}


/*
 * Default loader to be used if file extension does not match a known file format
 * but a destination address is provided
 *
 * Inputs:
 * path = the path to the file to load
 * destination = the destination address (0 for use file's address)
 * start = pointer to the long variable to fill with the starting address
 *         (0 if not an executable, any other number if file is executable
 *         with a known starting address)
 *
 * Returns:
 * 0 on success, negative number on error
 */
int fsys_default_loader(int chan, long destination, long * start) {
  int n = -EIO;
  unsigned char * dest = (unsigned char *)destination;

  /* The default loader cannot be used to load executable files, so clear the start address */
  *start = 0;

  while (1) {
    n = chan_read(chan, dest, DEFAULT_CHUNK_SIZE);
    if (n > 0) {
      /* If we transferred some bytes, keep going */
      dest += n;
    } else {
      /* If we got back nothing or an error, stop and return */
      break;
    }
  }
  return n;
}

/* Loader for the PGZ binary file format
 * Supports both the original 24-bit PGZ format and the new 32-bit PGZ format
 *
 * The PGZ format:
 * First byte: ASCII "Z" for 24-bit PGZ, ASCII "z" for 32-bit PGZ
 * Remaining bytes are segments of two types:
 * 1) Data segment.
 *    Each data segment starts with an address, which is either 24-bit or 32-bit long, depending on
 *    which flavor of PGZ is used. The address expressed in little-endian form and is the starting
 *    address of the destination for this data block.
 *    Immediately following the address is the size of the block, also either 24-bits or 32-bits,
 *    and also in little-endian form. This size is the number of bytes in the data segment.
 *    Immediately following the size are the data bytes (as many as were specified in the size field)
 *
 * 2) Start segment.
 *    A data segment consists of the same address and size fields as the data segment, but the size
 *    is 0. The start segment specifies the starting address of the executable. The start segment
 *    is not required unless the PGZ is intended as an executable file. If none is present, the
 *    PGZ can be loaded but not executed. There should be at most one start segment in a PGZ file,
 *    if more than one is present, only the last will be honored.
 *
 * Inputs:
 * path = the path to the file to load
 * destination = the destination address (ignored for PGX)
 * start = pointer to the long variable to fill with the starting address
 *         (0 if not an executable, any other number if file is executable
 *         with a known starting address)
 *
 * Returns:
 * 0 on success, negative number on error
 */
int fsys_pgz_loader(int chan, long destination, long * start) {
  unsigned char * chunk = 0;
  unsigned char * dest = 0;
  uint32_t file_idx = 0;          /* Offset within the file */
  uint32_t segment_idx = 0;       /* Offset within a segment */
  uint32_t address = 0xffffffff;  /* Current segment address */
  uint32_t count = 0xffffffff;    /* Current segment size */
  short use_32bits = 0;           /* File format is either 24-bit or 32-bit */
  uint32_t size_idx = 0;          /* Expected offset for first byte of the size */
  uint32_t data_idx = 0;          /* Expected offset for the first byte of the data */
  short result = 0;

  /* Allocate the buffer we'll use for reading the file */
  chunk = malloc(DEFAULT_CHUNK_SIZE);
  if (chunk == 0) {
    result = -ENOMEM;

  } else {
    /* We have our buffer... start reading chunks into it */
    while (result == 0) {
      /* Try to read a chunk of data */
      short n = chan_read(chan, chunk, DEFAULT_CHUNK_SIZE);
      if (n > 0) {
        int i;
        for (i = 0; i < n; i++, file_idx++) {
          if (file_idx == 0) {
            /* Signature byte... must be either "Z", or "z" */
            if (chunk[i] == 'Z') {
              /* PGZ 24-bit signature byte */
              use_32bits = 0;
              size_idx = 3;
              data_idx = 6;

            } else if (chunk[i] == 'z') {
              /* PGZ 32-bit signature byte */
              use_32bits = 1;
              size_idx = 4;
              data_idx = 8;

            } else {
              /* Signature byte does not match expectation */
              return -ENOEXEC;
            }

          } else {
            /* We're in the segments... */
            if ((segment_idx >= 0) && (segment_idx < size_idx)) {
              /* We're in the address bytes */
              switch (segment_idx) {
              case 0:
                address = (uint32_t)chunk[i];
                count = -1;
                break;
              case 1:
                address = address | ((uint32_t)chunk[i])  << 8;
                break;
              case 2:
                address = address | ((uint32_t)chunk[i]) << 16;
                break;
              case 3:
                address = address | ((uint32_t)chunk[i]) << 24;
                break;
              }

            } else if ((segment_idx >= size_idx) && (segment_idx < data_idx)) {
              /* We're in the size bytes */
              switch (segment_idx - size_idx) {
              case 0:
                dest = (unsigned char *)address;
                count = (uint32_t)chunk[i];
                break;
              case 1:
                count = count | ((uint32_t)chunk[i]) << 8;
                break;
              case 2:
                count = count | ((uint32_t)chunk[i]) << 16;
                if (!use_32bits && count == 0) {
                  *start = address;
                }
                break;
              case 3:
                count = count | ((uint32_t)chunk[i]) << 24;
                if (use_32bits && count == 0) {
                  *start = address;
                }
                break;
              }
            } else {
              /* We're in the data bytes */
              if (segment_idx - data_idx < count) {
                *dest++ = chunk[i];
              }
            }

            segment_idx++;
            if (count >= 0) {
              if (segment_idx >= data_idx + count) {
                /* If we've reached the end of the segment, start the next */
                segment_idx = 0;
                address = -1;
                count = -1;
              }
            }
          }
        }

      } else {
        /* We've reached the end of the file */
        break;
      }
    }
  }

  if (chunk != 0) {
    free(chunk);
  }
  return result;
}

/*
 * Loader for the PGX binary file format
 *
 * Inputs:
 * path = the path to the file to load
 * destination = the destination address (ignored for PGX)
 * start = pointer to the long variable to fill with the starting address
 *         (0 if not an executable, any other number if file is executable
 *         with a known starting address)
 *
 * Returns:
 * 0 on success, negative number on error
 */
int fsys_pgx_loader(int chan, long destination, long * start) {
#ifdef __CALYPSI_TARGET_65816__
  const char signature[] = "PGX\x01";
#else
  const char signature[] = "PGX\x02";
#endif
  unsigned char * chunk = 0;
  unsigned char * dest = 0;
  long file_idx = 0;
  long address = 0;
  short result = 0;

  chunk = malloc(DEFAULT_CHUNK_SIZE);
  if (chunk == 0) {
    result = -ENOMEM;

  } else {
    /* We have our buffer... start reading chunks into it */
    short n = 1;

    while (result == 0) {
      /* Try to read a chunk of data */
      n = chan_read(chan, chunk, DEFAULT_CHUNK_SIZE);
      if (n > 0) {
        short i;

        /* Loop through all the bytes of the chunk that we read */
        for (i = 0; i < n; i++, file_idx++) {
          if (file_idx < 4) {
            /* Check that the first four bytes match the signature for this CPU */
            if (chunk[i] != signature[i]) {
              /* If signature does not match, quit */
              result = -ENOEXEC;
              break;
            }

          } else if (file_idx < 8) {
            /* Parse the next four bytes as the target address */
            address = (address << 8) + chunk[i];

          } else {
            /* Treat the remaining bytes as data */
            if (file_idx == 8) {
              /* For the first data byte, set our destination pointer */
              dest = (unsigned char *)address;
            }

            /* Store the data in the destination address */
            *dest++ = chunk[i];
          }
        }
      } else if (n < 0) {
        /* We got an error while reading... pass it to the caller */
        result = n;
        break;
      } else if (n == 0) {
        break;
      }
    }
  }

  /* Start address is the first byte of the data */
  *start = address;

  if (chunk != 0) {
    free(chunk);
  }
  return result;
}

static bool loader_exists(const char * extension) {
  int i;
  for (i = 0; i < MAX_LOADERS; i++) {
    if (g_file_loader[i].status) {
      if (strcmp(g_file_loader[i].extension, extension) == 0) {
        return true;
      }
    }
  }
  return false;
}

static bool get_app_ext(const char * path, char * extension) {
  char * point = strrchr(path, '.');
  extension[0] = 0;
  if (point != 0) {
    point++;
    for (int i = 0; i < MAX_EXT; i++) {
      char c = *point++;
      if (c) {
        extension[i] = toupper(c);
      } else {
        extension[i] = 0;
        return true;
      }
    }
    return true;
  } else {
    return false;
  }
}

static int fsys_load_ext(const char * path, const char * extension, long destination, long * start) {
  int i;
  short chan = -1;
  p_file_loader loader = 0;

  if (extension[0] == 0) {
    if (destination != 0) {
      /* If a destination was specified, just load it into memory without interpretation */
      loader = fsys_default_loader;

    } else {
      /* Couldn't find a file extension to find the correct loader */
      return -EINVAL;
    }
  }

  /* Find the loader for the file extension */
  for (i = 0; i < MAX_LOADERS; i++) {
    if (g_file_loader[i].status) {
      if (strcmp(g_file_loader[i].extension, extension) == 0) {
        /* If the extensions match, pass back the loader */
        loader = g_file_loader[i].loader;
      }
    }
  }

  if (loader == 0) {
    if (destination != 0) {
      /* If a destination was specified, just load it into memory without interpretation */
      loader = fsys_default_loader;

    } else {
      return -EINVAL;
    }
  }

  /* Open the file for reading */
  chan = fsys_open(path, FA_READ);
  if (chan >= 0) {
    /* If it opened correctly, load the file */
    short result = loader(chan, destination, start);
    fsys_close(chan);
    return result;
  } else {
    /* File open returned an error... pass it along */
    return chan;
  }
}


/*
 * Load a file into memory at the designated destination address.
 *
 * If destination = 0, the file must be in a recognized binary format
 * that specifies its own loading address.
 *
 * Inputs:
 * path = the path to the file to load
 * destination = the destination address (0 for use file's address)
 * start = pointer to the long variable to fill with the starting address
 *         (0 if not an executable, any other number if file is executable
 *         with a known starting address)
 *
 * Returns:
 * 0 on success, negative number on error
 */
SYSTEMCALL int fsys_load(const char __far * path, long destination, long * start) {
  int i;
  char extension[MAX_EXT];
  char spath[MAX_PATH_LEN];
  short chan = -1;
  p_file_loader loader = 0;
  int found_extension = 0;
  int found_loader = 0;

  FRESULT fr;     /* Return value */
  DIR dj;         /* Directory object */
  FILINFO fno;    /* File information */

  /* Clear out the extension */
  for (i = 0; i <= MAX_EXT; i++) {
    extension[i] = 0;
  }

  found_extension = get_app_ext(path, extension);

  if (found_extension || destination != 0) {
    // extension provided, pass to loader
    fsys_load_ext(path, extension, destination, start);
  } else {
    // extension not provided, search for a matching file.
    strcpy(spath, path);
    strcat(spath, ".*");

    // TODO: Iterate through path, and replace "".
    fr = f_findfirst(&dj, &fno, "", spath);       /* Start to search for executables */
    while (fr == FR_OK && fno.fname[0]) {         /* Repeat while an item is found */
      get_app_ext(fno.fname, extension);
      if (loader_exists(extension)) {
        strcpy(spath, fno.fname);
        found_loader = 1;
        break;
      }
      fr = f_findnext(&dj, &fno);               /* Search for next item */
    }
    f_closedir(&dj);

    if (fr != FR_OK && fr != FR_NO_FILE) {
      return fresult_to_errno(fr);
    }

    if (found_loader) {
      // Found path with valid loader
      fsys_load_ext(spath, extension, destination, start);
    } else {
      return -ENOEXEC;
    }
  }
  return 0;
}

/*
 * Register a file loading routine
 *
 * A file loader, takes a channel number to load from and returns a
 * short that is the status of the load.
 *
 * Inputs:
 * extension = the file extension to map to
 * loader = pointer to the file load routine to add
 *
 * Returns:
 * 0 on success, negative number on error
 */
int fsys_register_loader(const char __far * extension, p_file_loader loader) {
  int i, j;

  for (i = 0; i < MAX_LOADERS; i++) {
    if (g_file_loader[i].status == 0) {
      g_file_loader[i].status = 1;                    /* Claim this loader record */

      for (j = 0; j <= MAX_EXT; j++) {                /* Clear out the extension */
        g_file_loader[i].extension[j] = 0;
      }

      for (j = 0; j < MAX_EXT; j++) {                 /* Copy the extension */
        char c;
        c = extension[j];
        if (c) {
          g_file_loader[i].extension[j] = toupper(c);
        } else {
          break;
        }
      }

      // NOTE: this was moved here because somehow clearing the extension in the loader record
      //       was clobbering the loader pointer. Not sure why
      g_file_loader[i].loader = loader;               /* Set the loader routine */

      return 0;
    }
  }
  return -EMFILE;
}

/**
 * Initialize the file system
 *
 * Returns:
 * 0 on success, negative number on failure.
 */
int fsys_init() {
  int i, j;

  /* Set the default working directory.
   * TODO: set this based on the boot drive.
   */
  strcpy(g_current_directory, "/sd0");

  /* Mark all directories as available */
  for (i = 0; i < MAX_DIRECTORIES; i++) {
    g_dir_state[i] = 0;
  }

  /* Mark all file descriptors as available */
  for (i = 0; i < MAX_FILES; i++) {
    g_fil_state[i] = 0;
  }

  /* Mount all logical drives that are present */

  for (i = 0; i < MAX_DRIVES; i++) {
    short res = bdev_status((short)i);
    if (res >= 0) {
      fsys_mount(i);
    }
  }

  for (i = 0; i < MAX_LOADERS; i++) {
    g_file_loader[i].status = 0;
    g_file_loader[i].loader = 0;
    for (j = 0; j <= MAX_EXT; j++) {
      g_file_loader[i].extension[j] = 0;
    }
  }

  /* Register the built-in binary file loaders */
  fsys_register_loader("PGZ", fsys_pgz_loader);
  fsys_register_loader("PGX", fsys_pgx_loader);

  /* Register the channel driver for files. */

  g_file_dev.number = CDEV_FILE;
  g_file_dev.name = "FILE";
  g_file_dev.init = fchan_init;
  g_file_dev.ioctrl = fchan_ioctrl;
  g_file_dev.read = fchan_read;
  g_file_dev.read_b = fchan_read_b;
  g_file_dev.readline = fchan_readline;
  g_file_dev.write = fchan_write;
  g_file_dev.write_b = fchan_write_b;
  g_file_dev.seek = fchan_seek;
  g_file_dev.status = fchan_status;
  g_file_dev.flush = fchan_flush;

  cdev_register(&g_file_dev);

  return 0;
}
