#include "vj/object_file.hpp"
#include "vj/object_file_macho_impl.hpp"

ObjectFileInfo* object_file_read_macho(const char* path) {
    return vj::codegen::object_file_read_macho_impl(path);
}
