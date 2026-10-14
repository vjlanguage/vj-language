#pragma once

#include <stddef.h>
#include <stdint.h>

#include "vj/platform.hpp"

#define VJ_ROUTE_ARTIFACT_MAGIC 0x564A5241U /* "VJRA" */
#define VJ_ROUTE_ARTIFACT_VERSION 1U
#define VJ_ROUTE_ARTIFACT_TARGET_SIZE 32U
#define VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE 16U
#define VJ_ROUTE_ARTIFACT_MAX_PAYLOAD (512ULL * 1024ULL * 1024ULL)

enum VjRouteArtifactStatus : uint32_t {
    VJ_ROUTE_ARTIFACT_OK = 0,
    VJ_ROUTE_ARTIFACT_INVALID_ARGUMENT = 1,
    VJ_ROUTE_ARTIFACT_IO_ERROR = 2,
    VJ_ROUTE_ARTIFACT_BAD_MAGIC = 3,
    VJ_ROUTE_ARTIFACT_UNSUPPORTED_VERSION = 4,
    VJ_ROUTE_ARTIFACT_TRUNCATED = 5,
    VJ_ROUTE_ARTIFACT_SIZE_MISMATCH = 6,
    VJ_ROUTE_ARTIFACT_CHECKSUM_MISMATCH = 7,
    VJ_ROUTE_ARTIFACT_ABI_MISMATCH = 8,
    VJ_ROUTE_ARTIFACT_TARGET_MISMATCH = 9,
    VJ_ROUTE_ARTIFACT_FINGERPRINT_MISMATCH = 10,
    VJ_ROUTE_ARTIFACT_PAYLOAD_INVALID = 11,
};

// The on-disk representation is encoded explicitly as little-endian fields;
// this struct is a decoded view and is not written with sizeof(struct).
struct VjRouteArtifactHeader {
    uint32_t magic;
    uint16_t version;
    uint16_t header_size;
    uint8_t endian;
    uint8_t word_size;
    uint16_t reserved;
    uint32_t runtime_abi;
    uint32_t stdlib_abi;
    uint64_t payload_size;
    uint32_t payload_crc32;
    uint32_t header_crc32;
    uint16_t target_size;
    uint16_t reserved_target;
    char target[VJ_ROUTE_ARTIFACT_TARGET_SIZE];
    uint8_t graph_fingerprint[VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE];
};

struct VjRouteArtifactRouteRecord {
    const char* method;
    const char* path;
    const char* base_url;
    const char* handler_identity;
    uint64_t middleware_fingerprint;
    int64_t registration_index;
};

// Decoded records borrow storage from an authenticated payload returned by
// vj_route_artifact_read_file. Callers must keep that payload alive while
// using these string pointers.
struct VjRouteArtifactDecodedRoute {
    const char* method;
    uint32_t method_size;
    const char* path;
    uint32_t path_size;
    const char* base_url;
    uint32_t base_url_size;
    const char* handler_identity;
    uint32_t handler_identity_size;
    uint64_t middleware_fingerprint;
    int64_t registration_index;
};

// Encode stable route identities into the artifact payload. The payload has no
// VM values or process-local addresses and can therefore be restored in a new
// process after the header has authenticated the compiler/runtime contract.
VJ_API VjRouteArtifactStatus vj_route_artifact_write_routes_file(
    const VjRouteArtifactRouteRecord* routes,
    size_t route_count,
    const char* artifact_path,
    uint32_t runtime_abi,
    uint32_t stdlib_abi,
    const char* target,
    const uint8_t graph_fingerprint[VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE]);

VJ_API VjRouteArtifactStatus vj_route_artifact_write_file(
    const uint8_t* payload,
    size_t payload_size,
    const char* artifact_path,
    uint32_t runtime_abi,
    uint32_t stdlib_abi,
    const char* target,
    const uint8_t graph_fingerprint[VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE]);

VJ_API VjRouteArtifactStatus vj_route_artifact_read_file(
    const char* artifact_path,
    uint8_t** payload_out,
    size_t* payload_size_out,
    VjRouteArtifactHeader* header_out,
    uint32_t expected_runtime_abi,
    uint32_t expected_stdlib_abi,
    const char* expected_target,
    const uint8_t expected_graph_fingerprint[VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE]);

VJ_API VjRouteArtifactStatus vj_route_artifact_decode_routes(
    const uint8_t* payload,
    size_t payload_size,
    VjRouteArtifactDecodedRoute* routes,
    size_t route_capacity,
    size_t* route_count_out);

VJ_API void vj_route_artifact_free(uint8_t* payload);
