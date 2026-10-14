#pragma once

#include "vj/ir_serial.hpp"

namespace vj::ir {

bool serialize_text_impl(const IRModule* module, FILE* out);

}  // namespace vj::ir
