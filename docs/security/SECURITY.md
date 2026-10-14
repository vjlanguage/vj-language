# VJ Language Security Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the security features, best practices, and guidelines for developing secure applications with VJ.

## Table of Contents

1. [Security Overview](#security-overview)
2. [Sandboxing](#sandboxing)
3. [Secure Random Generation](#secure-random-generation)
4. [Cryptographic Functions](#cryptographic-functions)
5. [Memory Safety](#memory-safety)
6. [Input Validation](#input-validation)
7. [Secure Coding Practices](#secure-coding-practices)
8. [Security Testing](#security-testing)
9. [Vulnerability Reporting](#vulnerability-reporting)

---

## Security Overview

VJ provides multiple layers of security to protect applications:

| Layer | Component | Description |
|-------|-----------|-------------|
| **Runtime** | Sandboxing | Capability-based access control |
| **Crypto** | Secure Random | Cryptographically secure random numbers |
| **Crypto** | Hashing/HMAC | SHA-256/384/512, HMAC, HKDF |
| **Memory** | Bounds Checking | Automatic array bounds validation |
| **Memory** | Secure Zeroing | Guaranteed memory clearing |
| **Memory** | Leak Detection | Runtime memory leak tracking |

---

## Sandboxing

VJ provides a capability-based sandboxing system to restrict what code can do.

### Capabilities

```c
// Available capabilities
VJ_CAP_NONE          // No capabilities
VJ_CAP_FS_READ       // Read files
VJ_CAP_FS_WRITE      // Write files
VJ_CAP_FS_EXEC       // Execute files
VJ_CAP_FS_DELETE     // Delete files
VJ_CAP_NET_CONNECT   // Make network connections
VJ_CAP_NET_LISTEN    // Listen for connections
VJ_CAP_PROC_SPAWN    // Spawn child processes
VJ_CAP_PROC_SIGNAL   // Send signals to processes
VJ_CAP_SYS_TIME      // Access system time
VJ_CAP_SYS_ENV       // Access environment variables
VJ_CAP_SYS_INFO      // Access system information
VJ_CAP_MEMORY_ALLOC  // Unlimited memory allocation
VJ_CAP_ALL           // All capabilities
```

### Creating a Sandbox

```c
#include "vj/sandbox.hpp"

// Create a minimal sandbox (no capabilities by default)
VjSandboxPolicy policy = vj_sandbox_policy_minimal();

// Add specific capabilities
policy.capabilities = VJ_CAP_FS_READ | VJ_CAP_NET_CONNECT;

// Allow reading specific paths
vj_sandbox_policy_add_path(&policy, "/app/data", VJ_CAP_FS_READ);
vj_sandbox_policy_add_path(&policy, "/tmp", VJ_CAP_FS_READ | VJ_CAP_FS_WRITE);

// Allow connecting to specific hosts
vj_sandbox_policy_add_host(&policy, "api.example.com", 443, VJ_CAP_NET_CONNECT);

// Set resource limits
policy.limits.max_memory = 256 * 1024 * 1024;  // 256 MB
policy.limits.max_file_size = 10 * 1024 * 1024; // 10 MB
policy.limits.max_open_files = 64;
policy.limits.max_cpu_time = 60;  // 60 seconds

// Create sandbox
VjSandbox* sandbox = vj_sandbox_create(&policy);
```

### Checking Permissions

```c
// Check file access
if (vj_sandbox_check_file(sandbox, "/etc/passwd", VJ_CAP_FS_READ)) {
    // Permission granted
}

// Check network access
if (vj_sandbox_check_network(sandbox, "api.example.com", 443, VJ_CAP_NET_CONNECT)) {
    // Permission granted
}

// Check memory allocation
if (vj_sandbox_check_alloc(sandbox, requested_size)) {
    // Can allocate
}
```

### Violation Handling

```c
// Set violation handler
void on_violation(VjSandbox* sb, const VjSandboxViolation* v, void* ctx) {
    fprintf(stderr, "Security violation: %s (cap=%d)\n", 
            v->resource, v->capability);
}

vj_sandbox_set_violation_handler(sandbox, on_violation, NULL);

// Get violation count
size_t count = vj_sandbox_get_violation_count(sandbox);
```

### Best Practices

1. **Principle of Least Privilege**: Only grant capabilities that are absolutely needed
2. **Explicit Path Lists**: Use allowlists for file paths rather than denylists
3. **Resource Limits**: Always set memory and CPU limits
4. **Violation Monitoring**: Log and monitor security violations
5. **Fail Securely**: Default to denying access when uncertain

---

## Secure Random Generation

VJ provides cryptographically secure random number generation using OS-provided entropy sources.

### Platform Backends

| Platform | Source |
|----------|--------|
| Windows | BCryptGenRandom (CNG) |
| macOS | SecRandomCopyBytes |
| Linux | getrandom() syscall |

### Basic Usage

```c
#include "vj/secure_random.hpp"

// Initialize (called automatically, but safe to call manually)
vj_secure_random_init();

// Generate random bytes
uint8_t buffer[32];
vj_secure_random_bytes(buffer, 32);

// Generate random integers
uint32_t value;
vj_secure_random_u32(&value);           // Full range
vj_secure_random_u32_range(100, &value); // [0, 100)
vj_secure_random_u32_between(10, 20, &value); // [10, 20]

// Generate random floats [0.0, 1.0)
double d;
vj_secure_random_double(&d);
```

### Token Generation

```c
// Generate hex token (32 bytes = 64 hex characters)
char token[65];
vj_secure_random_token(32, token, sizeof(token));

// Generate URL-safe base64 token
char urlsafe[65];
vj_secure_random_token_urlsafe(32, urlsafe, sizeof(urlsafe));

// Generate UUID v4
char uuid[37];
vj_secure_random_uuid4(uuid);
// Result: "550e8400-e29b-41d4-a716-446655440000"

// Generate alphanumeric string
char session_id[33];
vj_secure_random_alphanumeric(32, session_id);
```

### Shuffling and Selection

```c
// Shuffle array (Fisher-Yates)
int array[] = {1, 2, 3, 4, 5};
vj_secure_random_shuffle(array, 5, sizeof(int));

// Random choice from array
const char* options[] = {"a", "b", "c"};
const char* choice;
vj_secure_random_choice(options, 3, sizeof(const char*), &choice);
```

### Best Practices

1. **Never use `rand()`**: Always use `vj_secure_random_*` for security-sensitive values
2. **Check return values**: Handle errors appropriately
3. **Sufficient entropy**: Use at least 128 bits (16 bytes) for tokens
4. **No seeding required**: The CSPRNG is automatically seeded by the OS

---

## Cryptographic Functions

VJ provides standard cryptographic primitives for hashing, authentication, and key derivation.

### Hash Functions

```c
#include "vj/crypto.hpp"

// SHA-256 (recommended for most uses)
uint8_t hash[VJ_SHA256_DIGEST_SIZE];  // 32 bytes
vj_sha256(data, data_len, hash);

// SHA-384
uint8_t hash384[VJ_SHA384_DIGEST_SIZE];  // 48 bytes
vj_sha384(data, data_len, hash384);

// SHA-512
uint8_t hash512[VJ_SHA512_DIGEST_SIZE];  // 64 bytes
vj_sha512(data, data_len, hash512);

// Incremental hashing (for large data)
VjSHA256Context ctx;
vj_sha256_init(&ctx);
vj_sha256_update(&ctx, chunk1, len1);
vj_sha256_update(&ctx, chunk2, len2);
vj_sha256_final(&ctx, hash);
```

### HMAC (Message Authentication)

```c
// HMAC-SHA256
uint8_t mac[VJ_SHA256_DIGEST_SIZE];
vj_hmac(VJ_HASH_SHA256, 
        key, key_len,
        message, message_len,
        mac);

// Create signature
uint8_t signature[VJ_SHA256_DIGEST_SIZE];
vj_create_hmac_signature(VJ_HASH_SHA256,
                         key, key_len,
                         message, message_len,
                         signature, VJ_SHA256_DIGEST_SIZE);

// Verify signature (constant-time comparison)
bool valid = vj_verify_hmac_signature(VJ_HASH_SHA256,
                                      key, key_len,
                                      message, message_len,
                                      signature, VJ_SHA256_DIGEST_SIZE);
```

### HKDF (Key Derivation)

```c
// Derive encryption key from password/secret
uint8_t derived_key[32];
vj_hkdf(VJ_HASH_SHA256,
        salt, salt_len,        // Optional salt
        input_key, input_len,  // Input key material
        info, info_len,        // Context info
        derived_key, 32);      // Output length

// Extract + Expand (separate steps)
uint8_t prk[VJ_SHA256_DIGEST_SIZE];
vj_hkdf_extract(VJ_HASH_SHA256, salt, salt_len, ikm, ikm_len, prk);
vj_hkdf_expand(VJ_HASH_SHA256, prk, 32, info, info_len, derived_key, 32);
```

### PBKDF2 (Password Hashing)

```c
// Hash password for storage
uint8_t password_hash[32];
uint8_t salt[16];
vj_secure_random_bytes(salt, 16);

vj_pbkdf2(VJ_HASH_SHA256,
          password, password_len,
          salt, 16,
          100000,  // iterations (adjust for target time ~100ms)
          password_hash, 32);
```

### Constant-Time Operations

```c
// Compare secrets (prevents timing attacks)
bool equal = vj_crypto_compare(secret1, secret2, length);

// Check if memory is all zeros
bool is_zero = vj_crypto_is_zero(buffer, length);
```

### Secure Memory

```c
// Zero memory (won't be optimized away)
vj_secure_zero(sensitive_data, length);

// Allocate zeroed memory
void* ptr = vj_secure_alloc(size);

// Free and zero
vj_secure_free(ptr, size);
```

### Best Practices

1. **Use SHA-256 or SHA-512**: MD5 and SHA-1 are deprecated for security
2. **Always verify signatures**: Use `vj_verify_hmac_signature`, not manual comparison
3. **Use HKDF for key derivation**: Don't use raw hashing for key derivation
4. **High iteration counts for PBKDF2**: Target 100ms+ for password hashing
5. **Always use random salts**: Generate unique salt per password/key
6. **Clear sensitive data**: Use `vj_secure_zero` after use

---

## Memory Safety

### Bounds Checking

VJ performs automatic bounds checking on array accesses:

```vj
let arr = [1, 2, 3];
let x = arr[5];  // Runtime error: Index out of bounds
```

### Arena Allocators

Use arena allocators for batch allocations with automatic cleanup:

```c
VjArena* arena = vj_arena_create(64 * 1024);  // 64KB arena

// Allocate from arena
void* ptr = vj_arena_alloc(arena, 1024);

// No need to free individual allocations
// Reset arena when done
vj_arena_reset(arena);
vj_arena_destroy(arena);
```

### Leak Detection

Enable leak detection during development:

```c
vj_leak_detect_init();

// ... run code ...

// Check for leaks
VjLeakReport report;
if (vj_leak_detect_report(&report)) {
    printf("Memory leaks: %zu bytes in %zu allocations\n",
           report.total_bytes, report.leak_count);
}

vj_leak_detect_shutdown();
```

---

## Input Validation

### String Validation

Always validate string input:

```vj
func validateUsername(name: string): bool {
    if name.length < 3 or name.length > 32 {
        return false
    }
    
    // Allow only alphanumeric and underscore
    for c in name {
        if not (c.isAlphanumeric() or c == '_') {
            return false
        }
    }
    return true
}
```

### Numeric Validation

Check numeric ranges:

```vj
func validateAge(age: int): bool {
    return age >= 0 and age <= 150
}
```

### Path Validation

Prevent path traversal:

```c
// Use sandbox to validate paths
if (!vj_sandbox_check_file(sandbox, user_path, VJ_CAP_FS_READ)) {
    // Reject access
}

// Or validate manually
bool is_safe_path(const char* path) {
    // Reject paths with ".."
    if (strstr(path, "..") != NULL) return false;
    // Reject absolute paths
    if (path[0] == '/') return false;
    return true;
}
```

---

## Secure Coding Practices

### 1. Defense in Depth

Apply multiple layers of security:

```vj
func processRequest(req: Request): Response {
    // Layer 1: Authentication
    if not authenticate(req) {
        return Response.unauthorized()
    }
    
    // Layer 2: Authorization
    if not authorize(req.user, req.resource) {
        return Response.forbidden()
    }
    
    // Layer 3: Input validation
    if not validate(req.body) {
        return Response.badRequest()
    }
    
    // Layer 4: Sandboxed execution
    sandbox.execute(() => {
        processData(req.body)
    })
    
    return Response.ok()
}
```

### 2. Fail Securely

Default to the most secure option:

```vj
func getPermission(user: User, resource: Resource): Permission {
    let perm = lookupPermission(user, resource)
    
    // Default to DENY if lookup fails
    return perm ?? Permission.DENY
}
```

### 3. Avoid Sensitive Data in Logs

```vj
func logRequest(req: Request) {
    // DON'T log passwords or tokens
    log.info("Request from user=${req.userId} to ${req.path}")
    
    // NOT: log.info("Request: ${req}")  // May include sensitive data
}
```

### 4. Use Parameterized Queries

```vj
// GOOD: Parameterized
let users = db.query("SELECT * FROM users WHERE id = ?", [userId])

// BAD: String concatenation (SQL injection risk)
let users = db.query("SELECT * FROM users WHERE id = " + userId)
```

### 5. Secure Defaults

```vj
class SecurityConfig {
    let tlsEnabled = true          // Secure by default
    let minPasswordLength = 12
    let sessionTimeout = 3600      // 1 hour
    let maxLoginAttempts = 5
}
```

---

## Security Testing

### Running Security Tests

```bash
# Run all security tests
zig build test-security

# Run specific security test
zig build test -Dtest-filter="test_sandbox"
```

### Test Categories

| Test File | Coverage |
|-----------|----------|
| `test_sandbox.c` | Capability checking, resource limits, path matching |
| `test_secure_random.c` | CSPRNG, token generation, UUID |
| `test_crypto.c` | Hashing, HMAC, HKDF, signatures |
| `test_security.c` | Buffer overflow, integer overflow, injection |

### Fuzzing

```bash
# Run fuzz tests
zig build test-fuzz
```

The fuzzer tests:
- Lexer input handling
- Parser error recovery
- Memory allocation stress

### Security Checklist

Before release, verify:

- [ ] All security tests pass
- [ ] No memory leaks (run leak detector)
- [ ] Bounds checking enabled
- [ ] Sensitive data cleared after use
- [ ] Cryptographic functions use constant-time comparison
- [ ] Random numbers use CSPRNG
- [ ] Input validation on all external data
- [ ] Error messages don't leak sensitive info

---

## Vulnerability Reporting

### Reporting Security Issues

If you discover a security vulnerability:

1. **Do NOT** open a public issue
2. Email security@vj-lang.org with:
   - Description of the vulnerability
   - Steps to reproduce
   - Potential impact
   - Any suggested fixes

### Response Timeline

| Stage | Timeframe |
|-------|-----------|
| Initial response | Within 48 hours |
| Severity assessment | Within 1 week |
| Fix development | 1-4 weeks (depends on severity) |
| Public disclosure | After fix is released |

### Security Updates

Subscribe to security announcements:
- Mailing list: security-announce@vj-lang.org
- GitHub Security Advisories

---

## Appendix: API Reference

### Sandbox API

| Function | Description |
|----------|-------------|
| `vj_sandbox_create()` | Create sandbox with policy |
| `vj_sandbox_destroy()` | Destroy sandbox |
| `vj_sandbox_check_file()` | Check file access permission |
| `vj_sandbox_check_network()` | Check network permission |
| `vj_sandbox_check_spawn()` | Check process spawn permission |
| `vj_sandbox_check_alloc()` | Check memory allocation |

### Secure Random API

| Function | Description |
|----------|-------------|
| `vj_secure_random_bytes()` | Generate random bytes |
| `vj_secure_random_u32()` | Generate random uint32 |
| `vj_secure_random_u64()` | Generate random uint64 |
| `vj_secure_random_uuid4()` | Generate UUID v4 |
| `vj_secure_random_token()` | Generate hex token |

### Crypto API

| Function | Description |
|----------|-------------|
| `vj_sha256()` | Compute SHA-256 hash |
| `vj_hmac()` | Compute HMAC |
| `vj_hkdf()` | HMAC-based key derivation |
| `vj_pbkdf2()` | Password-based key derivation |
| `vj_crypto_compare()` | Constant-time comparison |
| `vj_secure_zero()` | Secure memory clearing |

---

*Last updated: January 2026*
