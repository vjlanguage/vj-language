#pragma once
/**
 * @file ir/ir.hpp
 * @brief C++20 modeling layer for IR instruction/module/builder orchestration
 */

#include <memory>
#include <variant>
#include <vector>

#include "vj/ir_builder.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/ast.hpp"
#include "vj/module.hpp"
#include "vj/symbol_table.hpp"

namespace vj::ir {

struct IRConst {
    const ::IRInstruction* inst;
};

struct IRBinOp {
    const ::IRInstruction* inst;
};

struct IRCall {
    const ::IRInstruction* inst;
};

struct IRStructSet {
    const ::IRInstruction* inst;
};

struct IROther {
    const ::IRInstruction* inst;
};

using IRInstructionVariant = std::variant<IRConst, IRBinOp, IRCall, IRStructSet, IROther>;

class IRInstructionModel {
   public:
    explicit IRInstructionModel(const ::IRInstruction* instruction) : instruction_(instruction) {}

    const ::IRInstruction* raw() const {
        return instruction_;
    }
    IROpcode opcode() const {
        return instruction_ ? static_cast<IROpcode>(vj::IRInstructionView{instruction_}.opcode())
                            : IR_NOP;
    }

    IRInstructionVariant as_variant() const {
        if (!instruction_) {
            return IROther{instruction_};
        }

        auto const view = vj::IRInstructionView{instruction_};
        switch (opcode()) {
            case IR_ADD:
            case IR_SUB:
            case IR_MUL:
            case IR_DIV:
            case IR_MOD:
            case IR_CMP_EQ:
            case IR_CMP_NE:
            case IR_CMP_LT:
            case IR_CMP_LE:
            case IR_CMP_GT:
            case IR_CMP_GE:
                return IRBinOp{instruction_};
            case IR_CALL:
            case IR_CALL_INTERFACE:
            case IR_INTERFACE_WRAP:
                return IRCall{instruction_};
            case IR_STRUCT_SET:
                return IRStructSet{instruction_};
            case IR_COPY: {
                auto const operand = view.operand(0);
                if (operand && operand.kind() == vj::IRValueKindEnum::Constant) {
                    return IRConst{instruction_};
                }
                return IROther{instruction_};
            }
            default:
                return IROther{instruction_};
        }
    }

   private:
    const ::IRInstruction* instruction_;
};

class IRModuleModel {
   public:
    explicit IRModuleModel(::IRModule* module) : module_(module, &ir_module_destroy) {}

    IRModuleModel(const IRModuleModel&) = delete;
    IRModuleModel& operator=(const IRModuleModel&) = delete;
    IRModuleModel(IRModuleModel&&) noexcept = default;
    IRModuleModel& operator=(IRModuleModel&&) noexcept = default;

    ::IRModule* raw() const {
        return module_.get();
    }
    ::IRModule* release() {
        return module_.release();
    }

    std::vector<::IRFunction*> functions() const {
        std::vector<::IRFunction*> result;
        ::IRModule* module = module_.get();
        if (!module) {
            return result;
        }
        for (::IRFunction* fn = module->first_function; fn; fn = fn->next) {
            result.push_back(fn);
        }
        return result;
    }

   private:
    std::unique_ptr<::IRModule, void (*)(::IRModule*)> module_;
};

class IRBuilderModel {
   public:
    explicit IRBuilderModel(const char* module_name)
        : builder_(ir_builder_create(module_name), &ir_builder_destroy) {}

    bool valid() const {
        return builder_ != nullptr;
    }
    ::IRBuilder* raw() const {
        return builder_.get();
    }

    bool build_program(::ASTProgram* program, ::SymbolTable* symbols,
                       ::VJModuleLoader* module_loader = nullptr) {
        if (!builder_) {
            return false;
        }
        return ir_builder_build_program(builder_.get(), program, symbols, module_loader);
    }

    bool has_error() const {
        if (!builder_) {
            return true;
        }
        return ir_builder_has_error(builder_.get());
    }

    const char* error_message() const {
        if (!builder_) {
            return "IRBuilderModel is not initialized";
        }
        return ir_builder_get_error(builder_.get());
    }

    IRModuleModel take_module() {
        if (!builder_) {
            return IRModuleModel(nullptr);
        }
        return IRModuleModel(ir_builder_get_module(builder_.get()));
    }

   private:
    std::unique_ptr<::IRBuilder, void (*)(::IRBuilder*)> builder_;
};

}  // namespace vj::ir
