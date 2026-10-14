#pragma once

#include "vj/bytecode.hpp"
#include "vj/startup_image.hpp"

// Shared source-free run artifact boundary for the compiler and launcher.
// Changes to bytecode/image admission must bump this ABI.
#ifndef VJ_RUN_COMPILER_PROFILE
#define VJ_RUN_COMPILER_PROFILE "unconfigured"
#endif

constexpr unsigned int VJ_RUN_CACHE_ABI_VERSION = 40;
// Serialized format revisions are part of compiler compatibility. Keep them
// in the identity automatically so a schema bump cannot admit an old image.
constexpr unsigned int VJ_RUN_ARTIFACT_FORMAT_VERSIONS[] = {
    BC_VERSION_MAJOR, BC_VERSION_MINOR, BC_VERSION_PATCH,
    BC_METADATA_VERSION, VJ_STARTUP_IMAGE_VERSION,
};
constexpr char VJ_RUN_COMPILER_IDENTITY_CONTRACT[] =
    "vj-compiler-contract-v5-macho-debug-normalization-profile-" VJ_RUN_COMPILER_PROFILE;
