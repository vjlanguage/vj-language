#pragma once
/** @file sandbox_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/sandbox.hpp"
namespace vj::runtime {
VjSandboxPolicy sandbox_policy_default_impl(void);
VjSandboxPolicy sandbox_policy_permissive_impl(void);
VjSandboxPolicy sandbox_policy_minimal_impl(void);
bool sandbox_policy_add_path_impl(VjSandboxPolicy* policy, const char* path, uint32_t allowed, uint32_t denied);
bool sandbox_policy_add_net_impl(VjSandboxPolicy* policy, const char* host, uint16_t port_min, uint16_t port_max, bool allow_connect, bool allow_listen);
bool sandbox_policy_add_env_impl(VjSandboxPolicy* policy, const char* var_name);
void sandbox_policy_free_impl(VjSandboxPolicy* policy);
VjSandbox* sandbox_create_impl(const VjSandboxPolicy* policy);
void sandbox_destroy_impl(VjSandbox* sandbox);
void sandbox_set_violation_handler_impl(VjSandbox* sandbox, VjViolationHandler* handler, void* user_data);
bool sandbox_check_cap_impl(VjSandbox* sandbox, VjCapability cap);
bool sandbox_check_file_impl(VjSandbox* sandbox, const char* path, VjCapability access);
bool sandbox_check_net_impl(VjSandbox* sandbox, const char* host, uint16_t port, bool is_connect);
bool sandbox_check_spawn_impl(VjSandbox* sandbox, const char* command);
bool sandbox_check_alloc_impl(VjSandbox* sandbox, size_t size);
void sandbox_release_alloc_impl(VjSandbox* sandbox, size_t size);
bool sandbox_track_fd_open_impl(VjSandbox* sandbox);
void sandbox_track_fd_close_impl(VjSandbox* sandbox);
VjSandboxStats sandbox_get_stats_impl(VjSandbox* sandbox);
void sandbox_reset_stats_impl(VjSandbox* sandbox);
bool sandbox_enter_impl(VjSandbox* sandbox);
bool sandbox_is_active_impl(VjSandbox* sandbox);
VjSandbox* sandbox_current_impl(void);
bool sandbox_path_matches_impl(const char* pattern, const char* path);
bool sandbox_host_matches_impl(const char* pattern, const char* host);
const char* capability_name_impl(VjCapability cap);
const char* violation_type_name_impl(VjViolationType type);
}  // namespace vj::runtime
