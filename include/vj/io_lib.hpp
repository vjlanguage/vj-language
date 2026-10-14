/**
 * @file io_lib.h
 * @brief I/O functions for VJ standard library
 */

#ifndef VJ_IO_LIB_HPP
#define VJ_IO_LIB_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/value.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;

// ============================================================================
// Console I/O Functions
// ============================================================================

/**
 * io.print(value...) - Print to stdout
 */
VjValue vj_io_print(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.println(value...) - Print with newline
 */
VjValue vj_io_println(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.input(prompt?) - Read line from stdin
 */
VjValue vj_io_input(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.eprint(value...) - Print to stderr
 */
VjValue vj_io_eprint(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.eprintln(value...) - Print to stderr with newline
 */
VjValue vj_io_eprintln(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// File I/O Functions
// ============================================================================

/**
 * io.open(path, mode?) - Open file
 */
VjValue vj_io_open(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.close(file) - Close file
 */
VjValue vj_io_close(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.read(file, size?) - Read from file
 */
VjValue vj_io_read(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.readLine(file) - Read line from file
 */
VjValue vj_io_readLine(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.readAll(file_or_path) - Read entire file
 */
VjValue vj_io_readAll(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.write(file, data) - Write to file
 */
VjValue vj_io_write(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.writeLine(file, data) - Write line to file
 */
VjValue vj_io_writeLine(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.flush(file) - Flush file buffer
 */
VjValue vj_io_flush(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.seek(file, offset, origin?) - Seek in file
 */
VjValue vj_io_seek(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.tell(file) - Get file position
 */
VjValue vj_io_tell(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.eof(file) - Check if at end of file
 */
VjValue vj_io_eof(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// File System Functions
// ============================================================================

/**
 * io.exists(path) - Check if file exists
 */
VjValue vj_io_exists(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.isDir(path) - Check if path is directory
 */
VjValue vj_io_isDir(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.mkdir(path) - Create directory
 */
VjValue vj_io_mkdir(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.remove(path) - Remove file or directory
 */
VjValue vj_io_remove(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.rename(old, new) - Rename/move file
 */
VjValue vj_io_rename(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.listDir(path) - List directory contents
 */
VjValue vj_io_listDir(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.cwd() - Get current working directory
 */
VjValue vj_io_cwd(VjVM* vm, VjValue* args, int arg_count);

/**
 * io.chdir(path) - Change current directory
 */
VjValue vj_io_chdir(VjVM* vm, VjValue* args, int arg_count);

#endif /* VJ_IO_LIB_H */
