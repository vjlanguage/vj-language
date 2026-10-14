/**
 * @file ir_serial.cpp
 * @brief Diagnostic VJ IR text emission.
 */

#include "vj/ir_serial_impl.hpp"
#include "vj/ir.hpp"

#include <stdio.h>

namespace vj::ir {

bool serialize_text_impl(const IRModule* module, FILE* out) {
    if (!module || !out) {
        return false;
    }

    fprintf(out, "; VJ diagnostic IR listing: %s\n",
            module->name ? module->name : "unnamed");
    fprintf(out, "; Functions: %zu\n\n", module->function_count);

    for (const IRFunction* function = module->first_function; function;
         function = function->next) {
        fprintf(out, "define %s {\n", function->name ? function->name : "unnamed");
        for (const IRBasicBlock* block = function->first_block; block; block = block->next) {
            fprintf(out, "  %s:\n", block->name ? block->name : "bb");
            for (const IRInstruction* instruction = block->first_inst; instruction;
                 instruction = instruction->next) {
                fprintf(out, "    ; opcode %d\n", instruction->opcode);
            }
        }
        fprintf(out, "}\n\n");
    }

    return ferror(out) == 0;
}

}  // namespace vj::ir
