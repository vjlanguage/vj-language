#ifndef VJ_WORKFLOW_DIGEST_HPP
#define VJ_WORKFLOW_DIGEST_HPP

#include "vj/platform.hpp"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VJ_WORKFLOW_SHA256_DIGEST_SIZE 32u

#ifdef __cplusplus
extern "C" {
#endif

// Narrow, dependency-free digest contract shared by Workflow artifacts,
// durable event chains, snapshots, and replay evidence.
VJ_API bool vj_workflow_digest_sha256(
    const uint8_t* data,
    size_t data_size,
    uint8_t out_digest[VJ_WORKFLOW_SHA256_DIGEST_SIZE]);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif
