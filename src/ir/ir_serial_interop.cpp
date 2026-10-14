#include "vj/ir_serial.hpp"
#include "vj/ir_serial_impl.hpp"

bool ir_serialize_text(const IRModule* module, FILE* out) {
    return vj::ir::serialize_text_impl(module, out);
}
