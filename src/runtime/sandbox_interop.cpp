/**
 * @file sandbox_interop.cpp
 * @brief C ABI bridge for the C++20 sandbox implementation.
 */
#include "vj/runtime/sandbox_impl.hpp"

#include "vj/sandbox.hpp"

VjSandboxPolicy vj_sandbox_policy_default(void) {
    return vj::runtime::sandbox_policy_default_impl();
}

VjSandboxPolicy vj_sandbox_policy_permissive(void) {
    return vj::runtime::sandbox_policy_permissive_impl();
}

VjSandboxPolicy vj_sandbox_policy_minimal(void) {
    return vj::runtime::sandbox_policy_minimal_impl();
}

bool vj_sandbox_policy_add_path(VjSandboxPolicy* policy, const char* path, uint32_t allowed, uint32_t denied) {
    return vj::runtime::sandbox_policy_add_path_impl(policy, path, allowed, denied);
}

bool vj_sandbox_policy_add_net(VjSandboxPolicy* policy, const char* host, uint16_t port_min, uint16_t port_max, bool allow_connect, bool allow_listen) {
    return vj::runtime::sandbox_policy_add_net_impl(policy, host, port_min, port_max, allow_connect, allow_listen);
}

bool vj_sandbox_policy_add_env(VjSandboxPolicy* policy, const char* var_name) {
    return vj::runtime::sandbox_policy_add_env_impl(policy, var_name);
}

void vj_sandbox_policy_free(VjSandboxPolicy* policy) {
    vj::runtime::sandbox_policy_free_impl(policy);
}

VjSandbox* vj_sandbox_create(const VjSandboxPolicy* policy) {
    return vj::runtime::sandbox_create_impl(policy);
}

void vj_sandbox_destroy(VjSandbox* sandbox) {
    vj::runtime::sandbox_destroy_impl(sandbox);
}

void vj_sandbox_set_violation_handler(VjSandbox* sandbox, VjViolationHandler* handler, void* user_data) {
    vj::runtime::sandbox_set_violation_handler_impl(sandbox, handler, user_data);
}

bool vj_sandbox_check_cap(VjSandbox* sandbox, VjCapability cap) {
    return vj::runtime::sandbox_check_cap_impl(sandbox, cap);
}

bool vj_sandbox_check_file(VjSandbox* sandbox, const char* path, VjCapability access) {
    return vj::runtime::sandbox_check_file_impl(sandbox, path, access);
}

bool vj_sandbox_check_net(VjSandbox* sandbox, const char* host, uint16_t port, bool is_connect) {
    return vj::runtime::sandbox_check_net_impl(sandbox, host, port, is_connect);
}

bool vj_sandbox_check_spawn(VjSandbox* sandbox, const char* command) {
    return vj::runtime::sandbox_check_spawn_impl(sandbox, command);
}

bool vj_sandbox_check_alloc(VjSandbox* sandbox, size_t size) {
    return vj::runtime::sandbox_check_alloc_impl(sandbox, size);
}

void vj_sandbox_release_alloc(VjSandbox* sandbox, size_t size) {
    vj::runtime::sandbox_release_alloc_impl(sandbox, size);
}

bool vj_sandbox_track_fd_open(VjSandbox* sandbox) {
    return vj::runtime::sandbox_track_fd_open_impl(sandbox);
}

void vj_sandbox_track_fd_close(VjSandbox* sandbox) {
    vj::runtime::sandbox_track_fd_close_impl(sandbox);
}

VjSandboxStats vj_sandbox_get_stats(VjSandbox* sandbox) {
    return vj::runtime::sandbox_get_stats_impl(sandbox);
}

void vj_sandbox_reset_stats(VjSandbox* sandbox) {
    vj::runtime::sandbox_reset_stats_impl(sandbox);
}

bool vj_sandbox_enter(VjSandbox* sandbox) {
    return vj::runtime::sandbox_enter_impl(sandbox);
}

bool vj_sandbox_is_active(VjSandbox* sandbox) {
    return vj::runtime::sandbox_is_active_impl(sandbox);
}

VjSandbox* vj_sandbox_current(void) {
    return vj::runtime::sandbox_current_impl();
}

bool vj_sandbox_path_matches(const char* pattern, const char* path) {
    return vj::runtime::sandbox_path_matches_impl(pattern, path);
}

bool vj_sandbox_host_matches(const char* pattern, const char* host) {
    return vj::runtime::sandbox_host_matches_impl(pattern, host);
}

const char* vj_capability_name(VjCapability cap) {
    return vj::runtime::capability_name_impl(cap);
}

const char* vj_violation_type_name(VjViolationType type) {
    return vj::runtime::violation_type_name_impl(type);
}
