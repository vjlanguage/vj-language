/**
 * @file process_args.h
 * @brief Process-wide argv snapshot for std.args (VM + native).
 */
#ifndef VJ_PROCESS_ARGS_HPP
#define VJ_PROCESS_ARGS_HPP

#include <stddef.h>

/** Replace the process argv snapshot with a deep copy of argc/argv. */
void vj_process_args_set(int argc, char* const* argv);

/** Clear the snapshot (empty args()). */
void vj_process_args_clear(void);

/** Ensure a snapshot exists, capturing OS argv when possible. */
void vj_process_args_ensure_os(void);

size_t vj_process_args_count(void);
const char* vj_process_args_at(size_t index);

/** Terminate the current process; code is reduced modulo 256. Does not return. */
void vj_process_exit_current(int code);

#endif /* VJ_PROCESS_ARGS_H */
