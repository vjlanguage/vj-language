/**
 * @file platform_interop.cpp
 * @brief C ABI bridge for the C++20 platform implementation.
 */

#include "vj/utils/platform_impl.hpp"
#include "vj/platform.hpp"

VjPlatformInfo vj_platform_get_info(void) {
    return vj::utils::vj_platform_get_info_impl();
}

const char* vj_platform_get_name(void) {
    return vj::utils::vj_platform_get_name_impl();
}

int vj_platform_get_cpu_count(void) {
    return vj::utils::vj_platform_get_cpu_count_impl();
}

uint64_t vj_platform_get_memory_size(void) {
    return vj::utils::vj_platform_get_memory_size_impl();
}

uint64_t vj_platform_get_current_rss(void) {
    return vj::utils::vj_platform_get_current_rss_impl();
}

uint32_t vj_platform_get_pid(void) {
    return vj::utils::vj_platform_get_pid_impl();
}

uint64_t vj_platform_get_time_ns(void) {
    return vj::utils::vj_platform_get_time_ns_impl();
}

uint64_t vj_platform_get_time_ms(void) {
    return vj::utils::vj_platform_get_time_ms_impl();
}

void vj_platform_sleep_ms(uint32_t ms) {
    vj::utils::vj_platform_sleep_ms_impl(ms);
}

const char* vj_platform_getenv(const char* name) {
    return vj::utils::vj_platform_getenv_impl(name);
}

bool vj_platform_setenv(const char* name, const char* value) {
    return vj::utils::vj_platform_setenv_impl(name, value);
}

uint64_t vj_platform_environment_generation(void) {
    return vj::utils::vj_platform_environment_generation_impl();
}

const char* vj_platform_get_home_dir(void) {
    return vj::utils::vj_platform_get_home_dir_impl();
}

const char* vj_platform_get_temp_dir(void) {
    return vj::utils::vj_platform_get_temp_dir_impl();
}

const char* vj_platform_get_exe_path(void) {
    return vj::utils::vj_platform_get_exe_path_impl();
}

bool vj_mutex_init(VjPlatformMutex* mutex) {
    return vj::utils::vj_mutex_init_impl(mutex);
}

void vj_mutex_destroy(VjPlatformMutex* mutex) {
    vj::utils::vj_mutex_destroy_impl(mutex);
}

void vj_mutex_lock(VjPlatformMutex* mutex) {
    vj::utils::vj_mutex_lock_impl(mutex);
}

bool vj_mutex_trylock(VjPlatformMutex* mutex) {
    return vj::utils::vj_mutex_trylock_impl(mutex);
}

void vj_mutex_unlock(VjPlatformMutex* mutex) {
    vj::utils::vj_mutex_unlock_impl(mutex);
}

bool vj_rwlock_init(VjRWLock* lock) {
    return vj::utils::vj_rwlock_init_impl(lock);
}

void vj_rwlock_destroy(VjRWLock* lock) {
    vj::utils::vj_rwlock_destroy_impl(lock);
}

void vj_rwlock_rdlock(VjRWLock* lock) {
    vj::utils::vj_rwlock_rdlock_impl(lock);
}

void vj_rwlock_wrlock(VjRWLock* lock) {
    vj::utils::vj_rwlock_wrlock_impl(lock);
}

void vj_rwlock_unlock(VjRWLock* lock) {
    vj::utils::vj_rwlock_unlock_impl(lock);
}

bool vj_condvar_init(VjPlatformCondVar* cv) {
    return vj::utils::vj_condvar_init_impl(cv);
}

void vj_condvar_destroy(VjPlatformCondVar* cv) {
    vj::utils::vj_condvar_destroy_impl(cv);
}

void vj_condvar_wait(VjPlatformCondVar* cv, VjPlatformMutex* mutex) {
    vj::utils::vj_condvar_wait_impl(cv, mutex);
}

bool vj_condvar_timedwait(VjPlatformCondVar* cv, VjPlatformMutex* mutex, uint32_t timeout_ms) {
    return vj::utils::vj_condvar_timedwait_impl(cv, mutex, timeout_ms);
}

void vj_condvar_signal(VjPlatformCondVar* cv) {
    vj::utils::vj_condvar_signal_impl(cv);
}

void vj_condvar_broadcast(VjPlatformCondVar* cv) {
    vj::utils::vj_condvar_broadcast_impl(cv);
}

VjDylib vj_dylib_open(const char* path) {
    return vj::utils::vj_dylib_open_impl(path);
}

void vj_dylib_close(VjDylib lib) {
    vj::utils::vj_dylib_close_impl(lib);
}

void* vj_dylib_sym(VjDylib lib, const char* name) {
    return vj::utils::vj_dylib_sym_impl(lib, name);
}

const char* vj_dylib_error(void) {
    return vj::utils::vj_dylib_error_impl();
}

bool vj_socket_init(void) {
    return vj::utils::vj_socket_init_impl();
}

void vj_socket_cleanup(void) {
    vj::utils::vj_socket_cleanup_impl();
}

VjSocket vj_socket_create(int domain, int type, int protocol) {
    return vj::utils::vj_socket_create_impl(domain, type, protocol);
}

void vj_socket_close(VjSocket sock) {
    vj::utils::vj_socket_close_impl(sock);
}

bool vj_socket_set_nonblocking(VjSocket sock, bool nonblocking) {
    return vj::utils::vj_socket_set_nonblocking_impl(sock, nonblocking);
}

bool vj_socket_set_reuseaddr(VjSocket sock, bool reuse) {
    return vj::utils::vj_socket_set_reuseaddr_impl(sock, reuse);
}

int vj_socket_error(void) {
    return vj::utils::vj_socket_error_impl();
}

#ifndef VJ_PLATFORM_EXCLUDE_FILESYSTEM
bool vj_path_exists(const char* path) {
    return vj::utils::vj_path_exists_impl(path);
}

bool vj_path_is_file(const char* path) {
    return vj::utils::vj_path_is_file_impl(path);
}

bool vj_path_is_dir(const char* path) {
    return vj::utils::vj_path_is_dir_impl(path);
}
#endif

#ifndef VJ_PLATFORM_EXCLUDE_FILESYSTEM
bool vj_path_mkdir(const char* path) {
    return vj::utils::vj_path_mkdir_impl(path);
}

bool vj_path_mkdir_recursive(const char* path) {
    return vj::utils::vj_path_mkdir_recursive_impl(path);
}

bool vj_path_remove(const char* path) {
    return vj::utils::vj_path_remove_impl(path);
}

char* vj_platform_path_normalize(const char* path) {
    return vj::utils::vj_platform_path_normalize_impl(path);
}

char* vj_platform_path_join(const char* base, const char* name) {
    return vj::utils::vj_platform_path_join_impl(base, name);
}

char* vj_platform_path_dirname(const char* path) {
    return vj::utils::vj_platform_path_dirname_impl(path);
}

const char* vj_platform_path_basename(const char* path) {
    return vj::utils::vj_platform_path_basename_impl(path);
}

const char* vj_platform_path_extension(const char* path) {
    return vj::utils::vj_platform_path_extension_impl(path);
}
#endif

bool vj_term_is_tty(int fd) {
    return vj::utils::vj_term_is_tty_impl(fd);
}

bool vj_term_supports_color(void) {
    return vj::utils::vj_term_supports_color_impl();
}

int vj_term_get_width(void) {
    return vj::utils::vj_term_get_width_impl();
}

int vj_term_get_height(void) {
    return vj::utils::vj_term_get_height_impl();
}
