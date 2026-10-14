#pragma once

#include <stddef.h>
#include <stdint.h>

#include "vj/platform.hpp"

struct BCModule;

// A startup image is a validated container around a linked .vjbc payload.  It
// deliberately contains no process-local VM, GC, file, socket, or credential
// state.  The first version establishes the stable boundary; later versions
// can add relocatable prepared state without changing the host contract.
#define VJ_STARTUP_IMAGE_MAGIC 0x564A494D /* "VJIM" */
#define VJ_STARTUP_IMAGE_VERSION 4
// The budget applies to the complete on-disk image, including its header.
// Readers reject the file before allocating or mapping anything larger.
#define VJ_STARTUP_IMAGE_MAX_SIZE (512ULL * 1024ULL * 1024ULL)
#define VJ_STARTUP_IMAGE_HEADER_SIZE 104
#define VJ_STARTUP_IMAGE_TARGET_SIZE 32
#define VJ_STARTUP_IMAGE_MODULE_FINGERPRINT_SIZE 16
#define VJ_STARTUP_IMAGE_ENDIAN_LITTLE 1

// Payload capabilities are explicit so a bytecode container cannot be
// mistaken for a prepared VM/heap snapshot.  Version 1 supports only the
// linked-bytecode payload; PREPARED_STATE is reserved for the v2 restore
// protocol and must be rejected by v1 readers.
enum VjStartupImageFlags : uint32_t {
    VJ_STARTUP_IMAGE_FLAG_LINKED_BYTECODE = 1u << 0,
    VJ_STARTUP_IMAGE_FLAG_PREPARED_STATE = 1u << 1,
};

enum VjStartupImageStatus : uint32_t {
    VJ_STARTUP_IMAGE_OK = 0,
    VJ_STARTUP_IMAGE_INVALID_ARGUMENT = 1,
    VJ_STARTUP_IMAGE_IO_ERROR = 2,
    VJ_STARTUP_IMAGE_BAD_MAGIC = 3,
    VJ_STARTUP_IMAGE_UNSUPPORTED_VERSION = 4,
    VJ_STARTUP_IMAGE_TRUNCATED = 5,
    VJ_STARTUP_IMAGE_SIZE_MISMATCH = 6,
    VJ_STARTUP_IMAGE_CHECKSUM_MISMATCH = 7,
    VJ_STARTUP_IMAGE_BYTECODE_INVALID = 8,
    VJ_STARTUP_IMAGE_UNSUPPORTED_PAYLOAD = 9,
    VJ_STARTUP_IMAGE_UNSUPPORTED_TARGET = 10,
    VJ_STARTUP_IMAGE_PREPARATION_REJECTED = 11,
};

// Serialized as little-endian fields, independent of host struct padding.
struct VjStartupImageHeader {
    uint32_t magic;
    uint16_t version;
    uint16_t header_size;
    uint8_t endian;
    uint8_t word_size;
    uint16_t reserved_header;
    uint32_t runtime_abi;
    uint32_t stdlib_abi;
    uint64_t capability_mask;
    uint16_t target_size;
    uint16_t module_count;
    char target[VJ_STARTUP_IMAGE_TARGET_SIZE];
    uint8_t module_fingerprint[VJ_STARTUP_IMAGE_MODULE_FINGERPRINT_SIZE];
    uint64_t payload_size;
    uint32_t payload_crc32;
    uint32_t header_crc32;
    uint32_t flags;
    uint32_t reserved;
};

// Wrap a linked bytecode artifact in a versioned startup-image container.
VJ_API VjStartupImageStatus vj_startup_image_write_file(const char* bytecode_path,
                                                        const char* image_path);

// Serialize a linked module directly, avoiding an intermediate .vjbc file.
VJ_API VjStartupImageStatus vj_startup_image_write_module(const BCModule* module,
                                                          const char* image_path);

// Write a v3 prepared image containing the canonical linked bytecode plus an
// independently encoded relocatable state blob. The v3 container authenticates
// the contiguous payload with one CRC pass at startup. The caller owns
// state_bytes; this function copies it into the image and never stores process
// pointers.
VJ_API VjStartupImageStatus vj_startup_image_write_prepared(const BCModule* module,
                                                            const uint8_t* state_bytes,
                                                            size_t state_size,
                                                            const char* image_path);

// Validate and load a startup image through the canonical bytecode verifier.
// The returned module is owned by the caller and must be released with
// bc_module_destroy().
VJ_API BCModule* vj_startup_image_read_module(const char* image_path,
                                              VjStartupImageStatus* status_out);

// Read a local linked image after the owning selector has validated its
// source graph, compiler/runtime identity, and published image stat. Structural
// validation remains mandatory; explicit image entrypoints must use the strict
// reader above.
VJ_API BCModule* vj_startup_image_read_module_trusted(
    const char* image_path, VjStartupImageStatus* status_out);

// Read a v2 or v3 prepared image. The returned module is owned by the caller
// and the returned state blob must be released with
// vj_startup_image_free_state(). The reader does not apply state; the host
// must load the module first and invoke the appropriate state restore contract.
VJ_API BCModule* vj_startup_image_read_prepared(const char* image_path,
                                                uint8_t** state_bytes_out,
                                                size_t* state_size_out,
                                                VjStartupImageStatus* status_out);

// Read a prepared image after an owning artifact selector has authenticated
// its source graph, compiler identity, target, and publication manifest. This
// local-cache path keeps header/size/structure validation and mapped lazy-body
// ownership, but does not rescan the immutable payload CRC at process start.
// Direct and explicit image entrypoints must continue to use the strict reader
// above unless they establish the same trusted publication boundary.
VJ_API BCModule* vj_startup_image_read_prepared_trusted(const char* image_path,
                                                        uint8_t** state_bytes_out,
                                                        size_t* state_size_out,
                                                        VjStartupImageStatus* status_out);

VJ_API void vj_startup_image_free_state(uint8_t* state_bytes);

// Cheap format probe used by hosts before selecting the artifact loader.
VJ_API bool vj_startup_image_has_magic(const char* image_path);
