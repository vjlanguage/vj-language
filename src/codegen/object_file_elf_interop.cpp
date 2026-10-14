#include "vj/object_file.hpp"
#include "vj/object_file_elf_impl.hpp"

ObjectFileInfo* object_file_read_elf(const char* path) {
    return vj::codegen::object_file_read_elf_impl(path);
}
