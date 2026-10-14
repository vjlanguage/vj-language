/**
 * @file metadata_registry_interop.cpp
 * @brief C ABI bridge for the C++20 metadata-registry implementation.
 */

#include "vj/runtime/metadata_registry_impl.hpp"

#include "vj/types.hpp"

extern "C" bool vj_metadata_register_artifact(const uint8_t* data,
                                                size_t size) {
    return vj::runtime::metadata_register_artifact_impl(data, size);
}

extern "C" char* vj_metadata_render_json(const uint8_t* data, size_t size) {
    return vj::runtime::metadata_render_json_impl(data, size);
}

extern "C" void vj_metadata_free_json(char* json) {
    vj::runtime::metadata_free_json_impl(json);
}

extern "C" bool vj_metadata_register_artifact_file(const char* filename) {
    return vj::runtime::metadata_register_artifact_file_impl(filename);
}
