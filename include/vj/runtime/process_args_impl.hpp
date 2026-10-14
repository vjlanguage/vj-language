#pragma once
/**
 * @file process_args_impl.hpp
 * @brief C++20 process argv snapshot implementation hooks.
 */

#include <stddef.h>

namespace vj::runtime {

void process_args_set_impl(int argc, char* const* argv);
void process_args_clear_impl(void);
void process_args_ensure_os_impl(void);
size_t process_args_count_impl(void);
const char* process_args_at_impl(size_t index);
void process_exit_current_impl(int code);

}  // namespace vj::runtime
