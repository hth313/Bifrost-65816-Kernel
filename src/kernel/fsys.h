/**
 * Kernel calls for file system access
 */

#ifndef __FSYS_H
#define __FSYS_H

#include <bifrost.h>
//#include "constants.h"
//#include "sys_macros.h"
#include "sys_types.h"

#define DEFAULT_CHUNK_SIZE  256

/**
 * Initialize the file system
 *
 * Returns:
 * 0 on success, negative number on failure.
 */
extern int fsys_init();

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
extern int fsys_findfirst(const char __far * path, const char __far * pattern, t_file_info __far * file);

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
extern int fsys_findnext(int dir, t_file_info __far * file);

/**
 * Check to see if the file is present.
 * If it is not, return a file not found error.
 * If it is, populate the file info record
 *
 * Inputs:
 * path = the path to the file to check
 * file = pointer to a file info record to fill in, if the file is found.
 */
extern int fsys_stat(const char __far * path, t_file_info __far * file);

/*
 * Get the label for the drive holding the path
 *
 * Inputs:
 * path = path to the drive
 * label = buffer that will hold the label... should be at least 35 bytes
 */
extern int fsys_get_label(const char __far * path, char __far * label);

/*
 * Set the label for the drive holding the path
 *
 * Inputs:
 * drive = drive number
 * label = buffer that holds the label
 */
extern int fsys_set_label(int drive, const char __far * label);

/*
 * Format a drive
 *
 * Inputs:
 * drive = drive number
 * label = the label to apply to the drive
 */
extern int fsys_mkfs(int drive, const char __far * label);

/**
 * Create a directory
 *
 * Inputs:
 * path = the path of the directory to create.
 *
 * Returns:
 * 0 on success, negative number on failure.
 */
extern int fsys_mkdir(const char __far * path);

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
extern int fsys_rename(const char __far * old_path, const char __far * new_path);

/**
 * Change the current working directory (and drive)
 *
 * Inputs:
 * path = the path that should be the new current
 *
 * Returns:
 * 0 on success, negative number on failure.
 */
extern int fsys_set_cwd(const char __far * path);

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
extern int fsys_get_cwd(char __far * path, size_t size);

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
extern int fsys_register_loader(const char __far * extension, p_file_loader loader);

#endif
