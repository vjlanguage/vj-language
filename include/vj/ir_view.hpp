/**
 * @file ir_view.hpp
 * @brief C++20 type-safe views over the VJ IR layer (Phase 9).
 *
 * Provides enum mirrors and non-owning view types (`IRValueView`, `IRModuleView`, …)
 * plus `IRModuleGuard` for RAII ownership. Include `vj/ir.hpp` before this header.
 *
 * @namespace vj
 * @see ir_view.hpp for `IROpcodeEnum`, `IRModuleView`, `IRModuleGuard`
 */
#pragma once

#include "vj/ir.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

// ir_module_destroy is the one runtime call needed by the RAII guard destructor.
void ir_module_destroy(IRModule* module);

namespace vj {

// ===========================================================================
// IROpcodeEnum — enum class mirroring IROpcode
// ===========================================================================
enum class IROpcodeEnum : int {
    // Arithmetic
    Add = 0,
    Sub,
    Mul,
    Div,
    Mod,
    Neg,
    // Bitwise
    And,
    Or,
    Xor,
    Shl,
    Shr,
    Sar,
    Not,
    // Comparison
    CmpEq,
    CmpNe,
    CmpLt,
    CmpLe,
    CmpGt,
    CmpGe,
    // Logical
    LogAnd,
    LogOr,
    LogNot,
    // Memory
    Load,
    Store,
    Alloca,
    Gep,
    // Control flow
    Jump,
    Branch,
    Call,
    CallInterface,
    InterfaceWrap,
    Ret,
    RetVoid,
    // Type conversion
    Cast,
    Trunc,
    Zext,
    Sext,
    Itof,
    Ftoi,
    Ftof,
    // SSA
    Phi,
    // Array / aggregate
    ArrayNew,
    ArrayGet,
    ArraySet,
    ArrayLen,
    ArraySlice,
    // Iterator
    IterNew,
    IterNext,
    IterUnpack,
    IterClose,
    // String
    StringNew,
    StringConcat,
    StringGet,
    StringLen,
    // Object / struct
    StructNew,
    StructGet,
    StructSet,
    // Variant / enum
    VariantNew,
    VariantGetTag,
    VariantGetPayload,
    VariantIs,
    TypeIs,
    // Function / closure
    Closure,
    LoadFunc,
    LoadCapture,
    StoreCapture,
    CaptureLocal,
    // Special
    Nop,
    Copy,
    Undef,
    Null,
    // Exception handling
    TryBegin,
    TryEnd,
    TryDisarm,
    CatchBegin,
    CatchEnd,
    FinallyBegin,
    FinallyEnd,
    Throw,
    Rethrow,
    Landingpad,
    // Defer
    DeferPush,
    DeferPopExec,
    // Debug / meta
    DebugLoc,
    Comment,
    RecordInit = IR_RECORD_INIT,
    ArrayInit = IR_ARRAY_INIT,
    ArrayAppend = IR_ARRAY_APPEND,
    Await = IR_AWAIT,
    OptionalNone = IR_OPTIONAL_NONE,
    OptionalWrap = IR_OPTIONAL_WRAP,
    OptionalHas = IR_OPTIONAL_HAS,
    OptionalUnwrap = IR_OPTIONAL_UNWRAP,
};

/// Returns a string_view name for the given opcode.  Fully inline, no C call.
[[nodiscard]] inline std::string_view ir_opcode_sv(IROpcodeEnum op) noexcept {
    switch (op) {
        case IROpcodeEnum::Add:
            return "add";
        case IROpcodeEnum::Sub:
            return "sub";
        case IROpcodeEnum::Mul:
            return "mul";
        case IROpcodeEnum::Div:
            return "div";
        case IROpcodeEnum::Mod:
            return "mod";
        case IROpcodeEnum::Neg:
            return "neg";
        case IROpcodeEnum::And:
            return "and";
        case IROpcodeEnum::Or:
            return "or";
        case IROpcodeEnum::Xor:
            return "xor";
        case IROpcodeEnum::Shl:
            return "shl";
        case IROpcodeEnum::Shr:
            return "shr";
        case IROpcodeEnum::Sar:
            return "sar";
        case IROpcodeEnum::Not:
            return "not";
        case IROpcodeEnum::CmpEq:
            return "cmp_eq";
        case IROpcodeEnum::CmpNe:
            return "cmp_ne";
        case IROpcodeEnum::CmpLt:
            return "cmp_lt";
        case IROpcodeEnum::CmpLe:
            return "cmp_le";
        case IROpcodeEnum::CmpGt:
            return "cmp_gt";
        case IROpcodeEnum::CmpGe:
            return "cmp_ge";
        case IROpcodeEnum::LogAnd:
            return "log_and";
        case IROpcodeEnum::LogOr:
            return "log_or";
        case IROpcodeEnum::LogNot:
            return "log_not";
        case IROpcodeEnum::Load:
            return "load";
        case IROpcodeEnum::Store:
            return "store";
        case IROpcodeEnum::Alloca:
            return "alloca";
        case IROpcodeEnum::Gep:
            return "gep";
        case IROpcodeEnum::Jump:
            return "jump";
        case IROpcodeEnum::Branch:
            return "branch";
        case IROpcodeEnum::Call:
            return "call";
        case IROpcodeEnum::CallInterface:
            return "call_interface";
        case IROpcodeEnum::InterfaceWrap:
            return "interface_wrap";
        case IROpcodeEnum::Ret:
            return "ret";
        case IROpcodeEnum::RetVoid:
            return "ret_void";
        case IROpcodeEnum::Cast:
            return "cast";
        case IROpcodeEnum::Trunc:
            return "trunc";
        case IROpcodeEnum::Zext:
            return "zext";
        case IROpcodeEnum::Sext:
            return "sext";
        case IROpcodeEnum::Itof:
            return "itof";
        case IROpcodeEnum::Ftoi:
            return "ftoi";
        case IROpcodeEnum::Ftof:
            return "ftof";
        case IROpcodeEnum::Phi:
            return "phi";
        case IROpcodeEnum::ArrayNew:
            return "array_new";
        case IROpcodeEnum::ArrayGet:
            return "array_get";
        case IROpcodeEnum::ArraySet:
            return "array_set";
        case IROpcodeEnum::ArrayLen:
            return "array_len";
        case IROpcodeEnum::ArraySlice:
            return "array_slice";
        case IROpcodeEnum::IterNew:
            return "iter_new";
        case IROpcodeEnum::IterNext:
            return "iter_next";
        case IROpcodeEnum::IterUnpack:
            return "iter_unpack";
        case IROpcodeEnum::IterClose:
            return "iter_close";
        case IROpcodeEnum::StringNew:
            return "string_new";
        case IROpcodeEnum::StringConcat:
            return "string_concat";
        case IROpcodeEnum::StringGet:
            return "string_get";
        case IROpcodeEnum::StringLen:
            return "string_len";
        case IROpcodeEnum::StructNew:
            return "struct_new";
        case IROpcodeEnum::StructGet:
            return "struct_get";
        case IROpcodeEnum::StructSet:
            return "struct_set";
        case IROpcodeEnum::VariantNew:
            return "variant_new";
        case IROpcodeEnum::VariantGetTag:
            return "variant_get_tag";
        case IROpcodeEnum::VariantGetPayload:
            return "variant_get_payload";
        case IROpcodeEnum::VariantIs:
            return "variant_is";
        case IROpcodeEnum::TypeIs:
            return "type_is";
        case IROpcodeEnum::Closure:
            return "closure";
        case IROpcodeEnum::LoadFunc:
            return "load_func";
        case IROpcodeEnum::LoadCapture:
            return "load_capture";
        case IROpcodeEnum::StoreCapture:
            return "store_capture";
        case IROpcodeEnum::CaptureLocal:
            return "capture_local";
        case IROpcodeEnum::Nop:
            return "nop";
        case IROpcodeEnum::Copy:
            return "copy";
        case IROpcodeEnum::Undef:
            return "undef";
        case IROpcodeEnum::Null:
            return "null";
        case IROpcodeEnum::TryBegin:
            return "try_begin";
        case IROpcodeEnum::TryEnd:
            return "try_end";
        case IROpcodeEnum::TryDisarm:
            return "try_disarm";
        case IROpcodeEnum::CatchBegin:
            return "catch_begin";
        case IROpcodeEnum::CatchEnd:
            return "catch_end";
        case IROpcodeEnum::FinallyBegin:
            return "finally_begin";
        case IROpcodeEnum::FinallyEnd:
            return "finally_end";
        case IROpcodeEnum::Throw:
            return "throw";
        case IROpcodeEnum::Rethrow:
            return "rethrow";
        case IROpcodeEnum::Landingpad:
            return "landingpad";
        case IROpcodeEnum::DeferPush:
            return "defer_push";
        case IROpcodeEnum::DeferPopExec:
            return "defer_pop_exec";
        case IROpcodeEnum::DebugLoc:
            return "debug_loc";
        case IROpcodeEnum::Comment:
            return "comment";
        case IROpcodeEnum::RecordInit:
            return "record.init";
        case IROpcodeEnum::ArrayInit:
            return "array.init";
        case IROpcodeEnum::ArrayAppend:
            return "array.append";
        case IROpcodeEnum::Await:
            return "await";
        case IROpcodeEnum::OptionalNone: return "optional.none";
        case IROpcodeEnum::OptionalWrap: return "optional.wrap";
        case IROpcodeEnum::OptionalHas: return "optional.has";
        case IROpcodeEnum::OptionalUnwrap: return "optional.unwrap";
    default:
        break;
    }
    return "<unknown_opcode>";
}

/// Returns true for control-flow terminator opcodes (inline, no C call).
[[nodiscard]] inline bool ir_opcode_is_terminator(IROpcodeEnum op) noexcept {
    switch (op) {
        case IROpcodeEnum::Jump:
        case IROpcodeEnum::Branch:
        case IROpcodeEnum::Ret:
        case IROpcodeEnum::RetVoid:
        case IROpcodeEnum::Throw:
        case IROpcodeEnum::Rethrow:
            return true;
        default:
            return false;
    }
}

/// Returns true for opcodes with observable side effects.
[[nodiscard]] inline bool ir_opcode_has_side_effects(IROpcodeEnum op) noexcept {
    switch (op) {
        case IROpcodeEnum::Store:
        case IROpcodeEnum::Call:
        case IROpcodeEnum::CallInterface:
        case IROpcodeEnum::Ret:
        case IROpcodeEnum::RetVoid:
        case IROpcodeEnum::Jump:
        case IROpcodeEnum::Branch:
        case IROpcodeEnum::Throw:
        case IROpcodeEnum::Rethrow:
        case IROpcodeEnum::TryBegin:
        case IROpcodeEnum::TryEnd:
        case IROpcodeEnum::TryDisarm:
        case IROpcodeEnum::CatchBegin:
        case IROpcodeEnum::CatchEnd:
        case IROpcodeEnum::FinallyBegin:
        case IROpcodeEnum::FinallyEnd:
        case IROpcodeEnum::DeferPush:
        case IROpcodeEnum::DeferPopExec:
        case IROpcodeEnum::IterClose:
        case IROpcodeEnum::DebugLoc:
        case IROpcodeEnum::RecordInit:
        case IROpcodeEnum::ArrayInit:
        case IROpcodeEnum::ArrayAppend:
        case IROpcodeEnum::Await:
        case IROpcodeEnum::OptionalNone:
        case IROpcodeEnum::OptionalWrap:
        case IROpcodeEnum::OptionalHas:
        case IROpcodeEnum::OptionalUnwrap:
            return true;
        default:
            return false;
    }
}

// ===========================================================================
// IRTypeKindEnum — enum class mirroring IRTypeKind
// ===========================================================================
enum class IRTypeKindEnum : int {
    Void = 0,
    I1,  // bool / 1-bit
    I8,
    I16,
    I32,
    I64,
    Any,
    F32,
    F64,
    Ptr,
    Array,
    Struct,
    Function,
    String,
    Null,
    Nullable,
    Union,
    Task,
    Bytes,
    DynamicObject,
};

[[nodiscard]] inline std::string_view ir_typekind_sv(IRTypeKindEnum k) noexcept {
    switch (k) {
        case IRTypeKindEnum::Void:
            return "void";
        case IRTypeKindEnum::I1:
            return "i1";
        case IRTypeKindEnum::I8:
            return "i8";
        case IRTypeKindEnum::I16:
            return "i16";
        case IRTypeKindEnum::I32:
            return "i32";
        case IRTypeKindEnum::I64:
            return "i64";
        case IRTypeKindEnum::Any:
            return "any";
        case IRTypeKindEnum::F32:
            return "f32";
        case IRTypeKindEnum::F64:
            return "f64";
        case IRTypeKindEnum::Ptr:
            return "ptr";
        case IRTypeKindEnum::Array:
            return "array";
        case IRTypeKindEnum::Struct:
            return "struct";
        case IRTypeKindEnum::Function:
            return "function";
        case IRTypeKindEnum::String:
            return "string";
        case IRTypeKindEnum::Null:
            return "null";
        case IRTypeKindEnum::Nullable:
            return "nullable";
        case IRTypeKindEnum::Task:
            return "task";
        case IRTypeKindEnum::Bytes:
            return "bytes";
        case IRTypeKindEnum::DynamicObject:
            return "dynamic_object";
        case IRTypeKindEnum::Union:
            return "union";
    }
    return "<unknown_type>";
}

[[nodiscard]] inline bool ir_typekind_is_integer(IRTypeKindEnum k) noexcept {
    return k == IRTypeKindEnum::I1 || k == IRTypeKindEnum::I8 || k == IRTypeKindEnum::I16 ||
           k == IRTypeKindEnum::I32 || k == IRTypeKindEnum::I64;
}

[[nodiscard]] inline bool ir_typekind_is_float(IRTypeKindEnum k) noexcept {
    return k == IRTypeKindEnum::F32 || k == IRTypeKindEnum::F64;
}

// ===========================================================================
// IRValueKindEnum — enum class mirroring IRValueKind
// ===========================================================================
enum class IRValueKindEnum : int {
    Undef = 0,
    Register,
    Constant,
    Global,
    Function,
    BasicBlock,
    Argument,
};

[[nodiscard]] inline std::string_view ir_valuekind_sv(IRValueKindEnum k) noexcept {
    switch (k) {
        case IRValueKindEnum::Undef:
            return "undef";
        case IRValueKindEnum::Register:
            return "register";
        case IRValueKindEnum::Constant:
            return "constant";
        case IRValueKindEnum::Global:
            return "global";
        case IRValueKindEnum::Function:
            return "function";
        case IRValueKindEnum::BasicBlock:
            return "basic_block";
        case IRValueKindEnum::Argument:
            return "argument";
    }
    return "<unknown_valuekind>";
}

// ===========================================================================
// IRTypeView — non-owning, read-only view of IRType*
// ===========================================================================
class IRTypeView {
    const IRType* ptr_ = nullptr;

   public:
    constexpr IRTypeView() noexcept = default;
    explicit constexpr IRTypeView(const IRType* p) noexcept : ptr_(p) {}

    [[nodiscard]] explicit constexpr operator bool() const noexcept {
        return ptr_ != nullptr;
    }
    [[nodiscard]] const IRType* raw() const noexcept {
        return ptr_;
    }

    [[nodiscard]] IRTypeKindEnum kind() const noexcept;
    [[nodiscard]] std::string_view name() const noexcept;
    /// Semantic ownership remains in the semantic layer; this is a read-only escape hatch.
    [[nodiscard]] const Type* semantic_type() const noexcept;
    [[nodiscard]] uint8_t metadata_kind() const noexcept;
    [[nodiscard]] uint8_t metadata_visibility() const noexcept;
    [[nodiscard]] const void* metadata_declaration() const noexcept;
    [[nodiscard]] const void* metadata_owner_declaration() const noexcept;
    [[nodiscard]] bool is_void() const noexcept;
    [[nodiscard]] bool is_integer() const noexcept;
    [[nodiscard]] bool is_float() const noexcept;
    [[nodiscard]] bool is_pointer() const noexcept;
    [[nodiscard]] bool is_array() const noexcept;
    [[nodiscard]] bool is_struct() const noexcept;
    [[nodiscard]] bool is_function() const noexcept;
    [[nodiscard]] bool is_variadic() const noexcept;
    [[nodiscard]] std::size_t array_length() const noexcept;
    [[nodiscard]] IRTypeView array_element_type() const noexcept;
    [[nodiscard]] IRTypeView pointee_type() const noexcept;
    [[nodiscard]] std::span<IRType* const> struct_fields() const noexcept;
    [[nodiscard]] std::span<char* const> struct_field_names() const noexcept;
    [[nodiscard]] std::span<IRType* const> function_parameters() const noexcept;
    [[nodiscard]] IRTypeView function_return_type() const noexcept;
    [[nodiscard]] std::string_view kind_sv() const noexcept;
};

// ===========================================================================
// IRValueView — non-owning, read-only view of IRValue*
// ===========================================================================
class IRInstructionView;
class IRBlockView;

class IRValueView {
    const IRValue* ptr_ = nullptr;

   public:
    constexpr IRValueView() noexcept = default;
    explicit constexpr IRValueView(const IRValue* p) noexcept : ptr_(p) {}

    [[nodiscard]] explicit constexpr operator bool() const noexcept {
        return ptr_ != nullptr;
    }
    [[nodiscard]] const IRValue* raw() const noexcept {
        return ptr_;
    }

    [[nodiscard]] IRValueKindEnum kind() const noexcept;
    [[nodiscard]] uint32_t id() const noexcept;
    [[nodiscard]] uint32_t argument_index() const noexcept;
    [[nodiscard]] std::string_view name() const noexcept;
    [[nodiscard]] IRTypeView type() const noexcept;
    [[nodiscard]] bool is_constant() const noexcept;
    [[nodiscard]] int64_t constant_int() const noexcept;
    [[nodiscard]] double constant_float() const noexcept;
    [[nodiscard]] const void* constant_pointer() const noexcept;
    [[nodiscard]] bool is_string_constant() const noexcept;
    [[nodiscard]] std::string_view constant_string() const noexcept;
    [[nodiscard]] std::size_t constant_string_length() const noexcept;
    [[nodiscard]] bool is_register() const noexcept;
    [[nodiscard]] bool is_undef() const noexcept;
    [[nodiscard]] IRBlockView basic_block() const noexcept;
    [[nodiscard]] IRInstructionView definition() const noexcept;
};

// ===========================================================================
// IRInstructionView — non-owning, read-only view of IRInstruction*
// ===========================================================================
class IRBlockView;

class IRInstructionView {
    const IRInstruction* ptr_ = nullptr;

   public:
    constexpr IRInstructionView() noexcept = default;
    explicit constexpr IRInstructionView(const IRInstruction* p) noexcept : ptr_(p) {}

    [[nodiscard]] explicit constexpr operator bool() const noexcept {
        return ptr_ != nullptr;
    }
    [[nodiscard]] const IRInstruction* raw() const noexcept {
        return ptr_;
    }

    [[nodiscard]] IROpcodeEnum opcode() const noexcept;
    [[nodiscard]] uint32_t debug_line() const noexcept;
    [[nodiscard]] IRTypeView type() const noexcept;
    [[nodiscard]] IRValueView result() const noexcept;
    [[nodiscard]] IRValueView secondary_result() const noexcept;
    [[nodiscard]] IRValueView call_function() const noexcept;
    [[nodiscard]] IRValueView interface_call_receiver() const noexcept;
    [[nodiscard]] IRValueView interface_call_interface_id() const noexcept;
    [[nodiscard]] IRValueView interface_call_method_index() const noexcept;
    [[nodiscard]] bool interface_call_result_is_dynamic_abi() const noexcept;
    [[nodiscard]] IRValueView branch_condition() const noexcept;
    [[nodiscard]] IRBlockView branch_true_block() const noexcept;
    [[nodiscard]] IRBlockView branch_false_block() const noexcept;
    [[nodiscard]] std::size_t operand_count() const noexcept;
    /// Read-only view over all operands; the instruction retains ownership.
    [[nodiscard]] std::span<IRValue* const> operands() const noexcept;
    [[nodiscard]] std::span<IRValue* const> phi_values() const noexcept;
    [[nodiscard]] std::span<IRBasicBlock* const> phi_blocks() const noexcept;
    [[nodiscard]] std::span<IRValue* const> call_arguments() const noexcept;
    [[nodiscard]] std::span<IRValue* const> interface_call_arguments() const noexcept;
    [[nodiscard]] IRValueView interface_wrap_concrete() const noexcept;
    [[nodiscard]] IRValueView interface_wrap_interface_id() const noexcept;
    [[nodiscard]] std::size_t interface_wrap_method_count() const noexcept;
    [[nodiscard]] std::span<IRValue* const> interface_wrap_methods() const noexcept;
    [[nodiscard]] IRBlockView parent_block() const noexcept;
    [[nodiscard]] IRValueView operand(size_t i) const noexcept;
    [[nodiscard]] bool is_terminator() const noexcept;
    [[nodiscard]] bool has_side_effects() const noexcept;
    [[nodiscard]] std::string_view opcode_sv() const noexcept;

    // Navigation: next/prev in doubly-linked instruction list
    [[nodiscard]] IRInstructionView next() const noexcept;
    [[nodiscard]] IRInstructionView prev() const noexcept;
};

// ===========================================================================
// IR instruction visitor dispatch
// ===========================================================================
// Provides a typed switch-based dispatch path for instruction processing
// without exposing raw integer opcodes at call sites.
template <typename Visitor>
inline decltype(auto) ir_visit_instruction(const IRInstructionView& inst, Visitor&& visitor) {
    if (!inst) {
        return visitor(IROpcodeEnum::Nop, inst);
    }

    switch (inst.opcode()) {
        case IROpcodeEnum::Add:
            return visitor(IROpcodeEnum::Add, inst);
        case IROpcodeEnum::Sub:
            return visitor(IROpcodeEnum::Sub, inst);
        case IROpcodeEnum::Mul:
            return visitor(IROpcodeEnum::Mul, inst);
        case IROpcodeEnum::Div:
            return visitor(IROpcodeEnum::Div, inst);
        case IROpcodeEnum::Mod:
            return visitor(IROpcodeEnum::Mod, inst);
        case IROpcodeEnum::Neg:
            return visitor(IROpcodeEnum::Neg, inst);
        case IROpcodeEnum::And:
            return visitor(IROpcodeEnum::And, inst);
        case IROpcodeEnum::Or:
            return visitor(IROpcodeEnum::Or, inst);
        case IROpcodeEnum::Xor:
            return visitor(IROpcodeEnum::Xor, inst);
        case IROpcodeEnum::Shl:
            return visitor(IROpcodeEnum::Shl, inst);
        case IROpcodeEnum::Shr:
            return visitor(IROpcodeEnum::Shr, inst);
        case IROpcodeEnum::Sar:
            return visitor(IROpcodeEnum::Sar, inst);
        case IROpcodeEnum::Not:
            return visitor(IROpcodeEnum::Not, inst);
        case IROpcodeEnum::CmpEq:
            return visitor(IROpcodeEnum::CmpEq, inst);
        case IROpcodeEnum::CmpNe:
            return visitor(IROpcodeEnum::CmpNe, inst);
        case IROpcodeEnum::CmpLt:
            return visitor(IROpcodeEnum::CmpLt, inst);
        case IROpcodeEnum::CmpLe:
            return visitor(IROpcodeEnum::CmpLe, inst);
        case IROpcodeEnum::CmpGt:
            return visitor(IROpcodeEnum::CmpGt, inst);
        case IROpcodeEnum::CmpGe:
            return visitor(IROpcodeEnum::CmpGe, inst);
        case IROpcodeEnum::LogAnd:
            return visitor(IROpcodeEnum::LogAnd, inst);
        case IROpcodeEnum::LogOr:
            return visitor(IROpcodeEnum::LogOr, inst);
        case IROpcodeEnum::LogNot:
            return visitor(IROpcodeEnum::LogNot, inst);
        case IROpcodeEnum::Load:
            return visitor(IROpcodeEnum::Load, inst);
        case IROpcodeEnum::Store:
            return visitor(IROpcodeEnum::Store, inst);
        case IROpcodeEnum::Alloca:
            return visitor(IROpcodeEnum::Alloca, inst);
        case IROpcodeEnum::Gep:
            return visitor(IROpcodeEnum::Gep, inst);
        case IROpcodeEnum::Jump:
            return visitor(IROpcodeEnum::Jump, inst);
        case IROpcodeEnum::Branch:
            return visitor(IROpcodeEnum::Branch, inst);
        case IROpcodeEnum::Call:
            return visitor(IROpcodeEnum::Call, inst);
        case IROpcodeEnum::CallInterface:
            return visitor(IROpcodeEnum::CallInterface, inst);
        case IROpcodeEnum::Ret:
            return visitor(IROpcodeEnum::Ret, inst);
        case IROpcodeEnum::RetVoid:
            return visitor(IROpcodeEnum::RetVoid, inst);
        case IROpcodeEnum::Cast:
            return visitor(IROpcodeEnum::Cast, inst);
        case IROpcodeEnum::Trunc:
            return visitor(IROpcodeEnum::Trunc, inst);
        case IROpcodeEnum::Zext:
            return visitor(IROpcodeEnum::Zext, inst);
        case IROpcodeEnum::Sext:
            return visitor(IROpcodeEnum::Sext, inst);
        case IROpcodeEnum::Itof:
            return visitor(IROpcodeEnum::Itof, inst);
        case IROpcodeEnum::Ftoi:
            return visitor(IROpcodeEnum::Ftoi, inst);
        case IROpcodeEnum::Ftof:
            return visitor(IROpcodeEnum::Ftof, inst);
        case IROpcodeEnum::Phi:
            return visitor(IROpcodeEnum::Phi, inst);
        case IROpcodeEnum::ArrayNew:
            return visitor(IROpcodeEnum::ArrayNew, inst);
        case IROpcodeEnum::ArrayGet:
            return visitor(IROpcodeEnum::ArrayGet, inst);
        case IROpcodeEnum::ArraySet:
            return visitor(IROpcodeEnum::ArraySet, inst);
        case IROpcodeEnum::ArrayLen:
            return visitor(IROpcodeEnum::ArrayLen, inst);
        case IROpcodeEnum::ArraySlice:
            return visitor(IROpcodeEnum::ArraySlice, inst);
        case IROpcodeEnum::IterNew:
            return visitor(IROpcodeEnum::IterNew, inst);
        case IROpcodeEnum::IterNext:
            return visitor(IROpcodeEnum::IterNext, inst);
        case IROpcodeEnum::IterUnpack:
            return visitor(IROpcodeEnum::IterUnpack, inst);
        case IROpcodeEnum::IterClose:
            return visitor(IROpcodeEnum::IterClose, inst);
        case IROpcodeEnum::StringNew:
            return visitor(IROpcodeEnum::StringNew, inst);
        case IROpcodeEnum::StringConcat:
            return visitor(IROpcodeEnum::StringConcat, inst);
        case IROpcodeEnum::StringGet:
            return visitor(IROpcodeEnum::StringGet, inst);
        case IROpcodeEnum::StringLen:
            return visitor(IROpcodeEnum::StringLen, inst);
        case IROpcodeEnum::StructNew:
            return visitor(IROpcodeEnum::StructNew, inst);
        case IROpcodeEnum::StructGet:
            return visitor(IROpcodeEnum::StructGet, inst);
        case IROpcodeEnum::StructSet:
            return visitor(IROpcodeEnum::StructSet, inst);
        case IROpcodeEnum::VariantNew:
            return visitor(IROpcodeEnum::VariantNew, inst);
        case IROpcodeEnum::VariantGetTag:
            return visitor(IROpcodeEnum::VariantGetTag, inst);
        case IROpcodeEnum::VariantGetPayload:
            return visitor(IROpcodeEnum::VariantGetPayload, inst);
        case IROpcodeEnum::VariantIs:
            return visitor(IROpcodeEnum::VariantIs, inst);
        case IROpcodeEnum::TypeIs:
            return visitor(IROpcodeEnum::TypeIs, inst);
        case IROpcodeEnum::Closure:
            return visitor(IROpcodeEnum::Closure, inst);
        case IROpcodeEnum::LoadFunc:
            return visitor(IROpcodeEnum::LoadFunc, inst);
        case IROpcodeEnum::LoadCapture:
            return visitor(IROpcodeEnum::LoadCapture, inst);
        case IROpcodeEnum::StoreCapture:
            return visitor(IROpcodeEnum::StoreCapture, inst);
        case IROpcodeEnum::CaptureLocal:
            return visitor(IROpcodeEnum::CaptureLocal, inst);
        case IROpcodeEnum::Nop:
            return visitor(IROpcodeEnum::Nop, inst);
        case IROpcodeEnum::Copy:
            return visitor(IROpcodeEnum::Copy, inst);
        case IROpcodeEnum::Undef:
            return visitor(IROpcodeEnum::Undef, inst);
        case IROpcodeEnum::Null:
            return visitor(IROpcodeEnum::Null, inst);
        case IROpcodeEnum::TryBegin:
            return visitor(IROpcodeEnum::TryBegin, inst);
        case IROpcodeEnum::TryEnd:
            return visitor(IROpcodeEnum::TryEnd, inst);
        case IROpcodeEnum::TryDisarm:
            return visitor(IROpcodeEnum::TryDisarm, inst);
        case IROpcodeEnum::CatchBegin:
            return visitor(IROpcodeEnum::CatchBegin, inst);
        case IROpcodeEnum::CatchEnd:
            return visitor(IROpcodeEnum::CatchEnd, inst);
        case IROpcodeEnum::FinallyBegin:
            return visitor(IROpcodeEnum::FinallyBegin, inst);
        case IROpcodeEnum::FinallyEnd:
            return visitor(IROpcodeEnum::FinallyEnd, inst);
        case IROpcodeEnum::Throw:
            return visitor(IROpcodeEnum::Throw, inst);
        case IROpcodeEnum::Rethrow:
            return visitor(IROpcodeEnum::Rethrow, inst);
        case IROpcodeEnum::Landingpad:
            return visitor(IROpcodeEnum::Landingpad, inst);
        case IROpcodeEnum::DeferPush:
            return visitor(IROpcodeEnum::DeferPush, inst);
        case IROpcodeEnum::DeferPopExec:
            return visitor(IROpcodeEnum::DeferPopExec, inst);
        case IROpcodeEnum::DebugLoc:
            return visitor(IROpcodeEnum::DebugLoc, inst);
        case IROpcodeEnum::Comment:
            return visitor(IROpcodeEnum::Comment, inst);
        case IROpcodeEnum::RecordInit:
            return visitor(IROpcodeEnum::RecordInit, inst);
        case IROpcodeEnum::ArrayInit:
            return visitor(IROpcodeEnum::ArrayInit, inst);
        case IROpcodeEnum::ArrayAppend:
            return visitor(IROpcodeEnum::ArrayAppend, inst);
        case IROpcodeEnum::Await:
            return visitor(IROpcodeEnum::Await, inst);
        case IROpcodeEnum::OptionalNone: return visitor(IROpcodeEnum::OptionalNone, inst);
        case IROpcodeEnum::OptionalWrap: return visitor(IROpcodeEnum::OptionalWrap, inst);
        case IROpcodeEnum::OptionalHas: return visitor(IROpcodeEnum::OptionalHas, inst);
        case IROpcodeEnum::OptionalUnwrap: return visitor(IROpcodeEnum::OptionalUnwrap, inst);
        default:
            return visitor(IROpcodeEnum::Nop, inst);
    }
    return visitor(IROpcodeEnum::Nop, inst);
}

// ===========================================================================
// IRBlockView — non-owning, read-only view of IRBasicBlock*
// ===========================================================================
class IRBlockView {
    const IRBasicBlock* ptr_ = nullptr;

   public:
    constexpr IRBlockView() noexcept = default;
    explicit constexpr IRBlockView(const IRBasicBlock* p) noexcept : ptr_(p) {}

    [[nodiscard]] explicit constexpr operator bool() const noexcept {
        return ptr_ != nullptr;
    }
    [[nodiscard]] const IRBasicBlock* raw() const noexcept {
        return ptr_;
    }

    [[nodiscard]] uint32_t id() const noexcept;
    [[nodiscard]] std::string_view name() const noexcept;
    [[nodiscard]] std::size_t instruction_count() const noexcept;
    [[nodiscard]] IRInstructionView first_instruction() const noexcept;
    [[nodiscard]] IRInstructionView last_instruction() const noexcept;
    [[nodiscard]] std::size_t predecessor_count() const noexcept;
    [[nodiscard]] std::size_t successor_count() const noexcept;
    [[nodiscard]] std::span<IRBasicBlock* const> predecessors() const noexcept;
    [[nodiscard]] std::span<IRBasicBlock* const> successors() const noexcept;
    [[nodiscard]] std::span<IRBasicBlock* const> dominator_children() const noexcept;
    [[nodiscard]] bool is_empty() const noexcept;

    // Navigation: next/prev block in function's linked list
    [[nodiscard]] IRBlockView next() const noexcept;
    [[nodiscard]] IRBlockView prev() const noexcept;
};

// ===========================================================================
// IRException*View — non-owning views over exception metadata
// ===========================================================================
class IRExceptionHandlerView {
    const IRExceptionHandler* ptr_ = nullptr;

   public:
    constexpr IRExceptionHandlerView() noexcept = default;
    explicit constexpr IRExceptionHandlerView(const IRExceptionHandler* p) noexcept : ptr_(p) {}

    [[nodiscard]] explicit constexpr operator bool() const noexcept { return ptr_ != nullptr; }
    [[nodiscard]] const IRExceptionHandler* raw() const noexcept { return ptr_; }
    [[nodiscard]] IRBlockView try_begin() const noexcept;
    [[nodiscard]] IRBlockView try_end() const noexcept;
    [[nodiscard]] std::span<IRBasicBlock* const> catch_blocks() const noexcept;
    [[nodiscard]] std::span<IRType* const> catch_types() const noexcept;
    [[nodiscard]] std::span<IRBasicBlock* const> catch_body_blocks() const noexcept;
    [[nodiscard]] IRBlockView finally_block() const noexcept;
};

class IRExceptionTableView {
    const IRExceptionTable* ptr_ = nullptr;

   public:
    constexpr IRExceptionTableView() noexcept = default;
    explicit constexpr IRExceptionTableView(const IRExceptionTable* p) noexcept : ptr_(p) {}

    [[nodiscard]] explicit constexpr operator bool() const noexcept { return ptr_ != nullptr; }
    [[nodiscard]] const IRExceptionTable* raw() const noexcept { return ptr_; }
    [[nodiscard]] std::span<IRExceptionHandler* const> handlers() const noexcept;
};

// ===========================================================================
// IRFunctionView — non-owning, read-only view of IRFunction*
// ===========================================================================
class IRFunctionView {
    const IRFunction* ptr_ = nullptr;

   public:
    constexpr IRFunctionView() noexcept = default;
    explicit constexpr IRFunctionView(const IRFunction* p) noexcept : ptr_(p) {}

    [[nodiscard]] explicit constexpr operator bool() const noexcept {
        return ptr_ != nullptr;
    }
    [[nodiscard]] const IRFunction* raw() const noexcept {
        return ptr_;
    }

    [[nodiscard]] std::string_view name() const noexcept;
    [[nodiscard]] IRTypeView type() const noexcept;
    [[nodiscard]] std::size_t param_count() const noexcept;
    [[nodiscard]] std::size_t block_count() const noexcept;
    [[nodiscard]] std::size_t local_count() const noexcept;
    [[nodiscard]] std::span<IRValue* const> parameters() const noexcept;
    [[nodiscard]] std::span<IRValue* const> locals() const noexcept;
    [[nodiscard]] std::span<const IRDefaultValue> default_values() const noexcept;
    [[nodiscard]] std::span<char* const> capture_names() const noexcept;
    [[nodiscard]] std::span<IRType* const> capture_types() const noexcept;
    [[nodiscard]] std::size_t metadata_capture_count() const noexcept;
    [[nodiscard]] std::span<char* const> metadata_capture_names() const noexcept;
    [[nodiscard]] std::span<IRType* const> metadata_capture_types() const noexcept;
    [[nodiscard]] IRExceptionTableView exception_table() const noexcept;
    [[nodiscard]] IRBlockView entry_block() const noexcept;
    [[nodiscard]] IRBlockView first_block() const noexcept;
    [[nodiscard]] bool is_declaration() const noexcept;
    [[nodiscard]] bool is_external() const noexcept;
    [[nodiscard]] bool is_exported() const noexcept;
    [[nodiscard]] bool is_closure() const noexcept;
    [[nodiscard]] bool is_async() const noexcept;
    [[nodiscard]] std::size_t capture_count() const noexcept;

    // Navigation: next function in module's linked list
    [[nodiscard]] IRFunctionView next() const noexcept;
};

// ===========================================================================
// IRModuleView — non-owning, read-only view of IRModule*
// ===========================================================================
class IRModuleView {
    const IRModule* ptr_ = nullptr;

   public:
    constexpr IRModuleView() noexcept = default;
    explicit constexpr IRModuleView(const IRModule* p) noexcept : ptr_(p) {}

    [[nodiscard]] explicit constexpr operator bool() const noexcept {
        return ptr_ != nullptr;
    }
    [[nodiscard]] const IRModule* raw() const noexcept {
        return ptr_;
    }

    [[nodiscard]] std::string_view name() const noexcept;
    [[nodiscard]] std::size_t function_count() const noexcept;
    [[nodiscard]] std::size_t global_count() const noexcept;
    [[nodiscard]] std::size_t string_count() const noexcept;
    [[nodiscard]] std::size_t type_count() const noexcept;
    [[nodiscard]] std::span<IRValue* const> globals() const noexcept;
    [[nodiscard]] std::span<IRValue* const> strings() const noexcept;
    [[nodiscard]] std::span<IRType* const> types() const noexcept;
    [[nodiscard]] std::span<const IRReflectionExport> reflection_exports() const noexcept;
    [[nodiscard]] std::span<IRInstruction* const> detached_instructions() const noexcept;
    [[nodiscard]] std::span<IRValue* const> owned_values() const noexcept;
    [[nodiscard]] IRFunctionView first_function() const noexcept;
    [[nodiscard]] uint32_t next_value_id() const noexcept;
    [[nodiscard]] uint32_t next_block_id() const noexcept;
};

// ===========================================================================
// IRModuleGuard — RAII owner of IRModule*  (move-only)
// ===========================================================================
class IRModuleGuard {
    IRModule* ptr_ = nullptr;

   public:
    constexpr IRModuleGuard() noexcept = default;
    explicit IRModuleGuard(IRModule* p) noexcept : ptr_(p) {}

    ~IRModuleGuard() noexcept {
        if (ptr_) {
            ir_module_destroy(ptr_);
        }
    }

    IRModuleGuard(const IRModuleGuard&) = delete;
    IRModuleGuard& operator=(const IRModuleGuard&) = delete;

    IRModuleGuard(IRModuleGuard&& o) noexcept : ptr_(o.ptr_) {
        o.ptr_ = nullptr;
    }
    IRModuleGuard& operator=(IRModuleGuard&& o) noexcept {
        if (this != &o) {
            if (ptr_)
                ir_module_destroy(ptr_);
            ptr_ = o.ptr_;
            o.ptr_ = nullptr;
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return ptr_ != nullptr;
    }
    [[nodiscard]] IRModule* raw() const noexcept {
        return ptr_;
    }
    [[nodiscard]] IRModuleView view() const noexcept {
        return IRModuleView{ptr_};
    }

    /// Release ownership without calling ir_module_destroy.
    IRModule* release() noexcept {
        auto* p = ptr_;
        ptr_ = nullptr;
        return p;
    }
};

// ===========================================================================
// Inline method implementations — require complete struct IRType/IRValue/…
// These bodies must come AFTER the struct definitions, which live in ir.h.
// Consumers that include this header must have already included "vj/ir.hpp".
// ===========================================================================

// ---------------------------------------------------------------------------
// IRTypeView
// ---------------------------------------------------------------------------
inline IRTypeKindEnum IRTypeView::kind() const noexcept {
    return static_cast<IRTypeKindEnum>(ptr_->kind);
}
inline std::string_view IRTypeView::name() const noexcept {
    return (ptr_ && ptr_->name) ? std::string_view{ptr_->name} : std::string_view{};
}
inline const Type* IRTypeView::semantic_type() const noexcept {
    return ptr_ ? ptr_->semantic_type : nullptr;
}
inline uint8_t IRTypeView::metadata_kind() const noexcept {
    return ptr_ ? ptr_->metadata_kind : 0;
}
inline uint8_t IRTypeView::metadata_visibility() const noexcept {
    return ptr_ ? ptr_->metadata_visibility : 0;
}
inline const void* IRTypeView::metadata_declaration() const noexcept {
    return ptr_ ? ptr_->metadata_declaration : nullptr;
}
inline const void* IRTypeView::metadata_owner_declaration() const noexcept {
    return ptr_ ? ptr_->metadata_owner_declaration : nullptr;
}
inline bool IRTypeView::is_void() const noexcept {
    return ptr_ && ptr_->kind == 0 /* IR_TYPE_VOID */;
}
inline bool IRTypeView::is_integer() const noexcept {
    return ptr_ && ir_typekind_is_integer(kind());
}
inline bool IRTypeView::is_float() const noexcept {
    return ptr_ && ir_typekind_is_float(kind());
}
inline bool IRTypeView::is_pointer() const noexcept {
    return ptr_ && kind() == IRTypeKindEnum::Ptr;
}
inline bool IRTypeView::is_array() const noexcept {
    return ptr_ && kind() == IRTypeKindEnum::Array;
}
inline bool IRTypeView::is_struct() const noexcept {
    return ptr_ && kind() == IRTypeKindEnum::Struct;
}
inline bool IRTypeView::is_function() const noexcept {
    return ptr_ && kind() == IRTypeKindEnum::Function;
}
inline bool IRTypeView::is_variadic() const noexcept {
    return is_function() && ptr_->function.is_variadic;
}
inline std::size_t IRTypeView::array_length() const noexcept {
    return (ptr_ && ptr_->kind == IR_TYPE_ARRAY) ? ptr_->array.length : 0;
}
inline IRTypeView IRTypeView::array_element_type() const noexcept {
    return (ptr_ && ptr_->kind == IR_TYPE_ARRAY) ? IRTypeView{ptr_->array.element_type}
                                                 : IRTypeView{};
}
inline IRTypeView IRTypeView::pointee_type() const noexcept {
    return (ptr_ && ptr_->kind == IR_TYPE_PTR) ? IRTypeView{ptr_->pointer.pointee_type}
                                               : IRTypeView{};
}
inline std::span<IRType* const> IRTypeView::struct_fields() const noexcept {
    if (!ptr_ || ptr_->kind != IR_TYPE_STRUCT || !ptr_->struct_type.field_types ||
        ptr_->struct_type.field_count == 0)
        return {};
    return {ptr_->struct_type.field_types, ptr_->struct_type.field_count};
}
inline std::span<char* const> IRTypeView::struct_field_names() const noexcept {
    if (!ptr_ || ptr_->kind != IR_TYPE_STRUCT || !ptr_->struct_type.field_names ||
        ptr_->struct_type.field_count == 0)
        return {};
    return {ptr_->struct_type.field_names, ptr_->struct_type.field_count};
}
inline std::span<IRType* const> IRTypeView::function_parameters() const noexcept {
    if (!ptr_ || ptr_->kind != IR_TYPE_FUNCTION || !ptr_->function.param_types ||
        ptr_->function.param_count == 0)
        return {};
    return {ptr_->function.param_types, ptr_->function.param_count};
}
inline IRTypeView IRTypeView::function_return_type() const noexcept {
    return (ptr_ && ptr_->kind == IR_TYPE_FUNCTION) ? IRTypeView{ptr_->function.return_type}
                                                    : IRTypeView{};
}
inline std::string_view IRTypeView::kind_sv() const noexcept {
    if (!ptr_)
        return "<null>";
    return ir_typekind_sv(kind());
}

// ---------------------------------------------------------------------------
// IRValueView
// ---------------------------------------------------------------------------
inline IRValueKindEnum IRValueView::kind() const noexcept {
    return static_cast<IRValueKindEnum>(ptr_->kind);
}
inline uint32_t IRValueView::id() const noexcept {
    return ptr_ ? ptr_->id : 0;
}
inline uint32_t IRValueView::argument_index() const noexcept {
    return (ptr_ && ptr_->kind == static_cast<int>(IRValueKindEnum::Argument))
               ? ptr_->arg.index
               : 0;
}
inline std::string_view IRValueView::name() const noexcept {
    return (ptr_ && ptr_->name) ? std::string_view{ptr_->name} : std::string_view{};
}
inline IRTypeView IRValueView::type() const noexcept {
    return ptr_ ? IRTypeView{ptr_->type} : IRTypeView{};
}
inline bool IRValueView::is_constant() const noexcept {
    return ptr_ && ptr_->kind == static_cast<int>(IRValueKindEnum::Constant);
}
inline int64_t IRValueView::constant_int() const noexcept {
    return (ptr_ && is_constant()) ? ptr_->constant.i : 0;
}
inline double IRValueView::constant_float() const noexcept {
    return (ptr_ && is_constant()) ? ptr_->constant.f : 0.0;
}
inline const void* IRValueView::constant_pointer() const noexcept {
    return (ptr_ && is_constant()) ? ptr_->constant.ptr : nullptr;
}
inline std::string_view IRValueView::constant_string() const noexcept {
    if (!ptr_ || !is_constant() || !ptr_->constant.str) return {};
    return {ptr_->constant.str, ptr_->constant.str_len};
}
inline bool IRValueView::is_string_constant() const noexcept {
    return ptr_ && is_constant() && ptr_->constant.str != nullptr;
}
inline std::size_t IRValueView::constant_string_length() const noexcept {
    return constant_string().size();
}
inline bool IRValueView::is_register() const noexcept {
    return ptr_ && ptr_->kind == static_cast<int>(IRValueKindEnum::Register);
}
inline bool IRValueView::is_undef() const noexcept {
    return ptr_ && ptr_->kind == static_cast<int>(IRValueKindEnum::Undef);
}
inline IRBlockView IRValueView::basic_block() const noexcept {
    return (ptr_ && ptr_->kind == static_cast<int>(IRValueKindEnum::BasicBlock))
               ? IRBlockView{ptr_->bb.block}
               : IRBlockView{};
}

// ---------------------------------------------------------------------------
// IRInstructionView
// ---------------------------------------------------------------------------
inline IROpcodeEnum IRInstructionView::opcode() const noexcept {
    return static_cast<IROpcodeEnum>(ptr_->opcode);
}
inline uint32_t IRInstructionView::debug_line() const noexcept {
    return ptr_ ? ptr_->debug_loc.line : 0;
}
inline IRTypeView IRInstructionView::type() const noexcept {
    return ptr_ ? IRTypeView{ptr_->type} : IRTypeView{};
}
inline IRValueView IRInstructionView::result() const noexcept {
    return ptr_ ? IRValueView{ptr_->result} : IRValueView{};
}
inline IRValueView IRInstructionView::secondary_result() const noexcept {
    return ptr_ ? IRValueView{ptr_->secondary_result} : IRValueView{};
}
inline IRValueView IRInstructionView::call_function() const noexcept {
    return ptr_ ? IRValueView{ptr_->call.function} : IRValueView{};
}
inline IRValueView IRInstructionView::interface_call_receiver() const noexcept {
    return ptr_ ? IRValueView{ptr_->interface_call.receiver} : IRValueView{};
}
inline IRValueView IRInstructionView::interface_call_interface_id() const noexcept {
    return ptr_ ? IRValueView{ptr_->interface_call.interface_id} : IRValueView{};
}
inline IRValueView IRInstructionView::interface_call_method_index() const noexcept {
    return ptr_ ? IRValueView{ptr_->interface_call.method_index} : IRValueView{};
}
inline bool IRInstructionView::interface_call_result_is_dynamic_abi() const noexcept {
    return ptr_ && ptr_->interface_call.result_is_dynamic_abi;
}
inline IRValueView IRInstructionView::branch_condition() const noexcept {
    return ptr_ ? IRValueView{ptr_->branch.condition} : IRValueView{};
}
inline IRBlockView IRInstructionView::branch_true_block() const noexcept {
    return ptr_ ? IRBlockView{ptr_->branch.true_block} : IRBlockView{};
}
inline IRBlockView IRInstructionView::branch_false_block() const noexcept {
    return ptr_ ? IRBlockView{ptr_->branch.false_block} : IRBlockView{};
}
inline std::size_t IRInstructionView::operand_count() const noexcept {
    return ptr_ ? ptr_->operand_count : 0;
}
inline std::span<IRValue* const> IRInstructionView::operands() const noexcept {
    if (!ptr_ || ptr_->operand_count == 0 || !ptr_->operands)
        return {};
    return {ptr_->operands, ptr_->operand_count};
}
inline std::span<IRValue* const> IRInstructionView::phi_values() const noexcept {
    if (!ptr_ || !ptr_->phi.values || ptr_->phi.incoming_count == 0) return {};
    return {ptr_->phi.values, ptr_->phi.incoming_count};
}
inline std::span<IRBasicBlock* const> IRInstructionView::phi_blocks() const noexcept {
    if (!ptr_ || !ptr_->phi.blocks || ptr_->phi.incoming_count == 0) return {};
    return {ptr_->phi.blocks, ptr_->phi.incoming_count};
}
inline std::span<IRValue* const> IRInstructionView::call_arguments() const noexcept {
    if (!ptr_ || !ptr_->call.args || ptr_->call.arg_count == 0) return {};
    return {ptr_->call.args, ptr_->call.arg_count};
}
inline std::span<IRValue* const> IRInstructionView::interface_call_arguments() const noexcept {
    if (!ptr_ || !ptr_->interface_call.args || ptr_->interface_call.arg_count == 0) return {};
    return {ptr_->interface_call.args, ptr_->interface_call.arg_count};
}
inline IRValueView IRInstructionView::interface_wrap_concrete() const noexcept {
    return ptr_ ? IRValueView{ptr_->interface_wrap.concrete} : IRValueView{};
}
inline IRValueView IRInstructionView::interface_wrap_interface_id() const noexcept {
    return ptr_ ? IRValueView{ptr_->interface_wrap.interface_id} : IRValueView{};
}
inline std::size_t IRInstructionView::interface_wrap_method_count() const noexcept {
    return ptr_ ? ptr_->interface_wrap.method_count : 0;
}
inline std::span<IRValue* const> IRInstructionView::interface_wrap_methods() const noexcept {
    if (!ptr_ || !ptr_->interface_wrap.methods || ptr_->interface_wrap.method_count == 0)
        return {};
    return {ptr_->interface_wrap.methods, ptr_->interface_wrap.method_count};
}
inline IRBlockView IRInstructionView::parent_block() const noexcept {
    return ptr_ ? IRBlockView{ptr_->parent} : IRBlockView{};
}
inline IRValueView IRInstructionView::operand(size_t i) const noexcept {
    if (!ptr_ || i >= ptr_->operand_count)
        return IRValueView{};
    return IRValueView{ptr_->operands[i]};
}
inline bool IRInstructionView::is_terminator() const noexcept {
    return ptr_ && ir_opcode_is_terminator(opcode());
}
inline bool IRInstructionView::has_side_effects() const noexcept {
    return ptr_ && ir_opcode_has_side_effects(opcode());
}
inline std::string_view IRInstructionView::opcode_sv() const noexcept {
    if (!ptr_)
        return "<null>";
    return ir_opcode_sv(opcode());
}
inline IRInstructionView IRInstructionView::next() const noexcept {
    return ptr_ ? IRInstructionView{ptr_->next} : IRInstructionView{};
}
inline IRInstructionView IRInstructionView::prev() const noexcept {
    return ptr_ ? IRInstructionView{ptr_->prev} : IRInstructionView{};
}

inline IRInstructionView IRValueView::definition() const noexcept {
    return (ptr_ && is_register()) ? IRInstructionView{ptr_->reg.def} : IRInstructionView{};
}

// ---------------------------------------------------------------------------
// IRBlockView
// ---------------------------------------------------------------------------
inline uint32_t IRBlockView::id() const noexcept {
    return ptr_ ? ptr_->id : 0;
}
inline std::string_view IRBlockView::name() const noexcept {
    return (ptr_ && ptr_->name) ? std::string_view{ptr_->name} : std::string_view{};
}
inline std::size_t IRBlockView::instruction_count() const noexcept {
    return ptr_ ? ptr_->inst_count : 0;
}
inline IRInstructionView IRBlockView::first_instruction() const noexcept {
    return ptr_ ? IRInstructionView{ptr_->first_inst} : IRInstructionView{};
}
inline IRInstructionView IRBlockView::last_instruction() const noexcept {
    return ptr_ ? IRInstructionView{ptr_->last_inst} : IRInstructionView{};
}
inline std::size_t IRBlockView::predecessor_count() const noexcept {
    return ptr_ ? ptr_->pred_count : 0;
}
inline std::size_t IRBlockView::successor_count() const noexcept {
    return ptr_ ? ptr_->succ_count : 0;
}
inline std::span<IRBasicBlock* const> IRBlockView::predecessors() const noexcept {
    if (!ptr_ || !ptr_->predecessors || ptr_->pred_count == 0) return {};
    return {ptr_->predecessors, ptr_->pred_count};
}
inline std::span<IRBasicBlock* const> IRBlockView::successors() const noexcept {
    if (!ptr_ || !ptr_->successors || ptr_->succ_count == 0) return {};
    return {ptr_->successors, ptr_->succ_count};
}
inline std::span<IRBasicBlock* const> IRBlockView::dominator_children() const noexcept {
    if (!ptr_ || !ptr_->dom_children || ptr_->dom_children_count == 0) return {};
    return {ptr_->dom_children, ptr_->dom_children_count};
}
inline bool IRBlockView::is_empty() const noexcept {
    return !ptr_ || ptr_->inst_count == 0;
}
inline IRBlockView IRBlockView::next() const noexcept {
    return ptr_ ? IRBlockView{ptr_->next} : IRBlockView{};
}
inline IRBlockView IRBlockView::prev() const noexcept {
    return ptr_ ? IRBlockView{ptr_->prev} : IRBlockView{};
}

// ---------------------------------------------------------------------------
// IRException*View
// ---------------------------------------------------------------------------
inline IRBlockView IRExceptionHandlerView::try_begin() const noexcept {
    return ptr_ ? IRBlockView{ptr_->try_begin} : IRBlockView{};
}
inline IRBlockView IRExceptionHandlerView::try_end() const noexcept {
    return ptr_ ? IRBlockView{ptr_->try_end} : IRBlockView{};
}
inline std::span<IRBasicBlock* const> IRExceptionHandlerView::catch_blocks() const noexcept {
    if (!ptr_ || !ptr_->catch_blocks || ptr_->catch_count == 0) return {};
    return {ptr_->catch_blocks, ptr_->catch_count};
}
inline std::span<IRType* const> IRExceptionHandlerView::catch_types() const noexcept {
    if (!ptr_ || !ptr_->catch_types || ptr_->catch_count == 0) return {};
    return {ptr_->catch_types, ptr_->catch_count};
}
inline std::span<IRBasicBlock* const> IRExceptionHandlerView::catch_body_blocks() const noexcept {
    if (!ptr_ || !ptr_->catch_body_blocks || ptr_->catch_body_count == 0) return {};
    return {ptr_->catch_body_blocks, ptr_->catch_body_count};
}
inline IRBlockView IRExceptionHandlerView::finally_block() const noexcept {
    return ptr_ ? IRBlockView{ptr_->finally_block} : IRBlockView{};
}
inline std::span<IRExceptionHandler* const> IRExceptionTableView::handlers() const noexcept {
    if (!ptr_ || !ptr_->handlers || ptr_->handler_count == 0) return {};
    return {ptr_->handlers, ptr_->handler_count};
}

// ---------------------------------------------------------------------------
// IRFunctionView
// ---------------------------------------------------------------------------
inline std::string_view IRFunctionView::name() const noexcept {
    return (ptr_ && ptr_->name) ? std::string_view{ptr_->name} : std::string_view{};
}
inline IRTypeView IRFunctionView::type() const noexcept {
    return ptr_ ? IRTypeView{ptr_->type} : IRTypeView{};
}
inline std::size_t IRFunctionView::param_count() const noexcept {
    return ptr_ ? ptr_->param_count : 0;
}
inline std::size_t IRFunctionView::block_count() const noexcept {
    return ptr_ ? ptr_->block_count : 0;
}
inline std::size_t IRFunctionView::local_count() const noexcept {
    return ptr_ ? ptr_->local_count : 0;
}
inline std::span<IRValue* const> IRFunctionView::parameters() const noexcept {
    if (!ptr_ || !ptr_->params || ptr_->param_count == 0) return {};
    return {ptr_->params, ptr_->param_count};
}
inline std::span<IRValue* const> IRFunctionView::locals() const noexcept {
    if (!ptr_ || !ptr_->locals || ptr_->local_count == 0) return {};
    return {ptr_->locals, ptr_->local_count};
}
inline std::span<const IRDefaultValue> IRFunctionView::default_values() const noexcept {
    if (!ptr_ || !ptr_->default_values || ptr_->default_value_count == 0) return {};
    return {ptr_->default_values, ptr_->default_value_count};
}
inline std::span<char* const> IRFunctionView::capture_names() const noexcept {
    if (!ptr_ || !ptr_->capture_names || ptr_->capture_count == 0) return {};
    return {ptr_->capture_names, ptr_->capture_count};
}
inline std::span<IRType* const> IRFunctionView::capture_types() const noexcept {
    if (!ptr_ || !ptr_->capture_types || ptr_->capture_count == 0) return {};
    return {ptr_->capture_types, ptr_->capture_count};
}
inline IRExceptionTableView IRFunctionView::exception_table() const noexcept {
    return ptr_ ? IRExceptionTableView{ptr_->exception_table} : IRExceptionTableView{};
}
inline IRBlockView IRFunctionView::entry_block() const noexcept {
    return ptr_ ? IRBlockView{ptr_->entry_block} : IRBlockView{};
}
inline IRBlockView IRFunctionView::first_block() const noexcept {
    return ptr_ ? IRBlockView{ptr_->first_block} : IRBlockView{};
}
inline bool IRFunctionView::is_declaration() const noexcept {
    return ptr_ && ptr_->is_declaration;
}
inline bool IRFunctionView::is_external() const noexcept {
    return ptr_ && ptr_->is_external;
}
inline bool IRFunctionView::is_exported() const noexcept {
    return ptr_ && ptr_->is_exported;
}
inline bool IRFunctionView::is_closure() const noexcept {
    return ptr_ && ptr_->is_closure;
}
inline bool IRFunctionView::is_async() const noexcept {
    return ptr_ && ptr_->is_async;
}
inline std::size_t IRFunctionView::capture_count() const noexcept {
    return ptr_ ? ptr_->capture_count : 0;
}
inline std::size_t IRFunctionView::metadata_capture_count() const noexcept {
    if (!ptr_) return 0;
    return ptr_->introspection_capture_count > 0 ? ptr_->introspection_capture_count
                                                  : ptr_->capture_count;
}
inline std::span<char* const> IRFunctionView::metadata_capture_names() const noexcept {
    auto const count = metadata_capture_count();
    if (!ptr_ || !ptr_->capture_names || count == 0) return {};
    return {ptr_->capture_names, count};
}
inline std::span<IRType* const> IRFunctionView::metadata_capture_types() const noexcept {
    auto const count = metadata_capture_count();
    if (!ptr_ || !ptr_->capture_types || count == 0) return {};
    return {ptr_->capture_types, count};
}
inline IRFunctionView IRFunctionView::next() const noexcept {
    return ptr_ ? IRFunctionView{ptr_->next} : IRFunctionView{};
}

// ---------------------------------------------------------------------------
// IRModuleView
// ---------------------------------------------------------------------------
inline std::string_view IRModuleView::name() const noexcept {
    return (ptr_ && ptr_->name) ? std::string_view{ptr_->name} : std::string_view{};
}
inline std::size_t IRModuleView::function_count() const noexcept {
    return ptr_ ? ptr_->function_count : 0;
}
inline std::size_t IRModuleView::global_count() const noexcept {
    return ptr_ ? ptr_->global_count : 0;
}
inline std::size_t IRModuleView::string_count() const noexcept {
    return ptr_ ? ptr_->string_count : 0;
}
inline std::size_t IRModuleView::type_count() const noexcept {
    return ptr_ ? ptr_->type_count : 0;
}
inline std::span<IRValue* const> IRModuleView::globals() const noexcept {
    if (!ptr_ || !ptr_->globals || ptr_->global_count == 0) return {};
    return {ptr_->globals, ptr_->global_count};
}
inline std::span<IRValue* const> IRModuleView::strings() const noexcept {
    if (!ptr_ || !ptr_->strings || ptr_->string_count == 0) return {};
    return {ptr_->strings, ptr_->string_count};
}
inline std::span<IRType* const> IRModuleView::types() const noexcept {
    if (!ptr_ || !ptr_->types || ptr_->type_count == 0) return {};
    return {ptr_->types, ptr_->type_count};
}
inline std::span<const IRReflectionExport> IRModuleView::reflection_exports() const noexcept {
    if (!ptr_ || !ptr_->reflection_exports || ptr_->reflection_export_count == 0) return {};
    return {ptr_->reflection_exports, ptr_->reflection_export_count};
}
inline std::span<IRInstruction* const> IRModuleView::detached_instructions() const noexcept {
    if (!ptr_ || !ptr_->detached_instructions || ptr_->detached_instruction_count == 0) return {};
    return {ptr_->detached_instructions, ptr_->detached_instruction_count};
}
inline std::span<IRValue* const> IRModuleView::owned_values() const noexcept {
    if (!ptr_ || !ptr_->owned_values || ptr_->owned_value_count == 0) return {};
    return {ptr_->owned_values, ptr_->owned_value_count};
}
inline IRFunctionView IRModuleView::first_function() const noexcept {
    return ptr_ ? IRFunctionView{ptr_->first_function} : IRFunctionView{};
}
inline uint32_t IRModuleView::next_value_id() const noexcept {
    return ptr_ ? ptr_->next_value_id : 0;
}
inline uint32_t IRModuleView::next_block_id() const noexcept {
    return ptr_ ? ptr_->next_block_id : 0;
}

}  // namespace vj
