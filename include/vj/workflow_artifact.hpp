#ifndef VJ_WORKFLOW_ARTIFACT_HPP
#define VJ_WORKFLOW_ARTIFACT_HPP

#include "vj/platform.hpp"
#include "vj/workflow.hpp"
#include "vj/workflow_compiler.hpp"

#include <stddef.h>
#include <stdint.h>

#define VJ_WORKFLOW_ARTIFACT_ABI_VERSION 2u
#define VJ_WORKFLOW_PROFILE_VERSION 1u
#define VJ_WORKFLOW_ARTIFACT_SOURCE_HASH_SIZE 32u
#define VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE 32u

struct VjWorkflowArtifact;

enum class VjWorkflowArtifactPhase : int {
    VJ_WORKFLOW_ARTIFACT_PHASE_OK = 0,
    VJ_WORKFLOW_ARTIFACT_PHASE_INVALID_ARGUMENT,
    VJ_WORKFLOW_ARTIFACT_PHASE_ALLOCATION,
    VJ_WORKFLOW_ARTIFACT_PHASE_PARSE,
    VJ_WORKFLOW_ARTIFACT_PHASE_SEMANTIC,
    VJ_WORKFLOW_ARTIFACT_PHASE_LOWERING,
};

struct VjWorkflowArtifactInput {
    const char* source;
    size_t source_length;
    const char* entry_name;
    size_t entry_name_length;
};

// This identity binds source bytes to the current published Workflow Profile,
// Workflow IR ABI, and VJ bytecode format. It is not a substitute for compiled
// bytecode: callers must still use the returned Workflow IR through the real
// VJ bytecode/runtime pipeline.
struct VjWorkflowArtifactIdentity {
    uint32_t artifact_abi_version;
    uint32_t workflow_profile_version;
    uint32_t workflow_ir_abi_version;
    uint32_t bytecode_version_major;
    uint32_t bytecode_version_minor;
    uint32_t bytecode_version_patch;
    uint8_t source_hash[VJ_WORKFLOW_ARTIFACT_SOURCE_HASH_SIZE];
    uint8_t ir_hash[VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE];
};

struct VjWorkflowArtifactResult {
    VjWorkflowArtifactPhase phase;
    VjWorkflowCompileResult compile_result;
    size_t semantic_error_count;
};

#ifdef __cplusplus
extern "C" {
#endif

// Compiles canonical VJ source through the real lexer, parser, semantic
// analyzer, and workflow lowerer. The returned artifact owns its source and
// compilation arena; its IR remains valid until vj_workflow_artifact_destroy.
// JSON workflow definitions are intentionally not accepted by this API.
VJ_API VjWorkflowArtifact* vj_workflow_artifact_compile_source(
    const VjWorkflowArtifactInput* input, VjWorkflowArtifactResult* out_result);
VJ_API void vj_workflow_artifact_destroy(VjWorkflowArtifact* artifact);
VJ_API const VjWorkflowArtifactIdentity* vj_workflow_artifact_identity(
    const VjWorkflowArtifact* artifact);
VJ_API const VjWorkflowIr* vj_workflow_artifact_ir(const VjWorkflowArtifact* artifact);
VJ_API const char* vj_workflow_artifact_source(const VjWorkflowArtifact* artifact,
                                                size_t* out_length);
VJ_API const char* vj_workflow_artifact_entry_name(const VjWorkflowArtifact* artifact,
                                                    size_t* out_length);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif
