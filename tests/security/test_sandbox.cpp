/**
 * VJ Sandbox Tests
 */

#include <cstdio>
#include "../test.h"
#include "vj/sandbox.hpp"
#include "vj/sandbox_view.hpp"

#include <cstring>


// ============================================================================
// Policy Tests
// ============================================================================

TEST(test_sandbox_policy_default) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    
    ASSERT(policy.capabilities == VJ_CAP_NONE, "Default policy should have no capabilities");
    ASSERT(policy.log_violations == true, "Should log violations by default");
    ASSERT(policy.limits.max_memory > 0, "Should have memory limit");
    ASSERT(policy.limits.max_cpu_time_ms > 0, "Should have CPU time limit");
    
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_policy_permissive) {
    VjSandboxPolicy policy = vj_sandbox_policy_permissive();
    
    ASSERT(policy.capabilities == VJ_CAP_ALL, "Permissive policy should have all capabilities");
    ASSERT(policy.limits.max_memory == 0, "Should have no memory limit");
    
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_policy_minimal) {
    VjSandboxPolicy policy = vj_sandbox_policy_minimal();
    
    ASSERT((policy.capabilities & VJ_CAP_FS_READ) != 0, "Minimal should allow read");
    ASSERT((policy.capabilities & VJ_CAP_FS_WRITE) == 0, "Minimal should deny write");
    ASSERT((policy.capabilities & VJ_CAP_NET_CONNECT) == 0, "Minimal should deny network");
    ASSERT(policy.strict_mode == true, "Minimal should be strict");
    
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_policy_add_path) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    
    bool ok = vj_sandbox_policy_add_path(&policy, "/tmp/*", VJ_CAP_FS_READ | VJ_CAP_FS_WRITE, 0);
    ASSERT(ok, "Should add path permission");
    ASSERT(policy.path_perm_count == 1, "Should have one path permission");
    ASSERT(strcmp(policy.path_perms[0].path, "/tmp/*") == 0, "Path should match");
    
    ok = vj_sandbox_policy_add_path(&policy, "/var/log/*", VJ_CAP_FS_READ, VJ_CAP_FS_WRITE);
    ASSERT(ok, "Should add second path permission");
    ASSERT(policy.path_perm_count == 2, "Should have two path permissions");
    
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_policy_add_net) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();

    bool const ok = vj_sandbox_policy_add_net(&policy, "*.example.com", 80, 443, true, false);
    ASSERT(ok, "Should add net permission");
    ASSERT(policy.net_perm_count == 1, "Should have one net permission");
    ASSERT(policy.net_perms[0].port_min == 80, "Port min should be 80");
    ASSERT(policy.net_perms[0].port_max == 443, "Port max should be 443");
    ASSERT(policy.net_perms[0].allow_connect == true, "Should allow connect");
    ASSERT(policy.net_perms[0].allow_listen == false, "Should not allow listen");
    
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_policy_add_env) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    
    bool ok = vj_sandbox_policy_add_env(&policy, "PATH");
    ASSERT(ok, "Should add env var");
    ASSERT(policy.allowed_env_count == 1, "Should have one env var");
    ASSERT(strcmp(policy.allowed_env_vars[0], "PATH") == 0, "Env var should match");
    
    ok = vj_sandbox_policy_add_env(&policy, "HOME");
    ASSERT(ok, "Should add second env var");
    ASSERT(policy.allowed_env_count == 2, "Should have two env vars");
    
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
// Sandbox Creation Tests
// ============================================================================

TEST(test_sandbox_create_destroy) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    ASSERT(sandbox != nullptr, "Should create sandbox");
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_cpp20_ownership) {
    vj::SandboxPolicyGuard policy(vj_sandbox_policy_default());
    vj::SandboxGuard sandbox(vj_sandbox_create(policy.raw()));
    size_t violations = 0;
    vj::SandboxViolationCallback handler(
        [&violations](VjSandbox*, VjViolationType, std::string_view) { ++violations; });
    vj_sandbox_set_violation_handler(sandbox.raw(), handler.c_function(), handler.user_data());

    ASSERT(sandbox.raw() != nullptr, "C++20 sandbox guard should own the sandbox");
    ASSERT(!vj_sandbox_check_cap(sandbox.raw(), VJ_CAP_FS_READ),
           "Default policy should deny file reads");
    ASSERT(violations == 1, "Typed violation callback should receive the denial");
}

TEST(test_sandbox_check_cap) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_FS_READ | VJ_CAP_SYS_TIME;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    ASSERT(vj_sandbox_check_cap(sandbox, VJ_CAP_FS_READ) == true, "Should allow read");
    ASSERT(vj_sandbox_check_cap(sandbox, VJ_CAP_SYS_TIME) == true, "Should allow time");
    ASSERT(vj_sandbox_check_cap(sandbox, VJ_CAP_FS_WRITE) == false, "Should deny write");
    ASSERT(vj_sandbox_check_cap(sandbox, VJ_CAP_NET_CONNECT) == false, "Should deny network");
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_check_file) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_FS_READ;
    policy.log_violations = false;  // Suppress output
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    ASSERT(vj_sandbox_check_file(sandbox, "/etc/passwd", VJ_CAP_FS_READ) == true, 
           "Should allow read");
    ASSERT(vj_sandbox_check_file(sandbox, "/etc/passwd", VJ_CAP_FS_WRITE) == false, 
           "Should deny write");
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_check_net) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_NET_CONNECT;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    ASSERT(vj_sandbox_check_net(sandbox, "example.com", 80, true) == true, 
           "Should allow connect");
    ASSERT(vj_sandbox_check_net(sandbox, "example.com", 80, false) == false, 
           "Should deny listen");
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_check_spawn) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_NONE;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    ASSERT(vj_sandbox_check_spawn(sandbox, "/bin/sh") == false, "Should deny spawn");
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
// Resource Limit Tests
// ============================================================================

TEST(test_sandbox_memory_limit) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.limits.max_memory = 1024;  // 1KB limit
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    ASSERT(vj_sandbox_check_alloc(sandbox, 512) == true, "Should allow 512 bytes");
    ASSERT(vj_sandbox_check_alloc(sandbox, 256) == true, "Should allow another 256 bytes");
    ASSERT(vj_sandbox_check_alloc(sandbox, 512) == false, "Should deny exceeding limit");
    
    vj_sandbox_release_alloc(sandbox, 256);
    ASSERT(vj_sandbox_check_alloc(sandbox, 256) == true, "Should allow after release");
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

TEST(test_sandbox_file_limit) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.limits.max_open_files = 3;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    ASSERT(vj_sandbox_track_fd_open(sandbox) == true, "Should allow fd 1");
    ASSERT(vj_sandbox_track_fd_open(sandbox) == true, "Should allow fd 2");
    ASSERT(vj_sandbox_track_fd_open(sandbox) == true, "Should allow fd 3");
    ASSERT(vj_sandbox_track_fd_open(sandbox) == false, "Should deny fd 4");
    
    vj_sandbox_track_fd_close(sandbox);
    ASSERT(vj_sandbox_track_fd_open(sandbox) == true, "Should allow after close");
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(test_sandbox_stats) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.limits.max_memory = static_cast<size_t>(1024) * 1024;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    vj_sandbox_check_alloc(sandbox, 100);
    vj_sandbox_check_alloc(sandbox, 200);
    
    VjSandboxStats stats = vj_sandbox_get_stats(sandbox);
    ASSERT(stats.current_memory == 300, "Should track current memory");
    ASSERT(stats.peak_memory == 300, "Should track peak memory");
    
    vj_sandbox_release_alloc(sandbox, 100);
    stats = vj_sandbox_get_stats(sandbox);
    ASSERT(stats.current_memory == 200, "Should update after release");
    ASSERT(stats.peak_memory == 300, "Peak should remain");
    
    vj_sandbox_reset_stats(sandbox);
    stats = vj_sandbox_get_stats(sandbox);
    ASSERT(stats.current_memory == 0, "Should reset stats");
    ASSERT(stats.peak_memory == 0, "Should reset peak");
    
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

TEST(test_sandbox_violation_handler) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    policy.capabilities = VJ_CAP_NONE;
    policy.log_violations = false;
    
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    vj_sandbox_set_violation_handler(sandbox, test_violation_handler, nullptr);
    
    violation_count = 0;
    vj_sandbox_check_file(sandbox, "/etc/passwd", VJ_CAP_FS_READ);
    ASSERT(violation_count == 1, "Should call violation handler");
    
    vj_sandbox_check_spawn(sandbox, "/bin/sh");
    ASSERT(violation_count == 2, "Should call handler again");
    
    vj_sandbox_destroy(sandbox);
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
// Path Matching Tests
// ============================================================================

TEST(test_sandbox_path_matches) {
    ASSERT(vj_sandbox_path_matches("/tmp/*", "/tmp/file.txt") == true, 
           "Should match single wildcard");
    ASSERT(vj_sandbox_path_matches("/tmp/*", "/tmp/subdir/file.txt") == false, 
           "Single wildcard should not cross /");
    ASSERT(vj_sandbox_path_matches("/tmp/**", "/tmp/subdir/file.txt") == true, 
           "Double wildcard should match deep paths");
    ASSERT(vj_sandbox_path_matches("/var/log/*.log", "/var/log/app.log") == true, 
           "Should match extension");
    ASSERT(vj_sandbox_path_matches("/var/log/*.log", "/var/log/app.txt") == false, 
           "Should not match wrong extension");
}

TEST(test_sandbox_host_matches) {
    ASSERT(vj_sandbox_host_matches("example.com", "example.com") == true, 
           "Should match exact");
    ASSERT(vj_sandbox_host_matches("example.com", "sub.example.com") == false, 
           "Exact should not match subdomain");
    ASSERT(vj_sandbox_host_matches("*.example.com", "sub.example.com") == true, 
           "Wildcard should match subdomain");
    ASSERT(vj_sandbox_host_matches("*.example.com", "deep.sub.example.com") == true, 
           "Wildcard should match deep subdomain");
    ASSERT(vj_sandbox_host_matches("*.example.com", "notexample.com") == false, 
           "Should not match different domain");
}

// ============================================================================
// Name Functions Tests
// ============================================================================

TEST(test_capability_name) {
    ASSERT(strcmp(vj_capability_name(VJ_CAP_FS_READ), "fs:read") == 0, 
           "Should return fs:read");
    ASSERT(strcmp(vj_capability_name(VJ_CAP_NET_CONNECT), "net:connect") == 0, 
           "Should return net:connect");
    ASSERT(strcmp(vj_capability_name(VJ_CAP_FFI), "ffi") == 0, 
           "Should return ffi");
}

TEST(test_violation_type_name) {
    ASSERT(strcmp(vj_violation_type_name(VJ_VIOLATION_FS_READ), "file read denied") == 0, 
           "Should return file read denied");
    ASSERT(strcmp(vj_violation_type_name(VJ_VIOLATION_MEMORY_LIMIT), "memory limit exceeded") == 0, 
           "Should return memory limit exceeded");
}

// ============================================================================
// Enter/Active Tests
// ============================================================================

TEST(test_sandbox_enter_active) {
    VjSandboxPolicy policy = vj_sandbox_policy_default();
    VjSandbox* sandbox = vj_sandbox_create(&policy);
    
    ASSERT(vj_sandbox_is_active(sandbox) == false, "Should not be active initially");
    ASSERT(vj_sandbox_current() == nullptr, "Should have no current sandbox");

    bool const entered = vj_sandbox_enter(sandbox);
    ASSERT(entered == true, "Should enter sandbox");
    ASSERT(vj_sandbox_is_active(sandbox) == true, "Should be active after enter");
    ASSERT(vj_sandbox_current() == sandbox, "Should be current sandbox");
    
    vj_sandbox_destroy(sandbox);
    ASSERT(vj_sandbox_current() == nullptr, "Should clear current on destroy");
    
    vj_sandbox_policy_free(&policy);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("VJ Sandbox Tests\n");
    printf("================\n\n");
    
    // Policy tests
    RUN_TEST(test_sandbox_policy_default);
    RUN_TEST(test_sandbox_policy_permissive);
    RUN_TEST(test_sandbox_policy_minimal);
    RUN_TEST(test_sandbox_policy_add_path);
    RUN_TEST(test_sandbox_policy_add_net);
    RUN_TEST(test_sandbox_policy_add_env);
    
    // Sandbox creation
    RUN_TEST(test_sandbox_create_destroy);
    RUN_TEST(test_sandbox_cpp20_ownership);
    RUN_TEST(test_sandbox_check_cap);
    RUN_TEST(test_sandbox_check_file);
    RUN_TEST(test_sandbox_check_net);
    RUN_TEST(test_sandbox_check_spawn);
    
    // Resource limits
    RUN_TEST(test_sandbox_memory_limit);
    RUN_TEST(test_sandbox_file_limit);
    
    // Statistics
    RUN_TEST(test_sandbox_stats);
    RUN_TEST(test_sandbox_violation_handler);
    
    // Path matching
    RUN_TEST(test_sandbox_path_matches);
    RUN_TEST(test_sandbox_host_matches);
    
    // Name functions
    RUN_TEST(test_capability_name);
    RUN_TEST(test_violation_type_name);
    
    // Enter/active
    RUN_TEST(test_sandbox_enter_active);
    
    TEST_SUITE_END();
}
