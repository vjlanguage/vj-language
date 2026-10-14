#pragma once
/**
 * @file platform_impl.hpp
 * @brief C++20 platform implementation hooks.
 *
 * Backing implementation in `src/platform/platform.cpp`;
 * C callers use `platform_interop.cpp`.
 *
 * @namespace vj::utils
 * @see platform_interop.cpp
 */

#include "vj/platform.hpp"

namespace vj::utils {

VjPlatformInfo vj_platform_get_info_impl(void);
const char* vj_platform_get_name_impl(void);
int vj_platform_get_cpu_count_impl(void);
uint64_t vj_platform_get_memory_size_impl(void);
uint64_t vj_platform_get_current_rss_impl(void);
uint32_t vj_platform_get_pid_impl(void);
uint64_t vj_platform_get_time_ns_impl(void);
uint64_t vj_platform_get_time_ms_impl(void);
void vj_platform_sleep_ms_impl(uint32_t ms);
const char* vj_platform_getenv_impl(const char* name);
bool vj_platform_setenv_impl(const char* name, const char* value);
uint64_t vj_platform_environment_generation_impl(void);
const char* vj_platform_get_home_dir_impl(void);
const char* vj_platform_get_temp_dir_impl(void);
const char* vj_platform_get_exe_path_impl(void);
bool vj_mutex_init_impl(VjPlatformMutex* mutex);
void vj_mutex_destroy_impl(VjPlatformMutex* mutex);
void vj_mutex_lock_impl(VjPlatformMutex* mutex);
bool vj_mutex_trylock_impl(VjPlatformMutex* mutex);
void vj_mutex_unlock_impl(VjPlatformMutex* mutex);
bool vj_rwlock_init_impl(VjRWLock* lock);
void vj_rwlock_destroy_impl(VjRWLock* lock);
void vj_rwlock_rdlock_impl(VjRWLock* lock);
void vj_rwlock_wrlock_impl(VjRWLock* lock);
void vj_rwlock_unlock_impl(VjRWLock* lock);
bool vj_condvar_init_impl(VjPlatformCondVar* cv);
void vj_condvar_destroy_impl(VjPlatformCondVar* cv);
void vj_condvar_wait_impl(VjPlatformCondVar* cv, VjPlatformMutex* mutex);
bool vj_condvar_timedwait_impl(VjPlatformCondVar* cv, VjPlatformMutex* mutex, uint32_t timeout_ms);
void vj_condvar_signal_impl(VjPlatformCondVar* cv);
void vj_condvar_broadcast_impl(VjPlatformCondVar* cv);
VjDylib vj_dylib_open_impl(const char* path);
void vj_dylib_close_impl(VjDylib lib);
void* vj_dylib_sym_impl(VjDylib lib, const char* name);
void* vj_dylib_default_sym_impl(const char* name);
bool vj_dylib_address_is_symbol_impl(const void* address);
// Returns a name only for an exact symbol entry, never a nearest-symbol PC.
const char* vj_dylib_address_symbol_impl(const void* address);
const char* vj_dylib_error_impl(void);
bool vj_socket_init_impl(void);
void vj_socket_cleanup_impl(void);
VjSocket vj_socket_create_impl(int domain, int type, int protocol);
void vj_socket_close_impl(VjSocket sock);
bool vj_socket_set_nonblocking_impl(VjSocket sock, bool nonblocking);
bool vj_socket_set_reuseaddr_impl(VjSocket sock, bool reuse);
int vj_socket_error_impl(void);
bool vj_path_exists_impl(const char* path);
bool vj_path_is_file_impl(const char* path);
bool vj_path_is_dir_impl(const char* path);
bool vj_path_mkdir_impl(const char* path);
bool vj_path_mkdir_recursive_impl(const char* path);
bool vj_path_remove_impl(const char* path);
char* vj_platform_path_normalize_impl(const char* path);
char* vj_platform_path_join_impl(const char* base, const char* name);
char* vj_platform_path_dirname_impl(const char* path);
const char* vj_platform_path_basename_impl(const char* path);
const char* vj_platform_path_extension_impl(const char* path);
bool vj_term_is_tty_impl(int fd);
bool vj_term_supports_color_impl(void);
int vj_term_get_width_impl(void);
int vj_term_get_height_impl(void);

}  // namespace vj::utils
