/**
 * @file process_args_interop.cpp
 * @brief C ABI bridge for process argv snapshot helpers.
 */

#include "vj/process_args.hpp"
#include "vj/runtime/process_args_impl.hpp"

void vj_process_args_set(int argc, char* const* argv) {
    vj::runtime::process_args_set_impl(argc, argv);
}

void vj_process_args_clear(void) {
    vj::runtime::process_args_clear_impl();
}

void vj_process_args_ensure_os(void) {
    vj::runtime::process_args_ensure_os_impl();
}

size_t vj_process_args_count(void) {
    return vj::runtime::process_args_count_impl();
}

const char* vj_process_args_at(size_t index) {
    return vj::runtime::process_args_at_impl(index);
}

void vj_process_exit_current(int code) {
    vj::runtime::process_exit_current_impl(code);
}
