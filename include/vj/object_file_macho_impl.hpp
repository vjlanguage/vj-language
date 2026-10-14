#pragma once

#include "vj/object_file.hpp"

namespace vj::codegen {
ObjectFileInfo* object_file_read_macho_impl(const char* path);
}  // namespace vj::codegen
