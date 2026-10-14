#pragma once

#include "vj/bytecode.hpp"
#include <string_view>

namespace vj::codegen {

struct BCMetadataTypeOriginView {
    // All views and encoded argument bytes borrow the input graph buffer.
    std::string_view module_path;
    std::string_view type_name;
    std::string_view defining_module_path;
    uint64_t declaration_offset;
    uint32_t local_type_id;
    uint32_t element_type_id;
    uint32_t key_type_id;
    uint32_t value_type_id;
    uint32_t parent_type_id;
    uint32_t applied_argument_count;
    const uint8_t* applied_argument_ids_le;
    uint8_t kind;
    bool has_declaration_offset;
};
using BCMetadataTypeOriginVisitor = bool (*)(const BCMetadataTypeOriginView&, void*);
bool bc_metadata_visit_type_origins_impl(const uint8_t* data, size_t size,
                                         BCMetadataTypeOriginVisitor visitor, void* context);

bool bc_metadata_validate_impl(const uint8_t* data, size_t size);
bool bc_metadata_validate_authenticated_impl(const uint8_t* data, size_t size);
BCMetadataProfile bc_metadata_profile_impl(const uint8_t* data, size_t size);
uint64_t bc_metadata_identity_impl(const uint8_t* data, size_t size);
uint8_t* bc_serialize_impl(const BCModule* module, size_t* size_out);
uint8_t* bc_serialize_deployment_impl(const BCModule* module, size_t* size_out);
uint8_t* bc_serialize_startup_image_impl(const BCModule* module, size_t* size_out);
bool bc_write_file_impl(const BCModule* module, const char* filename);
bool bc_write_startup_image_file_impl(const BCModule* module, const char* filename);
BCModule* bc_deserialize_impl(const uint8_t* data, size_t size);
BCModule* bc_deserialize_with_backing_impl(const uint8_t* data, size_t size,
                                           const void* backing_mapping,
                                           size_t backing_mapping_size);
BCModule* bc_deserialize_with_backing_verified_impl(const uint8_t* data, size_t size,
                                                    const void* backing_mapping,
                                                    size_t backing_mapping_size);
BCModule* bc_read_file_impl(const char* filename);
BCModule* bc_read_file_verified_impl(const char* filename);
const char* bc_bytecode_last_error_impl(void);
bool vj_metadata_register_bytecode_file_impl(const char* filename);
bool bc_enable_mapped_lazy_bodies_impl(BCModule* module);
bool bc_materialize_mapped_function_body_impl(BCModule* module, uint32_t function_index);
bool bc_module_has_mapped_lazy_bodies_impl(const BCModule* module);
const BCMappedBodySlice* bc_mapped_body_slice_find_impl(
    const BCModule* module, uint32_t function_index);

} // namespace vj::codegen
