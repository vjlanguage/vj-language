#ifndef VJ_L5_HPP
#define VJ_L5_HPP

#include "vj/platform.hpp"
#include "vj/value.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VJ_L5_ABI_VERSION 2u
#define VJ_L5_DEFAULT_MAX_SOURCE_BYTES (64u * 1024u)
#define VJ_L5_DEFAULT_MAX_INSTRUCTIONS (1000000u)
#define VJ_L5_DEFAULT_MAX_OUTPUT_BYTES (64u * 1024u)
#define VJ_L5_DEFAULT_MAX_MEMORY_BYTES (64u * 1024u * 1024u)
#define VJ_L5_DEFAULT_MAX_WALL_TIME_MS 1000u
#define VJ_L5_DEFAULT_MAX_ALLOCATIONS 100000u
#define VJ_L5_ARTIFACT_SCHEMA_VERSION 1u
#define VJ_L5_ARTIFACT_DIGEST_SIZE 32u
#define VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE 32u
#define VJ_L5_ARTIFACT_SIGNATURE_SIZE 64u

struct VjL5Capability;
struct VjL5Artifact;
struct VjL5ArtifactStore;
struct VjL5TrustStore;

struct VjL5ModuleSource {
    const char* virtual_path;
    size_t virtual_path_length;
    const char* source;
    size_t source_length;
};

enum VjL5SourceMode : int {
    VJ_L5_SOURCE_EXPRESSION = 0,
    VJ_L5_SOURCE_MODULE = 1,
};

enum VjL5EvaluationMode : int {
    VJ_L5_EVALUATION_PURE = 0,
    VJ_L5_EVALUATION_ISOLATED = 1,
};

enum VjL5ExecutionTarget : int {
    VJ_L5_TARGET_BYTECODE_VM = 0,
    VJ_L5_TARGET_NATIVE = 1,
};

struct VjL5Policy {
    uint32_t abi_version;
    VjL5EvaluationMode evaluation_mode;
    size_t max_source_bytes;
    size_t max_instructions;
    size_t max_output_bytes;
    size_t max_memory_bytes;
    uint64_t max_wall_time_ms;
    uint64_t max_allocations;
    bool allow_async;
    bool allow_io;
    bool allow_process;
    bool allow_native;
    bool require_artifact_signature;
};

enum VjL5ErrorCode : int {
    VJ_L5_ERROR_NONE = 0,
    VJ_L5_ERROR_INVALID_ARGUMENT,
    VJ_L5_ERROR_CAPABILITY_REVOKED,
    VJ_L5_ERROR_POLICY_DENIED,
    VJ_L5_ERROR_SOURCE_TOO_LARGE,
    VJ_L5_ERROR_FORBIDDEN_EFFECT,
    VJ_L5_ERROR_PARSE,
    VJ_L5_ERROR_SEMANTIC,
    VJ_L5_ERROR_LOWERING,
    VJ_L5_ERROR_INVALID_ARTIFACT,
    VJ_L5_ERROR_INSTRUCTION_LIMIT,
    VJ_L5_ERROR_OUTPUT_LIMIT,
    VJ_L5_ERROR_RUNTIME,
    VJ_L5_ERROR_OUT_OF_MEMORY,
    VJ_L5_ERROR_MEMORY_LIMIT,
    VJ_L5_ERROR_TIME_LIMIT,
    VJ_L5_ERROR_ALLOCATION_LIMIT,
    VJ_L5_ERROR_SIGNATURE_INVALID,
    VJ_L5_ERROR_TRUST_DENIED,
    VJ_L5_ERROR_TRUST_STORE,
    VJ_L5_ERROR_DEPENDENCY_DENIED,
};

struct VjL5Error {
    uint32_t abi_version;
    VjL5ErrorCode code;
    uint32_t phase;
    uint64_t instruction_count;
    char message[192];
};

struct VjL5ExecutionResult {
    uint32_t abi_version;
    VjL5ErrorCode code;
    VjValue value;
    /* VM targets report executed bytecode instructions. Native targets report
     * executed translated-IR budget ticks from the isolated worker. */
    uint64_t instructions_executed;
    uint64_t artifact_identity;
    /* Opaque execution owner for non-scalar results. Release with
     * vj_l5_execution_result_release before reusing or discarding this value. */
    void* owner;
    char message[192];
};

VJ_API VjL5Policy vj_l5_default_policy(void);
VJ_API VjL5Capability* vj_l5_capability_create(const VjL5Policy* policy,
                                                VjL5Error* error);
VJ_API void vj_l5_capability_revoke(VjL5Capability* capability);
VJ_API bool vj_l5_capability_is_revoked(const VjL5Capability* capability);
/* Bind a host-owned trust store. A capability retains the store until it is
 * destroyed; the store cannot be destroyed while bound capabilities exist. */
VJ_API bool vj_l5_capability_bind_trust_store(VjL5Capability* capability,
                                               VjL5TrustStore* trust_store,
                                               VjL5Error* error);
/* Destruction revokes the capability and waits for operations that have
 * already entered the L5 API to drain. The host must not begin a new API
 * operation with the pointer after destruction starts. */
VJ_API void vj_l5_capability_destroy(VjL5Capability* capability);

/* Host-owned publisher trust. Public keys are the trust identity; registering
 * a new key and revoking the old key provides explicit key rotation. */
VJ_API VjL5TrustStore* vj_l5_trust_store_create(VjL5Error* error);
VJ_API bool vj_l5_trust_store_register_key(
    VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE],
    VjL5Error* error);
VJ_API bool vj_l5_trust_store_revoke_key(
    VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE],
    VjL5Error* error);
VJ_API bool vj_l5_trust_store_contains_key(
    const VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE]);
VJ_API bool vj_l5_trust_store_save(const VjL5TrustStore* trust_store,
                                   const char* path,
                                   size_t path_length,
                                   VjL5Error* error);
VJ_API VjL5TrustStore* vj_l5_trust_store_load(const char* path,
                                              size_t path_length,
                                              VjL5Error* error);
VJ_API void vj_l5_trust_store_destroy(VjL5TrustStore* trust_store);

VJ_API VjL5Artifact* vj_l5_compile_source(VjL5Capability* capability,
                                           VjL5SourceMode mode,
                                           const char* source,
                                           size_t source_length,
                                           const char* entry_name,
                                           size_t entry_name_length,
                                           VjL5Error* error);
/* Compile a bounded in-memory module bundle. Every dependency must be
 * supplied by the host, and imports cannot fall through to the filesystem. */
VJ_API VjL5Artifact* vj_l5_compile_module_bundle(
    VjL5Capability* capability,
    const VjL5ModuleSource* entry,
    const VjL5ModuleSource* dependencies,
    size_t dependency_count,
    const char* entry_name,
    size_t entry_name_length,
    VjL5Error* error);
VJ_API void vj_l5_artifact_destroy(VjL5Artifact* artifact);
VJ_API uint64_t vj_l5_artifact_identity(const VjL5Artifact* artifact);
VJ_API VjL5SourceMode vj_l5_artifact_mode(const VjL5Artifact* artifact);
VJ_API const char* vj_l5_artifact_entry_name(const VjL5Artifact* artifact);
/* Return the SHA-256 digest of the versioned canonical artifact payload. */
VJ_API bool vj_l5_artifact_digest(const VjL5Artifact* artifact,
                                  uint8_t digest[VJ_L5_ARTIFACT_DIGEST_SIZE]);
/* Attach a publisher signature over the canonical artifact digest. The
 * signature is verified before it is stored and cannot be changed after
 * publication. */
VJ_API bool vj_l5_artifact_attach_signature(
    VjL5Artifact* artifact,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE],
    const uint8_t signature[VJ_L5_ARTIFACT_SIGNATURE_SIZE],
    VjL5Error* error);
VJ_API bool vj_l5_artifact_is_signed(const VjL5Artifact* artifact);
VJ_API bool vj_l5_artifact_verify_signature(const VjL5Artifact* artifact);

/* Generation store. Publishing transfers artifact ownership to the store. */
VJ_API VjL5ArtifactStore* vj_l5_artifact_store_create(VjL5Error* error);
VJ_API bool vj_l5_artifact_store_publish(VjL5ArtifactStore* store,
                                          VjL5Artifact* artifact,
                                          uint64_t* generation_out,
                                          VjL5Error* error);
VJ_API const VjL5Artifact* vj_l5_artifact_store_active(const VjL5ArtifactStore* store);
/* Acquire an active-artifact lease before using it across store operations or
 * threads. Release it before destroying the store. */
VJ_API const VjL5Artifact* vj_l5_artifact_store_acquire_active(VjL5ArtifactStore* store);
VJ_API void vj_l5_artifact_store_release_active(const VjL5Artifact* artifact);
VJ_API uint64_t vj_l5_artifact_store_active_generation(const VjL5ArtifactStore* store);
VJ_API bool vj_l5_artifact_store_rollback(VjL5ArtifactStore* store,
                                           uint64_t generation,
                                           VjL5Error* error);
VJ_API void vj_l5_artifact_store_destroy(VjL5ArtifactStore* store);

VJ_API bool vj_l5_execute(VjL5Capability* capability,
                          const VjL5Artifact* artifact,
                          VjL5ExecutionResult* result);
VJ_API bool vj_l5_execute_target(VjL5Capability* capability,
                                  const VjL5Artifact* artifact,
                                  VjL5ExecutionTarget target,
                                  VjL5ExecutionResult* result);
/* Execute an artifact entry with a bounded, host-supplied argument vector.
 * Heap-backed values are validated against the live VM object registry before
 * entering the realm boundary; native heap values cross only through the
 * length-delimited worker wire ABI. The pure native adapter accepts at most
 * eight bounded scalar/string/array arguments and bounded user-struct values;
 * dynamic object graphs use the validated `any` wire form, while maps,
 * closures, interfaces, and other unrestricted native ABI values remain
 * outside this contract. */
VJ_API bool vj_l5_execute_target_with_args(
    VjL5Capability* capability,
    const VjL5Artifact* artifact,
    VjL5ExecutionTarget target,
    VjValue* args,
    size_t arg_count,
    VjL5ExecutionResult* result);
VJ_API void vj_l5_execution_result_release(VjL5ExecutionResult* result);

#endif
