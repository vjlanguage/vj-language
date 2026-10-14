#include "vj/runtime/l5_impl.hpp"

VjL5Policy vj_l5_default_policy(void) {
    return vj::runtime::vj_l5_default_policy_impl();
}

VjL5Capability* vj_l5_capability_create(const VjL5Policy* policy, VjL5Error* error) {
    return vj::runtime::vj_l5_capability_create_impl(policy, error);
}

void vj_l5_capability_revoke(VjL5Capability* capability) {
    vj::runtime::vj_l5_capability_revoke_impl(capability);
}

bool vj_l5_capability_is_revoked(const VjL5Capability* capability) {
    return vj::runtime::vj_l5_capability_is_revoked_impl(capability);
}

bool vj_l5_capability_bind_trust_store(VjL5Capability* capability,
                                       VjL5TrustStore* trust_store, VjL5Error* error) {
    return vj::runtime::vj_l5_capability_bind_trust_store_impl(capability, trust_store, error);
}

void vj_l5_capability_destroy(VjL5Capability* capability) {
    vj::runtime::vj_l5_capability_destroy_impl(capability);
}

VjL5TrustStore* vj_l5_trust_store_create(VjL5Error* error) {
    return vj::runtime::vj_l5_trust_store_create_impl(error);
}

bool vj_l5_trust_store_register_key(
    VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE], VjL5Error* error) {
    return vj::runtime::vj_l5_trust_store_register_key_impl(trust_store, public_key, error);
}

bool vj_l5_trust_store_revoke_key(
    VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE], VjL5Error* error) {
    return vj::runtime::vj_l5_trust_store_revoke_key_impl(trust_store, public_key, error);
}

bool vj_l5_trust_store_contains_key(
    const VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE]) {
    return vj::runtime::vj_l5_trust_store_contains_key_impl(trust_store, public_key);
}

bool vj_l5_trust_store_save(const VjL5TrustStore* trust_store, const char* path,
                            size_t path_length, VjL5Error* error) {
    return vj::runtime::vj_l5_trust_store_save_impl(trust_store, path, path_length, error);
}

VjL5TrustStore* vj_l5_trust_store_load(const char* path, size_t path_length, VjL5Error* error) {
    return vj::runtime::vj_l5_trust_store_load_impl(path, path_length, error);
}

void vj_l5_trust_store_destroy(VjL5TrustStore* trust_store) {
    vj::runtime::vj_l5_trust_store_destroy_impl(trust_store);
}

VjL5Artifact* vj_l5_compile_source(VjL5Capability* capability, VjL5SourceMode mode,
                                   const char* source, size_t source_length,
                                   const char* entry_name, size_t entry_name_length,
                                   VjL5Error* error) {
    return vj::runtime::vj_l5_compile_source_impl(capability, mode, source, source_length,
                                                  entry_name, entry_name_length, error);
}

VjL5Artifact* vj_l5_compile_module_bundle(
    VjL5Capability* capability, const VjL5ModuleSource* entry,
    const VjL5ModuleSource* dependencies, size_t dependency_count,
    const char* entry_name, size_t entry_name_length, VjL5Error* error) {
    return vj::runtime::vj_l5_compile_module_bundle_impl(
        capability, entry, dependencies, dependency_count, entry_name, entry_name_length, error);
}

void vj_l5_artifact_destroy(VjL5Artifact* artifact) {
    vj::runtime::vj_l5_artifact_destroy_impl(artifact);
}

uint64_t vj_l5_artifact_identity(const VjL5Artifact* artifact) {
    return vj::runtime::vj_l5_artifact_identity_impl(artifact);
}

VjL5SourceMode vj_l5_artifact_mode(const VjL5Artifact* artifact) {
    return vj::runtime::vj_l5_artifact_mode_impl(artifact);
}

const char* vj_l5_artifact_entry_name(const VjL5Artifact* artifact) {
    return vj::runtime::vj_l5_artifact_entry_name_impl(artifact);
}

bool vj_l5_artifact_digest(const VjL5Artifact* artifact,
                           uint8_t digest[VJ_L5_ARTIFACT_DIGEST_SIZE]) {
    return vj::runtime::vj_l5_artifact_digest_impl(artifact, digest);
}

bool vj_l5_artifact_attach_signature(
    VjL5Artifact* artifact,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE],
    const uint8_t signature[VJ_L5_ARTIFACT_SIGNATURE_SIZE], VjL5Error* error) {
    return vj::runtime::vj_l5_artifact_attach_signature_impl(artifact, public_key, signature, error);
}

bool vj_l5_artifact_is_signed(const VjL5Artifact* artifact) {
    return vj::runtime::vj_l5_artifact_is_signed_impl(artifact);
}

bool vj_l5_artifact_verify_signature(const VjL5Artifact* artifact) {
    return vj::runtime::vj_l5_artifact_verify_signature_impl(artifact);
}

VjL5ArtifactStore* vj_l5_artifact_store_create(VjL5Error* error) {
    return vj::runtime::vj_l5_artifact_store_create_impl(error);
}

bool vj_l5_artifact_store_publish(VjL5ArtifactStore* store, VjL5Artifact* artifact,
                                  uint64_t* generation_out, VjL5Error* error) {
    return vj::runtime::vj_l5_artifact_store_publish_impl(store, artifact, generation_out, error);
}

const VjL5Artifact* vj_l5_artifact_store_active(const VjL5ArtifactStore* store) {
    return vj::runtime::vj_l5_artifact_store_active_impl(store);
}

const VjL5Artifact* vj_l5_artifact_store_acquire_active(VjL5ArtifactStore* store) {
    return vj::runtime::vj_l5_artifact_store_acquire_active_impl(store);
}

void vj_l5_artifact_store_release_active(const VjL5Artifact* artifact) {
    vj::runtime::vj_l5_artifact_store_release_active_impl(artifact);
}

uint64_t vj_l5_artifact_store_active_generation(const VjL5ArtifactStore* store) {
    return vj::runtime::vj_l5_artifact_store_active_generation_impl(store);
}

bool vj_l5_artifact_store_rollback(VjL5ArtifactStore* store, uint64_t generation,
                                   VjL5Error* error) {
    return vj::runtime::vj_l5_artifact_store_rollback_impl(store, generation, error);
}

void vj_l5_artifact_store_destroy(VjL5ArtifactStore* store) {
    vj::runtime::vj_l5_artifact_store_destroy_impl(store);
}

bool vj_l5_execute_target_with_args(
    VjL5Capability* capability, const VjL5Artifact* artifact,
    VjL5ExecutionTarget target, VjValue* args, size_t arg_count,
    VjL5ExecutionResult* result) {
    return vj::runtime::vj_l5_execute_target_with_args_impl(
        capability, artifact, target, args, arg_count, result);
}

bool vj_l5_execute_target(VjL5Capability* capability, const VjL5Artifact* artifact,
                          VjL5ExecutionTarget target, VjL5ExecutionResult* result) {
    return vj::runtime::vj_l5_execute_target_impl(capability, artifact, target, result);
}

bool vj_l5_execute(VjL5Capability* capability, const VjL5Artifact* artifact,
                   VjL5ExecutionResult* result) {
    return vj::runtime::vj_l5_execute_impl(capability, artifact, result);
}

void vj_l5_execution_result_release(VjL5ExecutionResult* result) {
    vj::runtime::vj_l5_execution_result_release_impl(result);
}
