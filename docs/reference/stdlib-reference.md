# VJ Standard Library Reference

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

The VJ Language Standard Library provides a comprehensive set of modules for common programming tasks.

## Table of Contents

1. [Testing Framework](#testing-framework)
2. [Logging Library](#logging-library)
3. [Cryptography Library](#cryptography-library)
4. [Path/Filesystem Library](#pathfilesystem-library)
5. [JSON Library](#json-library)
6. [Database Connectors](#database-connectors)

---

## Testing Framework

**Header:** `vj/testing.hpp`
**Source:** `src/stdlib/testing.cpp`

The VJ testing framework provides a complete solution for unit testing with assertions, mocking, fixtures, and parameterized tests.

### Quick Start

```c
#include "vj/testing.hpp"

// Create a test
VjTest* test = vj_test_create("my_test", test_function);

// Add to suite
VjTestSuite* suite = vj_test_suite_create("My Suite");
vj_test_suite_add_test(suite, test);

// Run tests
VjTestContext* ctx = vj_test_context_create();
vj_test_suite_run(suite, ctx);
vj_test_context_print_results(ctx);
```

### Core Types

#### VjTestSuite
A collection of related tests.

```c
VjTestSuite* vj_test_suite_create(const char* name);
void vj_test_suite_destroy(VjTestSuite* suite);
void vj_test_suite_add_test(VjTestSuite* suite, VjTest* test);
void vj_test_suite_add_suite(VjTestSuite* parent, VjTestSuite* child);
void vj_test_suite_run(VjTestSuite* suite, VjTestContext* ctx);
```

#### VjTest
An individual test case.

```c
VjTest* vj_test_create(const char* name, VjTestFunc func);
void vj_test_destroy(VjTest* test);
void vj_test_set_setup(VjTest* test, VjTestFunc setup);
void vj_test_set_teardown(VjTest* test, VjTestFunc teardown);
void vj_test_set_timeout(VjTest* test, unsigned int timeout_ms);
void vj_test_skip(VjTest* test, const char* reason);
```

#### VjTestContext
Execution context with results.

```c
VjTestContext* vj_test_context_create(void);
void vj_test_context_destroy(VjTestContext* ctx);
void vj_test_context_print_results(VjTestContext* ctx);
bool vj_test_context_all_passed(VjTestContext* ctx);
int vj_test_context_total(VjTestContext* ctx);
int vj_test_context_passed(VjTestContext* ctx);
int vj_test_context_failed(VjTestContext* ctx);
```

### Assertions

```c
VJ_ASSERT(ctx, condition, "message");
VJ_ASSERT_EQ(ctx, actual, expected, "message");
VJ_ASSERT_NE(ctx, actual, expected, "message");
VJ_ASSERT_LT(ctx, actual, expected, "message");
VJ_ASSERT_LE(ctx, actual, expected, "message");
VJ_ASSERT_GT(ctx, actual, expected, "message");
VJ_ASSERT_GE(ctx, actual, expected, "message");
VJ_ASSERT_NULL(ctx, ptr, "message");
VJ_ASSERT_NOT_NULL(ctx, ptr, "message");
VJ_ASSERT_STR_EQ(ctx, actual, expected, "message");
VJ_ASSERT_STR_NE(ctx, actual, expected, "message");
VJ_ASSERT_STR_CONTAINS(ctx, haystack, needle, "message");
VJ_ASSERT_MEM_EQ(ctx, actual, expected, size, "message");
VJ_ASSERT_FLOAT_EQ(ctx, actual, expected, epsilon, "message");
VJ_ASSERT_DOUBLE_EQ(ctx, actual, expected, epsilon, "message");
VJ_ASSERT_ARRAY_EQ(ctx, actual, expected, count, "message");
VJ_ASSERT_TRUE(ctx, condition, "message");
VJ_ASSERT_FALSE(ctx, condition, "message");
VJ_FAIL(ctx, "message");
```

### Mocking

```c
// Create and configure mocks
VjMock* vj_mock_create(const char* name);
void vj_mock_destroy(VjMock* mock);
void vj_mock_set_return(VjMock* mock, void* value);
void vj_mock_set_return_sequence(VjMock* mock, void** values, size_t count);
void vj_mock_set_callback(VjMock* mock, VjMockCallback callback, void* user_data);

// Track and verify calls
void vj_mock_record_call(VjMock* mock, void* arg);
size_t vj_mock_call_count(VjMock* mock);
void* vj_mock_call_arg(VjMock* mock, size_t call_index);
void vj_mock_reset(VjMock* mock);
bool vj_mock_was_called(VjMock* mock);
bool vj_mock_was_called_with(VjMock* mock, void* expected_arg);
```

### Fixtures

```c
VjTestFixture* vj_fixture_create(const char* name);
void vj_fixture_destroy(VjTestFixture* fixture);
void vj_fixture_set_setup(VjTestFixture* fixture, VjFixtureSetup setup);
void vj_fixture_set_teardown(VjTestFixture* fixture, VjFixtureTeardown teardown);
void vj_fixture_set_data_size(VjTestFixture* fixture, size_t size);
void* vj_fixture_get_data(VjTestFixture* fixture);
void vj_fixture_setup(VjTestFixture* fixture);
void vj_fixture_teardown(VjTestFixture* fixture);
```

### Parameterized Tests

```c
VjParameterizedTest* vj_parameterized_test_create(const char* name,
                                                  VjParameterizedTestFunc func);
void vj_parameterized_test_destroy(VjParameterizedTest* test);
void vj_parameterized_test_add_case(VjParameterizedTest* test,
                                    const char* name, void* param);
void vj_parameterized_test_run(VjParameterizedTest* test, VjTestContext* ctx);
```

---

## Logging Library

**Header:** `vj/logging.hpp`
**Source:** `src/stdlib/logging.cpp`

A flexible, thread-safe logging library with multiple handlers and formatters.

### Quick Start

```c
#include "vj/logging.hpp"

// Create logger
VjLogger* logger = vj_logger_create("app");
vj_logger_set_level(logger, VJ_LOG_INFO);

// Add console handler
VjLogHandler* console = vj_log_console_handler_create();
vj_logger_add_handler(logger, console);

// Log messages
vj_log_info(logger, "Application started");
vj_log_error(logger, "Error code: %d", errno);

// Cleanup
vj_logger_destroy(logger);
```

### Log Levels

```c
typedef enum {
    VJ_LOG_TRACE = 0,    // Detailed debugging
    VJ_LOG_DEBUG = 1,    // Debug information
    VJ_LOG_INFO = 2,     // Informational messages
    VJ_LOG_WARN = 3,     // Warnings
    VJ_LOG_ERROR = 4,    // Errors
    VJ_LOG_FATAL = 5     // Fatal errors
} VjLogLevel;
```

### Logger API

```c
VjLogger* vj_logger_create(const char* name);
void vj_logger_destroy(VjLogger* logger);
void vj_logger_set_level(VjLogger* logger, VjLogLevel level);
VjLogLevel vj_logger_get_level(VjLogger* logger);
void vj_logger_add_handler(VjLogger* logger, VjLogHandler* handler);
void vj_logger_add_filter(VjLogger* logger, VjLogFilter filter, void* user_data);

// Logging functions
void vj_log_trace(VjLogger* logger, const char* format, ...);
void vj_log_debug(VjLogger* logger, const char* format, ...);
void vj_log_info(VjLogger* logger, const char* format, ...);
void vj_log_warn(VjLogger* logger, const char* format, ...);
void vj_log_error(VjLogger* logger, const char* format, ...);
void vj_log_fatal(VjLogger* logger, const char* format, ...);
void vj_log(VjLogger* logger, VjLogLevel level, const char* format, ...);
```

### Handlers

#### Console Handler
```c
VjLogHandler* vj_log_console_handler_create(void);
void vj_log_console_handler_set_colored(VjLogHandler* handler, bool colored);
```

#### File Handler
```c
VjLogHandler* vj_log_file_handler_create(const char* path);
void vj_log_file_handler_set_append(VjLogHandler* handler, bool append);
```

#### Rotating File Handler
```c
VjLogHandler* vj_log_rotating_handler_create(const char* path,
                                             size_t max_size,
                                             int max_files);
```

#### Custom Callback Handler
```c
VjLogHandler* vj_log_callback_handler_create(VjLogCallback callback,
                                              void* user_data);
```

### Formatters

```c
VjLogFormatter* vj_log_simple_formatter_create(void);
VjLogFormatter* vj_log_detailed_formatter_create(void);
VjLogFormatter* vj_log_json_formatter_create(void);
VjLogFormatter* vj_log_pattern_formatter_create(const char* pattern);

void vj_log_handler_set_formatter(VjLogHandler* handler, VjLogFormatter* fmt);
```

#### Pattern Format Specifiers

| Specifier | Description |
|-----------|-------------|
| `%t` | Timestamp |
| `%l` | Log level name |
| `%n` | Logger name |
| `%m` | Message |
| `%f` | Source file |
| `%L` | Line number |
| `%F` | Function name |
| `%T` | Thread ID |
| `%%` | Literal % |

### Global Logger

```c
VjLogger* vj_get_root_logger(void);
void vj_set_root_logger(VjLogger* logger);
void vj_log_global_info(const char* format, ...);
// ... other global logging functions
```

---

## Cryptography Library

**Header:** `vj/crypto.hpp`
**Source:** `src/stdlib/crypto.cpp`

Cryptographic functions including hashing, encryption, encoding, and key derivation.

### Hash Functions

```c
// Supported algorithms
typedef enum {
    VJ_HASH_MD5,
    VJ_HASH_SHA1,
    VJ_HASH_SHA256,
    VJ_HASH_SHA384,
    VJ_HASH_SHA512
} VjHashAlgorithm;

// One-shot hashing
bool vj_hash(VjHashAlgorithm algo, const void* data, size_t len, uint8_t* digest);
char* vj_hash_hex(VjHashAlgorithm algo, const void* data, size_t len);

// Incremental MD5
void vj_md5_init(VjMD5Context* ctx);
void vj_md5_update(VjMD5Context* ctx, const void* data, size_t len);
void vj_md5_final(VjMD5Context* ctx, uint8_t digest[16]);

// Incremental SHA-1
void vj_sha1_init(VjSHA1Context* ctx);
void vj_sha1_update(VjSHA1Context* ctx, const void* data, size_t len);
void vj_sha1_final(VjSHA1Context* ctx, uint8_t digest[20]);

// Incremental SHA-256
void vj_sha256_init(VjSHA256Context* ctx);
void vj_sha256_update(VjSHA256Context* ctx, const void* data, size_t len);
void vj_sha256_final(VjSHA256Context* ctx, uint8_t digest[32]);

// Incremental SHA-384/SHA-512
void vj_sha512_init(VjSHA512Context* ctx);
void vj_sha384_init(VjSHA512Context* ctx);
void vj_sha512_update(VjSHA512Context* ctx, const void* data, size_t len);
void vj_sha512_final(VjSHA512Context* ctx, uint8_t digest[64]);
void vj_sha384_final(VjSHA512Context* ctx, uint8_t digest[48]);
```

### HMAC

```c
bool vj_hmac(VjHashAlgorithm algo, const void* key, size_t key_len,
             const void* data, size_t data_len, uint8_t* output);

VjHMACContext* vj_hmac_create(VjHashAlgorithm algo, const void* key, size_t key_len);
void vj_hmac_destroy(VjHMACContext* ctx);
void vj_hmac_update(VjHMACContext* ctx, const void* data, size_t len);
bool vj_hmac_final(VjHMACContext* ctx, uint8_t* output);
```

### AES Encryption

```c
typedef enum {
    VJ_AES_128 = 16,
    VJ_AES_192 = 24,
    VJ_AES_256 = 32
} VjAESKeySize;

typedef enum {
    VJ_AES_ECB,  // Electronic Codebook
    VJ_AES_CBC,  // Cipher Block Chaining
    VJ_AES_CTR,  // Counter Mode
    VJ_AES_GCM   // Galois/Counter Mode (placeholder)
} VjAESMode;

VjAESContext* vj_aes_create(const uint8_t* key, VjAESKeySize key_size, VjAESMode mode);
void vj_aes_destroy(VjAESContext* ctx);
void vj_aes_set_iv(VjAESContext* ctx, const uint8_t iv[16]);

bool vj_aes_encrypt(VjAESContext* ctx, const void* plaintext, size_t len,
                    void* ciphertext, size_t* out_len);
bool vj_aes_decrypt(VjAESContext* ctx, const void* ciphertext, size_t len,
                    void* plaintext, size_t* out_len);
```

### Random Number Generation

```c
bool vj_random_bytes(void* buffer, size_t len);
uint32_t vj_random_uint32(void);
uint64_t vj_random_uint64(void);
uint32_t vj_random_range(uint32_t min, uint32_t max);
bool vj_random_uuid(char* buffer, size_t buffer_size);

VjCryptoRandom* vj_crypto_random_create(void);
void vj_crypto_random_destroy(VjCryptoRandom* rng);
bool vj_crypto_random_fill(VjCryptoRandom* rng, void* buffer, size_t len);
```

### Base64 Encoding

```c
size_t vj_base64_encode_len(size_t input_len);
size_t vj_base64_decode_len(size_t input_len);
bool vj_base64_encode(const void* data, size_t data_len, char* output, size_t output_size);
bool vj_base64_decode(const char* encoded, size_t encoded_len, void* output, size_t* output_len);
char* vj_base64_encode_alloc(const void* data, size_t data_len);
void* vj_base64_decode_alloc(const char* encoded, size_t* output_len);
```

### Hex Encoding

```c
bool vj_hex_encode(const void* data, size_t data_len, char* output, size_t output_size);
bool vj_hex_decode(const char* hex, size_t hex_len, void* output, size_t* output_len);
char* vj_hex_encode_alloc(const void* data, size_t data_len);
void* vj_hex_decode_alloc(const char* hex, size_t* output_len);
```

### Key Derivation

```c
bool vj_pbkdf2(VjHashAlgorithm algo, const char* password, size_t password_len,
               const void* salt, size_t salt_len, uint32_t iterations,
               uint8_t* output, size_t output_len);
```

### Secure Memory

```c
void vj_secure_zero(void* ptr, size_t len);
void* vj_secure_alloc(size_t size);
void vj_secure_free(void* ptr, size_t size);
bool vj_constant_time_compare(const void* a, const void* b, size_t len);
```

---

## Path/Filesystem Library

**Header:** `vj/path.hpp`
**Source:** `src/stdlib/path.cpp`

Cross-platform path manipulation and filesystem operations.

### Path Manipulation

```c
// Join paths
char* vj_path_join(char* buffer, size_t buffer_size, const char* base, const char* path);
char* vj_path_join_v(char* buffer, size_t buffer_size, const char* first, ...);

// Normalize path (resolve . and ..)
char* vj_path_normalize(char* buffer, size_t buffer_size, const char* path);

// Convert to absolute path
char* vj_path_absolute(char* buffer, size_t buffer_size, const char* path);

// Get relative path between two paths
char* vj_path_relative(char* buffer, size_t buffer_size, const char* base, const char* target);
```

### Path Components

```c
// Get directory part
char* vj_path_dirname(char* buffer, size_t buffer_size, const char* path);

// Get filename part
char* vj_path_basename(char* buffer, size_t buffer_size, const char* path);

// Get file extension (without dot)
const char* vj_path_extension(const char* path);

// Get filename without extension
char* vj_path_stem(char* buffer, size_t buffer_size, const char* path);

// Change extension
char* vj_path_with_extension(char* buffer, size_t buffer_size,
                              const char* path, const char* new_ext);
```

### Path Queries

```c
bool vj_path_is_absolute(const char* path);
bool vj_path_is_relative(const char* path);
bool vj_path_has_extension(const char* path, const char* ext);
bool vj_path_equals(const char* path1, const char* path2);
bool vj_path_starts_with(const char* path, const char* prefix);
```

### File Existence and Type

```c
typedef enum {
    VJ_FILE_UNKNOWN,
    VJ_FILE_REGULAR,
    VJ_FILE_DIRECTORY,
    VJ_FILE_SYMLINK,
    VJ_FILE_BLOCK,
    VJ_FILE_CHAR,
    VJ_FILE_FIFO,
    VJ_FILE_SOCKET
} VjFileType;

bool vj_path_exists(const char* path);
bool vj_path_is_file(const char* path);
bool vj_path_is_dir(const char* path);
bool vj_path_is_symlink(const char* path);
VjFileType vj_path_type(const char* path);
```

### File Information

```c
typedef struct {
    char path[VJ_PATH_MAX];
    VjFileType type;
    int64_t size;
    time_t atime, mtime, ctime;
    uint32_t mode;
    uint32_t uid, gid;
    uint64_t inode;
    uint64_t device;
    uint64_t nlinks;
} VjFileInfo;

bool vj_file_info(const char* path, VjFileInfo* info);
ssize_t vj_file_size(const char* path);
time_t vj_file_mtime(const char* path);
```

### File Operations

```c
// Read
char* vj_file_read(const char* path, size_t* size);
char* vj_file_read_text(const char* path);

// Write
bool vj_file_write(const char* path, const void* data, size_t size);
bool vj_file_write_text(const char* path, const char* text);

// Append
bool vj_file_append(const char* path, const void* data, size_t size);
bool vj_file_append_text(const char* path, const char* text);

// Copy, move, delete
bool vj_file_copy(const char* src, const char* dst);
bool vj_file_move(const char* src, const char* dst);
bool vj_file_delete(const char* path);
bool vj_file_touch(const char* path);
```

### Directory Operations

```c
bool vj_dir_create(const char* path, bool recursive);
bool vj_mkdir_p(const char* path);  // Alias for recursive create
bool vj_dir_delete(const char* path);
bool vj_dir_delete_recursive(const char* path);

// Directory listing
VjDir* vj_dir_open(const char* path);
bool vj_dir_read(VjDir* dir, VjDirEntry* entry);
void vj_dir_close(VjDir* dir);

bool vj_dir_list(const char* path, VjDirEntry** entries, size_t* count);
void vj_dir_list_free(VjDirEntry* entries, size_t count);
```

### Directory Walking

```c
typedef struct {
    int max_depth;          // -1 for unlimited
    bool follow_symlinks;
    bool include_hidden;
    bool dirs_first;
} VjWalkOptions;

typedef bool (*VjWalkCallback)(const char* path, const VjDirEntry* entry,
                               int depth, void* user_data);

bool vj_dir_walk(const char* path, VjWalkCallback callback,
                 void* user_data, const VjWalkOptions* options);
```

### Glob Pattern Matching

```c
bool vj_glob_match(const char* pattern, const char* path);
bool vj_glob(const char* pattern, char*** matches, size_t* count);
void vj_glob_free(char** matches, size_t count);
```

### Temporary Files

```c
int vj_temp_file(char* buffer, size_t buffer_size, const char* prefix, const char* suffix);
char* vj_temp_dir(char* buffer, size_t buffer_size, const char* prefix);
const char* vj_temp_path(void);
```

### Special Directories

```c
char* vj_getcwd(char* buffer, size_t buffer_size);
bool vj_chdir(const char* path);
const char* vj_home_dir(void);
char* vj_path_expand_home(char* buffer, size_t buffer_size, const char* path);
```

### Permissions

```c
bool vj_path_readable(const char* path);
bool vj_path_writable(const char* path);
bool vj_path_executable(const char* path);
bool vj_chmod(const char* path, mode_t mode);
```

---

## JSON Library

**Header:** `vj/json.hpp`
**Source:** `src/stdlib/json.cpp`

JSON parsing, manipulation, and serialization.

See `docs/json-library.md` for detailed documentation.

---

## Database Connectors

**Header:** `vj/database.h`
**Source:** `src/stdlib/database.cpp`

Database abstraction layer supporting multiple backends.

See `docs/database-library.md` for detailed documentation.

---

## Error Handling

Most functions in the VJ standard library use one of these patterns:

1. **Boolean return**: Returns `true` on success, `false` on failure
2. **Pointer return**: Returns `NULL` on failure
3. **Integer return**: Returns `-1` on failure, or an error code

Check function documentation for specific error handling behavior.

---

## Thread Safety

| Module | Thread Safety |
|--------|---------------|
| Testing | Not thread-safe |
| Logging | Thread-safe (uses pthread mutexes) |
| Crypto | Thread-safe (stateless functions) |
| Path | Thread-safe for read operations |
| JSON | Not thread-safe |
| Database | Connection-safe |

---

## Memory Management

The standard library follows these conventions:

1. Functions returning allocated memory must be freed by the caller
2. `*_create()` functions return heap-allocated objects that need `*_destroy()`
3. Functions taking output buffers require buffer size parameters
4. `*_alloc()` variants allocate memory that must be freed with `free()`
