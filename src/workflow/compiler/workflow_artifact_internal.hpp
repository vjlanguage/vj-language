#pragma once

#include "vj/arena.hpp"
#include "vj/workflow_artifact.hpp"

#include <cstdint>

struct VjWorkflowArtifact {
    Arena* arena;
    VjWorkflowIr* workflow;
    VjWorkflowArtifactIdentity identity;
    char* source;
    size_t source_length;
    char* entry_name;
    size_t entry_name_length;
};
