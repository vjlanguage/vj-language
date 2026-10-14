#include "vj/bytecode.hpp"
#include "vj/ir.hpp"
#include "utils/vj_alloc.hpp"

#include <cstring>

namespace {

void destroy_retained_ir(IRModule* ir_module) {
    ir_module_destroy(ir_module);
}

}  // namespace

bool bc_module_retain_ir(BCModule* module, IRModule* ir_module) {
    if (!module || !ir_module || module->retained_ir || module->retained_ir_destroy) {
        return false;
    }
    ir_module_retain(ir_module);
    module->retained_ir = ir_module;
    module->retained_ir_destroy = destroy_retained_ir;
    return true;
}

bool bc_module_set_native_tier_input(BCModule* module, const uint8_t* data, size_t size) {
    if (!module || (!data && size != 0)) return false;
    uint8_t* copy = nullptr;
    if (size != 0) {
        copy = static_cast<uint8_t*>(vj_heap_alloc(size));
        if (!copy) return false;
        std::memcpy(copy, data, size);
    }
    if (module->native_tier_input_owned) {
        vj_heap_free(module->native_tier_input);
    }
    module->native_tier_input = copy;
    module->native_tier_input_size = size;
    module->native_tier_input_owned = true;
    return true;
}

const uint8_t* bc_module_native_tier_input(const BCModule* module, size_t* size_out) {
    if (size_out) *size_out = module ? module->native_tier_input_size : 0;
    return module ? module->native_tier_input : nullptr;
}
