/**
 * VJ Sandbox Tests
 */

#include <cstdio>
#include "doctest/doctest.h"
#include "vj/sandbox.hpp"
#include "vj/sandbox_view.hpp"

#include <cstring>


// ============================================================================
// Policy Tests
// ============================================================================

TEST_CASE("test_sandbox_policy_default") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    
    REQUIRE(policy.capabilities == VJ_CAP_NONE);
    REQUIRE(policy.log_violations == true);
    REQUIRE(policy.limits.max_memory > 0);
    REQUIRE(policy.limits.max_cpu_time_ms > 0);
    
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_policy_permissive") {
    VjSandboxPolicy policy = vj_sandbox_policy_permissive();
    
    REQUIRE(policy.capabilities == VJ_CAP_ALL);
    REQUIRE(policy.limits.max_memory == 0);
    
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_policy_minimal") {
    VjSandboxPolicy policy = vj_sandbox_policy_minimal();
    
    REQUIRE((policy.capabilities & VJ_CAP_FS_READ) != 0);
    REQUIRE((policy.capabilities & VJ_CAP_FS_WRITE) == 0);
    REQUIRE((policy.capabilities & VJ_CAP_NET_CONNECT) == 0);
    REQUIRE(policy.strict_mode == true);
    
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_policy_add_path") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    
    bool ok = vj_sandbox_policy_add_path(&policy, "/tmp/*", VJ_CAP_FS_READ | VJ_CAP_FS_WRITE, 0);
    REQUIRE(ok);
    REQUIRE(policy.path_perm_count == 1);
    REQUIRE(strcmp(policy.path_perms[0].path, "/tmp/*") == 0);
    
    ok = vj_sandbox_policy_add_path(&policy, "/var/log/*", VJ_CAP_FS_READ, VJ_CAP_FS_WRITE);
    REQUIRE(ok);
    REQUIRE(policy.path_perm_count == 2);
    
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_policy_add_net") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();

    bool const ok = vj_sandbox_policy_add_net(&policy, "*.example.com", 80, 443, true, false);
    REQUIRE(ok);
    REQUIRE(policy.net_perm_count == 1);
    REQUIRE(policy.net_perms[0].port_min == 80);
    REQUIRE(policy.net_perms[0].port_max == 443);
    REQUIRE(policy.net_perms[0].allow_connect == true);
    REQUIRE(policy.net_perms[0].allow_listen == false);
    
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_policy_add_env") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    
    bool ok = vj_sandbox_policy_add_env(&policy, "PATH");
    REQUIRE(ok);
    REQUIRE(policy.allowed_env_count == 1);
    REQUIRE(strcmp(policy.allowed_env_vars[0], "PATH") == 0);
    
    ok = vj_sandbox_policy_add_env(&policy, "HOME");
    REQUIRE(ok);
    REQUIRE(policy.allowed_env_count == 2);
    
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
// Sandbox Creation Tests
// ============================================================================

TEST_CASE("test_sandbox_create_destroy") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    REQUIRE(sandbox != nullptr);
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_cpp20_ownership") {
    vj::SandboxPolicyGuard policy(vj_sandbox_policy_default());
    vj::SandboxGuard sandbox(vj_sandbox_create(policy.raw()));
    size_t violations = 0;
    vj::SandboxViolationCallback handler(
        [&violations](VjSandbox*, VjViolationType, std::string_view) { ++violations; });
    vj_sandbox_set_violation_handler(sandbox.raw(), handler.c_function(), handler.user_data());

    REQUIRE(sandbox.raw() != nullptr);
    REQUIRE(!vj_sandbox_check_cap(sandbox.raw(), VJ_CAP_FS_READ));
    REQUIRE(violations == 1);
}

TEST_CASE("test_sandbox_check_cap") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_FS_READ | VJ_CAP_SYS_TIME;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    REQUIRE(vj_sandbox_check_cap(sandbox, VJ_CAP_FS_READ) == true);
    REQUIRE(vj_sandbox_check_cap(sandbox, VJ_CAP_SYS_TIME) == true);
    REQUIRE(vj_sandbox_check_cap(sandbox, VJ_CAP_FS_WRITE) == false);
    REQUIRE(vj_sandbox_check_cap(sandbox, VJ_CAP_NET_CONNECT) == false);
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_check_file") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_FS_READ;
    policy.log_violations = false;  // Suppress output
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    REQUIRE(vj_sandbox_check_file(sandbox, "/etc/passwd", VJ_CAP_FS_READ) == true);
    REQUIRE(vj_sandbox_check_file(sandbox, "/etc/passwd", VJ_CAP_FS_WRITE) == false);
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_check_net") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_NET_CONNECT;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    REQUIRE(vj_sandbox_check_net(sandbox, "example.com", 80, true) == true);
    REQUIRE(vj_sandbox_check_net(sandbox, "example.com", 80, false) == false);
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_check_spawn") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_NONE;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    REQUIRE(vj_sandbox_check_spawn(sandbox, "/bin/sh") == false);
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
// Resource Limit Tests
// ============================================================================

TEST_CASE("test_sandbox_memory_limit") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.limits.max_memory = 1024;  // 1KB limit
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    REQUIRE(vj_sandbox_check_alloc(sandbox, 512) == true);
    REQUIRE(vj_sandbox_check_alloc(sandbox, 256) == true);
    REQUIRE(vj_sandbox_check_alloc(sandbox, 512) == false);
    
    vj_sandbox_release_alloc(sandbox, 256);
    REQUIRE(vj_sandbox_check_alloc(sandbox, 256) == true);
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST_CASE("test_sandbox_file_limit") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.limits.max_open_files = 3;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    REQUIRE(vj_sandbox_track_fd_open(sandbox) == true);
    REQUIRE(vj_sandbox_track_fd_open(sandbox) == true);
    REQUIRE(vj_sandbox_track_fd_open(sandbox) == true);
    REQUIRE(vj_sandbox_track_fd_open(sandbox) == false);
    
    vj_sandbox_track_fd_close(sandbox);
    REQUIRE(vj_sandbox_track_fd_open(sandbox) == true);
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("test_sandbox_stats") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.limits.max_memory = static_cast<size_t>(1024) * 1024;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    vj_sandbox_check_alloc(sandbox, 100);
    vj_sandbox_check_alloc(sandbox, 200);
    
    VjSandboxStats stats = vj_sandbox_get_stats(sandbox);
    REQUIRE(stats.current_memory == 300);
    REQUIRE(stats.peak_memory == 300);
    
    vj_sandbox_release_alloc(sandbox, 100);
    stats = vj_sandbox_get_stats(sandbox);
    REQUIRE(stats.current_memory == 200);
    REQUIRE(stats.peak_memory == 300);
    
    vj_sandbox_reset_stats(sandbox);
    stats = vj_sandbox_get_stats(sandbox);
    REQUIRE(stats.current_memory == 0);
    REQUIRE(stats.peak_memory == 0);
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

static int violation_count = 0;
static void test_violation_handler(
    VjSandbox* sandbox,
    VjViolationType type,
    const char* details,
    void* user_data
) {
    (void)sandbox;
    (void)type;
    (void)details;
    (void)user_data;
    violation_count++;
}

TEST_CASE("test_sandbox_violation_handler") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_NONE;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    vj_sandbox_set_violation_handler(sandbox, test_violation_handler, nullptr);
    
    violation_count = 0;
    vj_sandbox_check_file(sandbox, "/etc/passwd", VJ_CAP_FS_READ);
    REQUIRE(violation_count == 1);
    
    vj_sandbox_check_spawn(sandbox, "/bin/sh");
    REQUIRE(violation_count == 2);
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
// Path Matching Tests
// ============================================================================

TEST_CASE("test_sandbox_path_matches") {
    REQUIRE(vj_sandbox_path_matches("/tmp/*", "/tmp/file.txt") == true);
    REQUIRE(vj_sandbox_path_matches("/tmp/*", "/tmp/subdir/file.txt") == false);
    REQUIRE(vj_sandbox_path_matches("/tmp/**", "/tmp/subdir/file.txt") == true);
    REQUIRE(vj_sandbox_path_matches("/tmp/**/file[0-9].txt", "/tmp/subdir/file7.txt") == true);
    REQUIRE(vj_sandbox_path_matches("/var/log/*.log", "/var/log/app.log") == true);
    REQUIRE(vj_sandbox_path_matches("/var/log/*.log", "/var/log/app.txt") == false);
}

TEST_CASE("test_sandbox_host_matches") {
    REQUIRE(vj_sandbox_host_matches("example.com", "example.com") == true);
    REQUIRE(vj_sandbox_host_matches("example.com", "sub.example.com") == false);
    REQUIRE(vj_sandbox_host_matches("*.example.com", "sub.example.com") == true);
    REQUIRE(vj_sandbox_host_matches("*.example.com", "deep.sub.example.com") == true);
    REQUIRE(vj_sandbox_host_matches("*.example.com", "notexample.com") == false);
}

// ============================================================================
// Name Functions Tests
// ============================================================================

TEST_CASE("test_capability_name") {
    REQUIRE(strcmp(vj_capability_name(VJ_CAP_FS_READ), "fs:read") == 0);
    REQUIRE(strcmp(vj_capability_name(VJ_CAP_NET_CONNECT), "net:connect") == 0);
    REQUIRE(strcmp(vj_capability_name(VJ_CAP_FFI), "ffi") == 0);
}

TEST_CASE("test_violation_type_name") {
    REQUIRE(strcmp(vj_violation_type_name(VJ_VIOLATION_FS_READ), "file read denied") == 0);
    REQUIRE(strcmp(vj_violation_type_name(VJ_VIOLATION_MEMORY_LIMIT), "memory limit exceeded") == 0);
}

// ============================================================================
// Enter/Active Tests
// ============================================================================

TEST_CASE("test_sandbox_enter_active") {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    REQUIRE(vj_sandbox_is_active(sandbox) == false);
    REQUIRE(vj_sandbox_current() == nullptr);

    bool const entered = vj_sandbox_enter(sandbox);
    REQUIRE(entered == true);
    REQUIRE(vj_sandbox_is_active(sandbox) == true);
    REQUIRE(vj_sandbox_current() == sandbox);
    
    vj_sandbox_destroy(sandbox);
    REQUIRE(vj_sandbox_current() == nullptr);
    
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
