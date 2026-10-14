#pragma once
/**
 * @file metadata_registry_impl.hpp
 * @brief C++20 metadata-registry implementation hooks.
 *
 * Backing implementation in `src/runtime/metadata_registry.cpp`; C callers use
 * `metadata_registry_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

namespace vj::runtime {

bool metadata_register_artifact_impl(const uint8_t* data, size_t size);
bool metadata_register_artifact_known_identity_impl(const uint8_t* data, size_t size,
                                                    uint64_t identity);
void metadata_clear_registered_artifacts_impl();
void metadata_defer_artifact_impl(const uint8_t* data, size_t size,
                                  uint64_t identity);
bool metadata_materialize_deferred_public_type_impl(const char* name);
bool metadata_materialize_deferred_artifact_identity_impl(uint64_t identity);
bool metadata_flush_deferred_impl();
void metadata_clear_deferred_impl();
char* metadata_render_json_impl(const uint8_t* data, size_t size);
void metadata_free_json_impl(char* json);
bool metadata_register_artifact_file_impl(const char* filename);

}  // namespace vj::runtime
