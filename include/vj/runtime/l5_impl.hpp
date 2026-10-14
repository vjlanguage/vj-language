#pragma once

#include "vj/l5.hpp"

namespace vj::runtime {

VjL5Policy vj_l5_default_policy_impl(void);
VjL5Capability* vj_l5_capability_create_impl(const VjL5Policy* policy, VjL5Error* error);
void vj_l5_capability_revoke_impl(VjL5Capability* capability);
bool vj_l5_capability_is_revoked_impl(const VjL5Capability* capability);
bool vj_l5_capability_bind_trust_store_impl(VjL5Capability* capability,
                                            VjL5TrustStore* trust_store,
                                            VjL5Error* error);
void vj_l5_capability_destroy_impl(VjL5Capability* capability);

VjL5TrustStore* vj_l5_trust_store_create_impl(VjL5Error* error);
bool vj_l5_trust_store_register_key_impl(
    VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE], VjL5Error* error);
bool vj_l5_trust_store_revoke_key_impl(
    VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE], VjL5Error* error);
bool vj_l5_trust_store_contains_key_impl(
    const VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE]);
bool vj_l5_trust_store_save_impl(const VjL5TrustStore* trust_store,
                                 const char* path, size_t path_length,
                                 VjL5Error* error);
VjL5TrustStore* vj_l5_trust_store_load_impl(const char* path, size_t path_length,
                                            VjL5Error* error);
void vj_l5_trust_store_destroy_impl(VjL5TrustStore* trust_store);

VjL5Artifact* vj_l5_compile_source_impl(VjL5Capability* capability, VjL5SourceMode mode,
                                        const char* source, size_t source_length,
                                        const char* entry_name, size_t entry_name_length,
                                        VjL5Error* error);
VjL5Artifact* vj_l5_compile_module_bundle_impl(
    VjL5Capability* capability, const VjL5ModuleSource* entry,
    const VjL5ModuleSource* dependencies, size_t dependency_count,
    const char* entry_name, size_t entry_name_length, VjL5Error* error);
void vj_l5_artifact_destroy_impl(VjL5Artifact* artifact);
uint64_t vj_l5_artifact_identity_impl(const VjL5Artifact* artifact);
VjL5SourceMode vj_l5_artifact_mode_impl(const VjL5Artifact* artifact);
const char* vj_l5_artifact_entry_name_impl(const VjL5Artifact* artifact);
bool vj_l5_artifact_digest_impl(const VjL5Artifact* artifact,
                                uint8_t digest[VJ_L5_ARTIFACT_DIGEST_SIZE]);
bool vj_l5_artifact_attach_signature_impl(
    VjL5Artifact* artifact,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE],
    const uint8_t signature[VJ_L5_ARTIFACT_SIGNATURE_SIZE], VjL5Error* error);
bool vj_l5_artifact_is_signed_impl(const VjL5Artifact* artifact);
bool vj_l5_artifact_verify_signature_impl(const VjL5Artifact* artifact);

VjL5ArtifactStore* vj_l5_artifact_store_create_impl(VjL5Error* error);
bool vj_l5_artifact_store_publish_impl(VjL5ArtifactStore* store, VjL5Artifact* artifact,
                                       uint64_t* generation_out, VjL5Error* error);
const VjL5Artifact* vj_l5_artifact_store_active_impl(const VjL5ArtifactStore* store);
const VjL5Artifact* vj_l5_artifact_store_acquire_active_impl(VjL5ArtifactStore* store);
void vj_l5_artifact_store_release_active_impl(const VjL5Artifact* artifact);
uint64_t vj_l5_artifact_store_active_generation_impl(const VjL5ArtifactStore* store);
bool vj_l5_artifact_store_rollback_impl(VjL5ArtifactStore* store, uint64_t generation,
                                        VjL5Error* error);
void vj_l5_artifact_store_destroy_impl(VjL5ArtifactStore* store);

bool vj_l5_execute_target_with_args_impl(
    VjL5Capability* capability, const VjL5Artifact* artifact,
    VjL5ExecutionTarget target, VjValue* args, size_t arg_count,
    VjL5ExecutionResult* result);
bool vj_l5_execute_target_impl(VjL5Capability* capability, const VjL5Artifact* artifact,
                               VjL5ExecutionTarget target, VjL5ExecutionResult* result);
bool vj_l5_execute_impl(VjL5Capability* capability, const VjL5Artifact* artifact,
                        VjL5ExecutionResult* result);
void vj_l5_execution_result_release_impl(VjL5ExecutionResult* result);

}  // namespace vj::runtime
