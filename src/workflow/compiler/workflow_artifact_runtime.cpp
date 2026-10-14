#include "workflow_artifact_internal.hpp" // NOLINT(misc-include-cleaner): private artifact layout

#include "vj/workflow_artifact.hpp"
#include "vj/workflow.hpp"

#include <cstddef>

const VjWorkflowArtifactIdentity* vj_workflow_artifact_identity(
    const VjWorkflowArtifact* artifact) {
    return artifact == nullptr ? nullptr : &artifact->identity;
}

const VjWorkflowIr* vj_workflow_artifact_ir(const VjWorkflowArtifact* artifact) {
    return artifact == nullptr ? nullptr : artifact->workflow;
}

const char* vj_workflow_artifact_source(const VjWorkflowArtifact* artifact,
                                                      size_t* out_length) {
    if (out_length != nullptr) *out_length = artifact == nullptr ? 0 : artifact->source_length;
    return artifact == nullptr ? nullptr : artifact->source;
}

const char* vj_workflow_artifact_entry_name(const VjWorkflowArtifact* artifact,
                                                          size_t* out_length) {
    if (out_length != nullptr) *out_length = artifact == nullptr ? 0 : artifact->entry_name_length;
    return artifact == nullptr ? nullptr : artifact->entry_name;
}
