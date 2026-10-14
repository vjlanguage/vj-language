#pragma once

#include "vj/object_file.hpp"

namespace vj::codegen {

ObjectFileInfo* object_file_read_elf_impl(const char* path);

}  // namespace vj::codegen
