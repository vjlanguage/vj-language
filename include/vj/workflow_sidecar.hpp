#ifndef VJ_WORKFLOW_SIDECAR_HPP
#define VJ_WORKFLOW_SIDECAR_HPP

#include "vj/platform.hpp"
#include "vj/workflow_artifact.hpp"

#include <stddef.h>
#include <stdint.h>

#define VJ_WORKFLOW_SIDECAR_SCHEMA_VERSION 2u

struct VjWorkflowSidecar;

enum VjWorkflowSidecarResult : int {
    VJ_WORKFLOW_SIDECAR_OK = 0,
    VJ_WORKFLOW_SIDECAR_INVALID_ARGUMENT,
    VJ_WORKFLOW_SIDECAR_ALLOCATION_ERROR,
    VJ_WORKFLOW_SIDECAR_INVALID_JSON,
    VJ_WORKFLOW_SIDECAR_UNSUPPORTED_SCHEMA,
    VJ_WORKFLOW_SIDECAR_UNKNOWN_FIELD,
    VJ_WORKFLOW_SIDECAR_INVALID_MAPPING,
    VJ_WORKFLOW_SIDECAR_STALE_ARTIFACT,
};

// Every presentation payload must be a JSON object. A null pointer means an
// empty object. `extensions_json` is the only forward-compatible extension
// container; unknown top-level fields are rejected so sidecars cannot acquire
// executable workflow meaning by accident.
struct VjWorkflowSidecarInput {
    const VjWorkflowArtifact* artifact;
    const char* layout_json;
    const char* viewport_json;
    const char* comments_json;
    const char* groups_json;
    const char* collapsed_json;
    const char* provenance_json;
    const char* extensions_json;
};

// Creates a presentation-only sidecar from an existing source-backed artifact.
// Operation mappings are derived from the artifact IR and cannot be supplied by
// a caller. This API never validates, compiles, or executes a workflow.
VJ_API VjWorkflowSidecar* vj_workflow_sidecar_create(
    const VjWorkflowSidecarInput* input, VjWorkflowSidecarResult* out_result);
VJ_API void vj_workflow_sidecar_destroy(VjWorkflowSidecar* sidecar);
VJ_API const VjWorkflowArtifactIdentity* vj_workflow_sidecar_artifact_identity(
    const VjWorkflowSidecar* sidecar);

// Returns a newly allocated canonical `.vjflow` JSON document. Free the result
// with `free()`. The returned document has no executable workflow definition.
VJ_API char* vj_workflow_sidecar_serialize(const VjWorkflowSidecar* sidecar);
VJ_API VjWorkflowSidecar* vj_workflow_sidecar_deserialize(
    const char* json, size_t json_length, VjWorkflowSidecarResult* out_result);

// Explicitly rebinds presentation-only sidecar data to a newly compiled
// source artifact. The new identity and operation/source mappings always come
// from `artifact`; layout and other presentation payloads are copied exactly.
// This API cannot preserve or create executable workflow meaning.
VJ_API VjWorkflowSidecar* vj_workflow_sidecar_rebase(
    const VjWorkflowSidecar* sidecar, const VjWorkflowArtifact* artifact,
    VjWorkflowSidecarResult* out_result);

// Verifies both the complete artifact identity and the operation/source mapping.
// A stale or incompatible sidecar must not be applied to a different source
// artifact.
VJ_API VjWorkflowSidecarResult vj_workflow_sidecar_matches_artifact(
    const VjWorkflowSidecar* sidecar, const VjWorkflowArtifact* artifact);

#endif
