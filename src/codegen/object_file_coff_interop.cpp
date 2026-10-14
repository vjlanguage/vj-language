#include "vj/object_file.hpp"
#include "vj/object_file_coff_impl.hpp"

ObjectFileInfo* object_file_read_coff(const char* path) {
    return vj::codegen::object_file_read_coff_impl(path);
}
