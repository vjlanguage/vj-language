/** C ABI facade for the C++20 bytecode serialization implementation. */

#include "vj/bytecode.hpp"
#include "vj/bytecode_serial_impl.hpp"

bool bc_metadata_validate(const uint8_t* data, size_t size) { return vj::codegen::bc_metadata_validate_impl(data, size); }
bool bc_metadata_validate_authenticated(const uint8_t* data, size_t size) {
    return vj::codegen::bc_metadata_validate_authenticated_impl(data, size);
}
BCMetadataProfile bc_metadata_profile(const uint8_t* data, size_t size) { return vj::codegen::bc_metadata_profile_impl(data, size); }
uint64_t bc_metadata_identity(const uint8_t* data, size_t size) { return vj::codegen::bc_metadata_identity_impl(data, size); }
uint8_t* bc_serialize(const BCModule* module, size_t* size_out) { return vj::codegen::bc_serialize_impl(module, size_out); }
uint8_t* bc_serialize_deployment(const BCModule* module, size_t* size_out) { return vj::codegen::bc_serialize_deployment_impl(module, size_out); }
uint8_t* bc_serialize_startup_image(const BCModule* module, size_t* size_out) { return vj::codegen::bc_serialize_startup_image_impl(module, size_out); }
bool bc_write_file(const BCModule* module, const char* filename) { return vj::codegen::bc_write_file_impl(module, filename); }
bool bc_write_startup_image_file(const BCModule* module, const char* filename) {
    return vj::codegen::bc_write_startup_image_file_impl(module, filename);
}
BCModule* bc_deserialize(const uint8_t* data, size_t size) { return vj::codegen::bc_deserialize_impl(data, size); }
BCModule* bc_deserialize_with_backing(const uint8_t* data, size_t size,
                                      const void* backing_mapping,
                                      size_t backing_mapping_size) {
    return vj::codegen::bc_deserialize_with_backing_impl(
        data, size, backing_mapping, backing_mapping_size);
}
BCModule* bc_deserialize_with_backing_verified(const uint8_t* data, size_t size,
                                               const void* backing_mapping,
                                               size_t backing_mapping_size) {
    return vj::codegen::bc_deserialize_with_backing_verified_impl(
        data, size, backing_mapping, backing_mapping_size);
}
#if !defined(VJ_BYTECODE_PUBLIC_RUNTIME_OWNER)
BCModule* bc_read_file(const char* filename) { return vj::codegen::bc_read_file_impl(filename); }
BCModule* bc_read_file_verified(const char* filename) {
    return vj::codegen::bc_read_file_verified_impl(filename);
}
const char* bc_bytecode_last_error(void) {
    return vj::codegen::bc_bytecode_last_error_impl();
}
#endif
bool vj_metadata_register_bytecode_file(const char* filename) { return vj::codegen::vj_metadata_register_bytecode_file_impl(filename); }
bool bc_enable_mapped_lazy_bodies(BCModule* module) {
    return vj::codegen::bc_enable_mapped_lazy_bodies_impl(module);
}
bool bc_materialize_mapped_function_body(BCModule* module, uint32_t function_index) {
    return vj::codegen::bc_materialize_mapped_function_body_impl(module, function_index);
}
bool bc_module_has_mapped_lazy_bodies(const BCModule* module) {
    return vj::codegen::bc_module_has_mapped_lazy_bodies_impl(module);
}
