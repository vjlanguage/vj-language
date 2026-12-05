#include "native_code_status.hpp"
#include "vj/component_baseline_code.hpp"
#include "vj/component_job_operations.hpp"
#include "vj/component_trace_plan.hpp"
#include "candidate_code_holder.hpp"
#include "direct_code_memory.hpp"
#include <asmjit/a64.h>
#include <algorithm>
#include <chrono>
#include <limits>
#include <new>
#include <mutex>
#include <atomic>

namespace vj::engine::cpp {
namespace {
using namespace asmjit::a64;
using Label = asmjit::Label;

// Fixed registers: x19 frame, x20 cursor, x21 control, x22 words,
// x23 initialization flags, x24 remaining budget. x9-x17 are scratch.
class ArmComponentEmitter final {
    template<class T>
    using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    NativeCodeErrorHandler native_errors_;
    Assembler a_;
    std::string& error_;
    std::shared_ptr<ComponentCandidateMemory> candidate_memory_;
    std::uint32_t function_id_ = 0;
    const bool optimizing_ = false;
    std::uint32_t cached_result_ = UINT32_MAX;
    bool cached_result_is_float_ = false;
    std::uint64_t removed_loads_ = 0;
    // Keep the native admission shape observable per function.  The counts
    // describe the emitter's checked-operation decision, not a second
    // execution path; unsupported instructions still return the exact
    // checked cursor at the handoff label below.
    std::uint32_t supported_operations_ = 0;
    std::uint32_t unsupported_operations_ = 0;
    const ComponentTracePlan* trace_ = nullptr;
    bool trace_operation_ = false;
    std::uint32_t trace_inline_instruction_ = UINT32_MAX;
    bool opcode_attempt_ = false;
    ComponentNativeImageFunction::Relocations* image_relocations_;
    DirectFunctionRange range_{};
    Label exit_, handoff_, trace_budget_handoff_, yield_, activation_, continue_, return_, await_, uninitialized_, invalid_, rejected_;
    void check(asmjit::Error status) {
        (void)native_code_error(status, "baseline encoding", error_);
    }
    void bind(Label label) { check(a_.bind(label)); }
    void jump(Label label) { check(a_.b(label)); }
    void imm(Gp reg, std::uint64_t value) {
        check(a_.movz(reg, value & 65535));
        for (unsigned shift=16; shift<64; shift+=16)
            if ((value >> shift) & 65535) check(a_.movk(reg, (value >> shift) & 65535, shift));
    }
    void imm_full(Gp reg, std::uint64_t value) {
        check(a_.movz(reg, value & 65535));
        for (unsigned shift=16; shift<64; shift+=16)
            check(a_.movk(reg, (value >> shift) & 65535, shift));
    }
    void pointer(ComponentNativeImageRelocationKind kind, std::uint32_t index,
                 std::uint32_t auxiliary, std::uintptr_t value) {
        if (image_relocations_) {
            image_relocations_->push_back({static_cast<std::uint32_t>(a_.offset()), kind,
                                           function_id_, index, auxiliary});
            constexpr std::uint8_t placeholder[16]{};
            check(a_.embed(placeholder, sizeof(placeholder)));
            return;
        }
        imm_full(x1, value);
    }
    Mem address(Gp base, std::uint64_t offset, unsigned width) {
        if (offset % width == 0 && offset / width <= 4095) return ptr(base, offset);
        imm(x17, offset); return ptr(base, x17);
    }
    bool parameter_value(const CheckedComponentProgram::FunctionLayout& layout,
                        std::uint32_t value) const {
        if (!layout.target) return false;
        return std::any_of(layout.target->parameters().begin(), layout.target->parameters().end(),
            [&](const auto& parameter) { return parameter.destination == value; });
    }
    void detach_parameter_alias(const CheckedComponentProgram::FunctionLayout& layout,
                                std::uint32_t value) {
        if (!parameter_value(layout, value)) return;
        const auto owned = a_.new_label();
        check(a_.ldr(x16, ptr(x19, offsetof(ComponentNativeFrame, borrowed_values))));
        check(a_.cbz(x16, owned));
        const auto slot = address(x16, static_cast<std::uint64_t>(value) * sizeof(std::uint64_t), 8);
        check(a_.ldr(x15, slot));
        check(a_.cbz(x15, owned));
        check(a_.str(xzr, address(x16,
            static_cast<std::uint64_t>(value) * sizeof(std::uint64_t), 8)));
        bind(owned);
    }
    void load_word(Gp reg, const CheckedComponentProgram::FunctionLayout& layout,
                   std::uint32_t value, std::uint64_t relative = 0) {
        const auto& range = layout.frame->ranges().values[value];
        if (parameter_value(layout, value)) {
            const auto owned = a_.new_label(), done = a_.new_label();
            check(a_.ldr(x16, ptr(x19, offsetof(ComponentNativeFrame, borrowed_values))));
            check(a_.cbz(x16, owned));
            check(a_.ldr(x16, address(x16, static_cast<std::uint64_t>(value) * 8, 8)));
            check(a_.cbz(x16, owned));
            check(a_.ldr(reg, address(x16, relative * 8, 8)));
            check(a_.b(done));
            bind(owned);
            check(a_.ldr(reg, address(x22, (range.offset + relative) * 8, 8)));
            bind(done);
            return;
        }
        check(a_.ldr(reg,address(x22,(range.offset+relative)*8,8)));
    }
    void store_word(Gp reg, std::uint64_t offset) { check(a_.str(reg,address(x22,offset*8,8))); }
    void require(std::uint32_t value, const CheckedComponentProgram::FunctionLayout& layout) {
        const auto initialized=a_.new_label();
        if (parameter_value(layout, value)) {
            const auto owned = a_.new_label();
            check(a_.ldr(x16, ptr(x19, offsetof(ComponentNativeFrame, borrowed_values))));
            check(a_.cbz(x16, owned));
            check(a_.ldr(x16, address(x16, static_cast<std::uint64_t>(value) * 8, 8)));
            check(a_.cbnz(x16, initialized));
            bind(owned);
        }
        check(a_.ldrb(w11,address(x23,value,1)));check(a_.cbnz(w11,initialized));
        // Callers charge the current instruction before validating its inputs.
        // A missing SSA value exits before the operation executes, so return
        // that unit to the checked scheduler with the unchanged cursor.
        if (trace_inline_instruction_ != UINT32_MAX)
            cursor(offsetof(ComponentNativeCursor,instruction),trace_inline_instruction_);
        check(a_.add(x24,x24,1));jump(uninitialized_);bind(initialized);
    }
    void mark(std::uint32_t value) { imm(x11,1); check(a_.strb(w11,address(x23,value,1))); }
    void cursor(std::size_t offset, std::uint32_t value) {
        imm(x11,value); check(a_.str(w11,ptr(x20,offset)));
    }
    void complete_opcode(std::uint32_t count=1) {
        if(trace_operation_) return;
        const auto disabled=a_.new_label();
        check(a_.ldr(w25,ptr(x21,offsetof(ComponentNativeControl,count_native_opcode_attempts))));
        check(a_.cbz(w25,disabled));
        check(a_.ldr(x25,ptr(x21,offsetof(ComponentNativeControl,trace_completed_instructions))));
        imm(x10,count);check(a_.add(x25,x25,x10));
        check(a_.str(x25,ptr(x21,offsetof(ComponentNativeControl,trace_completed_instructions))));
        bind(disabled);
    }
    void budget() {
        if (opcode_attempt_) {
            const auto disabled = a_.new_label();
            check(a_.ldr(w25, ptr(x21, offsetof(ComponentNativeControl, count_native_opcode_attempts))));
            check(a_.cbz(w25, disabled));
            check(a_.ldr(x25, ptr(x21, offsetof(ComponentNativeControl, native_opcode_attempts))));
            check(a_.add(x25, x25, 1));
            check(a_.str(x25, ptr(x21, offsetof(ComponentNativeControl, native_opcode_attempts))));
            if (trace_operation_) {
                check(a_.ldr(x25, ptr(x21, offsetof(ComponentNativeControl, trace_opcode_attempts))));
                check(a_.add(x25, x25, 1));
                check(a_.str(x25, ptr(x21, offsetof(ComponentNativeControl, trace_opcode_attempts))));
            }
            bind(disabled);
            check(a_.ldr(x25,ptr(sp,64)));
        }
        if (!trace_operation_) check(a_.cbz(x24,yield_));
        check(a_.sub(x24,x24,1));
    }
    void trace_entry(std::uint32_t suffix) {
        imm(x10,suffix);check(a_.cmp(x24,x10));
        check(a_.b_lo(trace_budget_handoff_));
        // Completion accounting is optional; pending suffix is needed only
        // when the diagnostic callback is installed.
        const auto done=a_.new_label();
        check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,trace_completed))));
        check(a_.cbz(x16,done));
        check(a_.str(x10,ptr(x21,offsetof(ComponentNativeControl,trace_suffix))));bind(done);
    }
    void trace_complete() {
        const auto done=a_.new_label();
        check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,trace_completed))));
        check(a_.cbz(x16,done));
        check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
        check(a_.ldr(x1,ptr(x21,offsetof(ComponentNativeControl,trace_suffix))));
        check(a_.mov(x10, x1));
        check(a_.ldr(x11,ptr(x21,offsetof(ComponentNativeControl,trace_completed_instructions))));
        check(a_.add(x11, x11, x10));
        check(a_.str(x11,ptr(x21,offsetof(ComponentNativeControl,trace_completed_instructions))));
        check(a_.ldr(x11,ptr(x21,offsetof(ComponentNativeControl,trace_region_completed_instructions))));
        check(a_.add(x11,x11,x10));
        check(a_.str(x11,ptr(x21,offsetof(ComponentNativeControl,trace_region_completed_instructions))));
        check(a_.blr(x16));bind(done);cached_result_=UINT32_MAX;cached_result_is_float_=false;
    }
    const ComponentTracePlan::Region* trace_region(std::uint32_t block, std::uint32_t instruction) const noexcept {
        if (!trace_) return nullptr;
        for (const auto& region : trace_->regions()) {
            if (region.block_id == block && instruction >= region.first_instruction &&
                instruction - region.first_instruction < region.instruction_count)
                return &region;
        }
        return nullptr;
    }
    static bool trace_inline_scalar(const VjCppScalarCfgInstruction& op,
                                    const ComponentOperationPlan& operation) {
        if (operation.kind() != ComponentOperationPlan::Kind::Boundary) return false;
        switch (op.opcode) {
        case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
        case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_ADD_INT:
        case VJ_CPP_OPCODE_SUBTRACT_INT: case VJ_CPP_OPCODE_MULTIPLY_INT:
        case VJ_CPP_OPCODE_LESS_THAN_INT: case VJ_CPP_OPCODE_EQUAL_INT:
        case VJ_CPP_OPCODE_EQUAL_BOOL: case VJ_CPP_OPCODE_NEGATE_INT:
        case VJ_CPP_OPCODE_NOT_BOOL: case VJ_CPP_OPCODE_ADD_FLOAT:
        case VJ_CPP_OPCODE_SUBTRACT_FLOAT: case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
        case VJ_CPP_OPCODE_DIVIDE_FLOAT: case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
        case VJ_CPP_OPCODE_EQUAL_FLOAT: case VJ_CPP_OPCODE_NEGATE_FLOAT:
        case VJ_CPP_OPCODE_INT_TO_FLOAT:
            return true;
        default:
            return false;
        }
    }
    void handoff_reason(ComponentNativeHandoffReason reason) {
        imm(x9,static_cast<std::uint32_t>(reason));
        check(a_.str(w9,ptr(x21,offsetof(ComponentNativeControl,reserved))));
    }
    void observe_backedge(std::uint32_t source, std::uint32_t target) {
        // The checked owner revalidates backedges, records advisory trace
        // feedback, and explicitly reports whether a host wake is pending.
        const auto done = a_.new_label();
        check(a_.mov(w0, wzr));
        check(a_.ldr(x16, ptr(x19, offsetof(ComponentNativeFrame, observe_backedge))));
        check(a_.cbz(x16, done));
        check(a_.ldr(x0, ptr(x19, offsetof(ComponentNativeFrame, helper_context))));
        imm(x1, source); imm(x2, target); check(a_.blr(x16));
        check(a_.cbz(w0, done));
        // The terminator budget was charged before its target was selected.
        // Yielding before cursor publication must leave that unit available
        // for the checked resume to execute the branch exactly once.
        check(a_.add(x24, x24, 1));
        jump(yield_);
        bind(done);
    }
    void cfi(DirectCfiKind kind,unsigned reg,int offset) {
        range_.cfi.push_back({static_cast<std::uint32_t>(a_.offset()-range_.offset),kind,reg,offset});
    }
    void prologue() {
        check(a_.stp(x29,x30,ptr_pre(sp,-80)));
        cfi(DirectCfiKind::DefineCfa,31,80);
        cfi(DirectCfiKind::RegisterOffset,29,-80); cfi(DirectCfiKind::RegisterOffset,30,-72);
        check(a_.mov(x29,sp)); cfi(DirectCfiKind::DefineCfa,29,80);
        check(a_.stp(x19,x20,ptr(sp,16)));
        cfi(DirectCfiKind::RegisterOffset,19,-64); cfi(DirectCfiKind::RegisterOffset,20,-56);
        check(a_.stp(x21,x22,ptr(sp,32)));
        cfi(DirectCfiKind::RegisterOffset,21,-48); cfi(DirectCfiKind::RegisterOffset,22,-40);
        check(a_.stp(x23,x24,ptr(sp,48)));
        cfi(DirectCfiKind::RegisterOffset,23,-32); cfi(DirectCfiKind::RegisterOffset,24,-24);
        check(a_.str(x25,ptr(sp,64)));
        cfi(DirectCfiKind::RegisterOffset,25,-16);
        check(a_.mov(x19,x0)); check(a_.mov(x20,x1)); check(a_.mov(x21,x2));
        check(a_.ldr(x22,ptr(x19,offsetof(ComponentNativeFrame,words))));
        check(a_.ldr(x23,ptr(x19,offsetof(ComponentNativeFrame,initialized))));
        check(a_.ldr(x24,ptr(x21,offsetof(ComponentNativeControl,remaining))));
        check(a_.str(wzr,ptr(x21,offsetof(ComponentNativeControl,reserved))));
    }
    void epilogue() {
        check(a_.str(x24,ptr(x21,offsetof(ComponentNativeControl,remaining))));
        check(a_.ldr(x25,ptr(sp,64)));
        check(a_.ldp(x19,x20,ptr(sp,16)));
        cfi(DirectCfiKind::RestoreRegister,19,0); cfi(DirectCfiKind::RestoreRegister,20,0);
        check(a_.ldp(x21,x22,ptr(sp,32)));
        cfi(DirectCfiKind::RestoreRegister,21,0); cfi(DirectCfiKind::RestoreRegister,22,0);
        check(a_.ldp(x23,x24,ptr(sp,48)));
        cfi(DirectCfiKind::RestoreRegister,23,0); cfi(DirectCfiKind::RestoreRegister,24,0);
        check(a_.ldp(x29,x30,ptr_post(sp,80)));
        cfi(DirectCfiKind::DefineCfa,31,0);
        cfi(DirectCfiKind::RestoreRegister,29,0); cfi(DirectCfiKind::RestoreRegister,30,0);
        check(a_.ret(x30));
    }
    void finish(Label label,ComponentNativeExit reason) {
        bind(label); imm(x9,static_cast<std::uint32_t>(reason));
        check(a_.str(w9,ptr(x21,offsetof(ComponentNativeControl,exit)))); jump(exit_);
    }
    void table_jump(Label table,Gp index) {
        check(a_.adr(x10,table)); check(a_.lsl(x11,index,2));
        check(a_.ldrsw(x11,ptr(x10,x11))); check(a_.add(x10,x10,x11)); check(a_.br(x10));
    }
    bool copy(const CheckedComponentProgram::FunctionLayout& layout,std::uint32_t to,std::uint32_t from) {
        const auto& values=layout.frame->ranges().values;
        if(to>=values.size() || from>=values.size() || values[to].shape!=values[from].shape) {
            error_="component baseline copy differs from admitted shape";return false;
        }
        require(from,layout);
        const auto count=layout.frame->owner()->layouts()[values[to].shape].words;
        // Canonical ranges are either identical or disjoint. No boxed mirror.
        if(to!=from) for(std::uint64_t i=0;i<count;++i){
            load_word(x9,layout,from,i);
            if (i == 0) detach_parameter_alias(layout, to);
            store_word(x9,values[to].offset+i);
        }
        mark(to);return true;
    }
    bool float_scalar(const CheckedComponentProgram::FunctionLayout& layout,
                     std::uint32_t id, Vec reg, std::uint32_t cached_input,
                     bool cached_input_is_float, bool cached_value_in_d1 = false) {
        const auto& values = layout.frame->ranges().values;
        if (id >= values.size() || layout.frame->owner()->layouts()[values[id].shape].words != 1) {
            error_ = "component baseline float differs from admitted shape";
            return false;
        }
        require(id,layout);
        if (optimizing_ && cached_input_is_float && id == cached_input) {
            // The sequential edge or resume label reconstructed this exact
            // immutable SSA value in d0. Preserve it in d1 before loading the
            // other operand when the cached value is the right-hand input.
            if (reg == d1 && !cached_value_in_d1) check(a_.fmov(d1, d0));
            ++removed_loads_;
            return true;
        }
        if (parameter_value(layout,id)) {
            load_word(x9,layout,id);
            check(a_.fmov(reg,x9));
        } else {
            check(a_.ldr(reg, address(x22, values[id].offset * 8, 8)));
        }
        return true;
    }
    bool float_producer(const CheckedComponentProgram::FunctionLayout& layout,
                        std::uint32_t id, Vec reg) {
        const auto& values = layout.frame->ranges().values;
        if (id >= values.size()) {
            error_ = "component baseline float producer has no destination";
            return false;
        }
        const auto& shape = layout.frame->owner()->layouts()[values[id].shape];
        if (shape.kind != ValueLayoutKind::Scalar || shape.words != 1) {
            error_ = "component baseline float producer is not scalar";
            return false;
        }
        check(a_.str(reg, address(x22, values[id].offset * 8, 8)));
        mark(id);
        if (optimizing_) {
            cached_result_ = id;
            cached_result_is_float_ = true;
        }
        return true;
    }
    void reference(std::uint32_t result,std::uint64_t word) {
        check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
        imm(x1,result);imm(x2,word);
        check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,publish_reference))));
        check(a_.blr(x16));check(a_.cbnz(w0,rejected_));
    }
    void synchronous_batch(const ComponentOperationTable& operations,std::uint32_t first,std::uint32_t count) {
        // A batch is admitted only when the complete run fits the current
        // quantum.  Otherwise the cursor is handed back without consuming
        // budget and the checked C++ loop resumes at the same instruction.
        check(a_.cbz(x24,yield_));
        imm(x10,count);check(a_.cmp(x24,x10));handoff_reason(ComponentNativeHandoffReason::Budget);check(a_.b_lo(handoff_));
        const auto no_profile = a_.new_label();
        check(a_.ldr(w25, ptr(x21, offsetof(ComponentNativeControl, count_native_opcode_attempts))));
        check(a_.cbz(w25, no_profile));
        check(a_.ldr(x25, ptr(x21, offsetof(ComponentNativeControl, native_opcode_attempts))));
        check(a_.add(x25, x25, x10));
        check(a_.str(x25, ptr(x21, offsetof(ComponentNativeControl, native_opcode_attempts))));
        bind(no_profile);
        check(a_.ldr(x25,ptr(sp,64)));
        check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
        pointer(ComponentNativeImageRelocationKind::OperationBatch, first, count,
                reinterpret_cast<std::uintptr_t>(operations.data()+first));
        imm(x2,count);
        check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,synchronous_operation_batch))));
        const auto missing=a_.new_label();
        check(a_.cbz(x16,missing));
        check(a_.blr(x16));
        const auto handed_off=a_.new_label();
        imm(x9,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));
        check(a_.cmp(w0,w9));check(a_.b_eq(handed_off));check(a_.cbnz(w0,rejected_));
        // The callback owns x9-x17 under the native ABI. Reload the constant
        // after the call before debiting the caller's quantum.
        imm(x10,count);
        check(a_.sub(x24,x24,x10));
        const auto completed=a_.new_label();
        jump(completed);
        bind(handed_off);
        handoff_reason(ComponentNativeHandoffReason::Operation);jump(handoff_);
        bind(missing);
        handoff_reason(ComponentNativeHandoffReason::OperationHelperMissing);jump(handoff_);
        bind(completed);
    }
    void phi(const CheckedComponentProgram::BlockPlan& plan, std::uint32_t block_id) {
        if(plan.incoming.empty())return;
        // Block entry and its first instruction consume one combined unit.
        budget();check(a_.ldr(w9,ptr(x20,offsetof(ComponentNativeCursor,predecessor))));
        const auto done=a_.new_label(),handed_off=a_.new_label(),after_handoff=a_.new_label();
        for(const auto& [predecessor,transfers]:plan.incoming){
            const auto next=a_.new_label();imm(x10,predecessor);check(a_.cmp(w9,w10));check(a_.b_ne(next));
            check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
            pointer(ComponentNativeImageRelocationKind::Transfer, predecessor, block_id,
                    reinterpret_cast<std::uintptr_t>(transfers.data()));
            imm(x2,transfers.size());
            check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,parallel_transfer))));
            check(a_.blr(x16));check(a_.cbz(w0,done));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));
            check(a_.cmp(w0,w10));check(a_.b_eq(handed_off));jump(rejected_);bind(next);
        }
        jump(invalid_);bind(done);jump(after_handoff);
        bind(handed_off);
        check(a_.add(x24,x24,1));
        handoff_reason(ComponentNativeHandoffReason::Capacity);jump(handoff_);
        bind(after_handoff);
    }
    bool operation(const VjCppScalarCfgInstruction& op,const CheckedFunctionTables& body,
        const CheckedComponentProgram::FunctionLayout& layout, bool terminal_return = false) {
        const auto cached_input = optimizing_ ? cached_result_ : UINT32_MAX;
        const bool cached_input_is_float = optimizing_ && cached_result_is_float_;
        cached_result_ = UINT32_MAX;
        cached_result_is_float_ = false;
        bool cached_right = false;
        const auto& values=layout.frame->ranges().values;
        auto scalar=[&](std::uint32_t id,Gp reg){
            if(id>=values.size() || layout.frame->owner()->layouts()[values[id].shape].words!=1){
                error_="component baseline scalar differs from admitted shape";return;
            }
            require(id,layout);
            if ((reg == x9 && id == cached_input) || (reg == x10 && cached_right))
                ++removed_loads_;
            else load_word(reg,layout,id);
        };
        auto producer=[&](){
            if(op.result>=values.size()) {error_="component baseline producer has no destination";return;}
            const auto& shape=layout.frame->owner()->layouts()[values[op.result].shape];
            if(shape.kind!=ValueLayoutKind::Scalar || shape.words!=1){error_="component baseline producer is not scalar";return;}
            store_word(x9,values[op.result].offset);mark(op.result);
            if (optimizing_) {
                cached_result_ = op.result;
                cached_result_is_float_ = false;
            }
        };
        const auto operation_index = static_cast<std::uint32_t>(&op-body.instructions.data());
        const auto& operation=layout.operations[operation_index];
        const auto operation_plan_index = static_cast<std::uint32_t>(&operation-layout.operations.data());
        if(operation.kind()==ComponentOperationPlan::Kind::RecordRead){
            const auto operands=operation.operands();
            if(operands.size()!=2){error_="native record projection lacks its admitted operands";return false;}
            const auto source=operands[0].value,index=operands[1].value;
            const auto& shapes=*layout.frame->owner();
            const auto& type=shapes.graph().nodes()[operation.aggregate_shape()];
            const auto& record=shapes.layouts()[operation.aggregate_shape()];
            if(record.kind!=ValueLayoutKind::Record || index>=values.size() ||
                shapes.layouts()[values[index].shape].words!=1){
                error_="native record projection differs from its admitted layout";return false;
            }
            budget();require(source,layout);require(index,layout);load_word(x9,layout,index);
            const auto deferred=a_.new_label(),done=a_.new_label(),table=a_.new_label();
            imm(x10,type.children.size());check(a_.cmp(x9,x10));check(a_.b_hs(deferred));
            CandidateVector<Label> children(type.children.size(),
                ComponentCandidateAllocator<Label>{candidate_memory_});
            for(auto& label:children)label=a_.new_label();
            table_jump(table,x9);
            for(std::size_t child=0;child<children.size();++child){
                bind(children[child]);
                if(shapes.graph().identity(type.children[child])!=shapes.graph().identity(values[operation.result()].shape)){
                    jump(deferred);continue;
                }
                const auto from=values[source].offset+record.child_offsets[child];
                const auto to=values[operation.result()].offset;
                const auto words=shapes.layouts()[type.children[child]].words;
                // The admitted initialized source is rooted throughout this
                // noncollecting invocation. Commit is overlap-safe and complete.
                for(std::uint64_t word=0;word<words;++word){
                    const auto at=to>from && to<from+words?words-word-1:word;
                    load_word(x9,layout,source,record.child_offsets[child]+at);store_word(x9,to+at);
                }
                mark(operation.result());jump(done);
            }
            bind(deferred);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::RecordProjection);jump(handoff_);
            check(a_.align(asmjit::AlignMode::kData,4));bind(table);
            for(auto child:children)check(a_.embed_label_delta(child,table,4));
            bind(done);return true;
        }
        if (operation.kind() == ComponentOperationPlan::Kind::ArrayRead ||
            operation.kind() == ComponentOperationPlan::Kind::ArrayLength) {
            // Array projections and length are typed, noncollecting kernels.
            // Keep them in the native tier through the same operation owner
            // used by host kernels instead of manufacturing a checked frame
            // for every element access.
            budget();
            check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
            pointer(ComponentNativeImageRelocationKind::Operation, operation_plan_index, 0,
                    reinterpret_cast<std::uintptr_t>(&operation));
            check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,synchronous_operation))));
            const auto missing=a_.new_label();
            check(a_.cbz(x16,missing));
            check(a_.blr(x16));
            const auto completed=a_.new_label();
            check(a_.cbz(w0,completed));
            imm(x9,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));
            check(a_.cmp(w0,w9));
            check(a_.b_ne(rejected_));
            check(a_.add(x24,x24,1));
            handoff_reason(ComponentNativeHandoffReason::Operation);jump(handoff_);
            bind(missing);
            check(a_.add(x24,x24,1));
            handoff_reason(ComponentNativeHandoffReason::OperationHelperMissing);jump(handoff_);
            bind(completed);return true;
        }
        if (op.opcode == VJ_CPP_OPCODE_CALL_DIRECT) {
            // Caller and callee share one checked-work budget on every exit.
            budget();
            check(a_.str(x24,ptr(x21,offsetof(ComponentNativeControl,remaining))));
            check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
            imm(x1,static_cast<std::uint32_t>(&op-body.instructions.data()));
            imm(x2,op.target_function);
            check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,direct_call))));
            const auto handoff=a_.new_label(),missing=a_.new_label(),completed=a_.new_label(),activation=a_.new_label(),call_activation=a_.new_label();
            check(a_.cbz(x16,missing));
            check(a_.blr(x16));
            check(a_.ldr(x24,ptr(x21,offsetof(ComponentNativeControl,remaining))));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Success));
            check(a_.cmp(w0,w10));check(a_.b_eq(completed));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));
            check(a_.cmp(w0,w10));check(a_.b_eq(handoff));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Activation));
            check(a_.cmp(w0,w10));check(a_.b_eq(activation));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::CallActivation));
            check(a_.cmp(w0,w10));check(a_.b_eq(call_activation));
            jump(rejected_);
            bind(missing);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::OperationHelperMissing);jump(handoff_);
            bind(handoff);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::DirectCall);jump(handoff_);
            bind(activation);complete_opcode();jump(activation_);
            bind(call_activation);complete_opcode();jump(continue_);
            bind(completed);
            if (terminal_return) {
                // Publish the checked continuation before taking the terminal
                // native return. A resumed callee must not re-enter the same
                // direct-call instruction after this boundary.
                cursor(offsetof(ComponentNativeCursor, instruction), operation_index + 1);
                complete_opcode();
                jump(return_);
            }
            return true;
        }
        if (op.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) {
            // Resolve the authenticated callable through the current activation
            // instead of unconditionally returning to the checked scheduler.
            // The callback may still reject async or effectful targets; those
            // remain genuine suspension boundaries.
            budget();
            check(a_.str(x24,ptr(x21,offsetof(ComponentNativeControl,remaining))));
            check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
            imm(x1,static_cast<std::uint32_t>(&op-body.instructions.data()));
            check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,indirect_call))));
            const auto handoff=a_.new_label(),missing=a_.new_label(),completed=a_.new_label(),activation=a_.new_label(),call_activation=a_.new_label();
            check(a_.cbz(x16,missing));
            check(a_.blr(x16));
            check(a_.ldr(x24,ptr(x21,offsetof(ComponentNativeControl,remaining))));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Success));
            check(a_.cmp(w0,w10));check(a_.b_eq(completed));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));
            check(a_.cmp(w0,w10));check(a_.b_eq(handoff));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Activation));
            check(a_.cmp(w0,w10));check(a_.b_eq(activation));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::CallActivation));
            check(a_.cmp(w0,w10));check(a_.b_eq(call_activation));
            jump(rejected_);
            bind(missing);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::OperationHelperMissing);jump(handoff_);
            bind(handoff);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::IndirectCall);jump(handoff_);
            bind(activation);complete_opcode();jump(activation_);
            bind(call_activation);complete_opcode();jump(continue_);
            bind(completed);return true;
        }
        if (op.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
            // Closure publication stays in the current frame while its
            // admitted roots are live. Closure invocation remains a managed
            // frame boundary because it needs captured execution state.
            budget();
            check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
            imm(x1,operation_index);
            check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,closure_operation))));
            const auto handoff=a_.new_label(),missing=a_.new_label(),completed=a_.new_label();
            check(a_.cbz(x16,missing));
            check(a_.str(x24,ptr(x21,offsetof(ComponentNativeControl,remaining))));
            check(a_.blr(x16));
            check(a_.ldr(x24,ptr(x21,offsetof(ComponentNativeControl,remaining))));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Success));
            check(a_.cmp(w0,w10));check(a_.b_eq(completed));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));
            check(a_.cmp(w0,w10));check(a_.b_eq(handoff));
            jump(rejected_);
            bind(missing);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::OperationHelperMissing);jump(handoff_);
            bind(handoff);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::ClosureDeferred);jump(handoff_);
            bind(completed);return true;
        }
        if (op.opcode == VJ_CPP_OPCODE_LOAD_GLOBAL || op.opcode == VJ_CPP_OPCODE_STORE_GLOBAL) {
            // Module slots are persistent typed storage. Their access is
            // synchronous and non-suspending, so keep it in the current
            // native continuation instead of handing the whole segment back
            // to the checked interpreter.
            budget();
            check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
            imm(x1,operation_index);
            check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,global_operation))));
            const auto handoff=a_.new_label(),missing=a_.new_label(),completed=a_.new_label();
            check(a_.cbz(x16,missing));
            check(a_.blr(x16));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Success));
            check(a_.cmp(w0,w10));check(a_.b_eq(completed));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));
            check(a_.cmp(w0,w10));check(a_.b_eq(handoff));
            jump(rejected_);
            bind(missing);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::OperationHelperMissing);jump(handoff_);
            bind(handoff);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::GlobalDeferred);jump(handoff_);
            bind(completed);return true;
        }
        if(op.opcode==VJ_CPP_OPCODE_CALL_HOST &&
            operation.kind()!=ComponentOperationPlan::Kind::Boundary){
            // Checked language-runtime kernels (including variants and
            // optionals) stay under the operation owner. Only actual host
            // boundaries use the host-effect callback below; the operation
            // owner retains checked publication, root, and capacity rules.
            budget();
            check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
            pointer(ComponentNativeImageRelocationKind::Operation, operation_plan_index, 0,
                    reinterpret_cast<std::uintptr_t>(&operation));
            check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,synchronous_operation))));
            const auto handoff=a_.new_label(),missing=a_.new_label(),completed=a_.new_label();
            check(a_.cbz(x16,missing));
            check(a_.blr(x16));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Success));
            check(a_.cmp(w0,w10));check(a_.b_eq(completed));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));
            check(a_.cmp(w0,w10));check(a_.b_eq(handoff));
            jump(rejected_);
            bind(missing);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::OperationHelperMissing);jump(handoff_);
            bind(handoff);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::Capacity);jump(handoff_);
            bind(completed);return true;
        }
        if(op.opcode==VJ_CPP_OPCODE_CALL_HOST){
            // A checked Boundary plan represents a real host effect. Keep
            // its effect/cancellation contract on the dedicated callback.
            budget();
            check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
            pointer(ComponentNativeImageRelocationKind::Operation, operation_plan_index, 0,
                    reinterpret_cast<std::uintptr_t>(&operation));
            check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,host_operation))));
            const auto handoff=a_.new_label(),missing=a_.new_label(),completed=a_.new_label();
            check(a_.cbz(x16,missing));
            check(a_.blr(x16));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Success));
            check(a_.cmp(w0,w10));check(a_.b_eq(completed));
            imm(x10,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));
            check(a_.cmp(w0,w10));check(a_.b_eq(handoff));
            jump(rejected_);
            bind(missing);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::HostHelperMissing);jump(handoff_);
            bind(handoff);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::HostDeferred);jump(handoff_);
            bind(completed);return true;
        }
        if(operation.nonallocating() || ComponentJobOperations::requires_allocation(operation) ||
            (operation.kind()==ComponentOperationPlan::Kind::String &&
             ComponentStringContract::baseline_safe(operation.string_identity()))){
            budget();check(a_.ldr(x0,ptr(x19,offsetof(ComponentNativeFrame,helper_context))));
            pointer(ComponentNativeImageRelocationKind::Operation, operation_plan_index, 0,
                    reinterpret_cast<std::uintptr_t>(&operation));
            check(a_.ldr(x16,ptr(x19,offsetof(ComponentNativeFrame,synchronous_operation))));
            const auto missing=a_.new_label();
            check(a_.cbz(x16,missing));
            check(a_.blr(x16));
            const auto completed=a_.new_label();check(a_.cbz(w0,completed));
            imm(x9,static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff));check(a_.cmp(w0,w9));
            check(a_.b_ne(rejected_));check(a_.add(x24,x24,1));
            handoff_reason(operation.requires_allocation() ? ComponentNativeHandoffReason::Capacity :
                ComponentNativeHandoffReason::Operation);jump(handoff_);
            bind(missing);check(a_.add(x24,x24,1));handoff_reason(ComponentNativeHandoffReason::OperationHelperMissing);jump(handoff_);
            bind(completed);return true;
        }
        switch(op.opcode){
        case VJ_CPP_OPCODE_BOOL_CONSTANT:case VJ_CPP_OPCODE_INT_CONSTANT:case VJ_CPP_OPCODE_FLOAT_CONSTANT:
            budget();imm(x9,std::bit_cast<std::uint64_t>(op.immediate));
            if (optimizing_ && op.opcode == VJ_CPP_OPCODE_FLOAT_CONSTANT) {
                check(a_.fmov(d0, x9));
                return float_producer(layout, op.result, d0);
            }
            producer();
            return true;
        case VJ_CPP_OPCODE_FUNCTION_ID:
            budget();reference(op.result,std::bit_cast<std::uint64_t>(op.immediate));return true;
        case VJ_CPP_OPCODE_LOAD_LOCAL:case VJ_CPP_OPCODE_STORE_LOCAL:
            if(layout.shared_locals[op.local_slot])return false;
            budget();return copy(layout,op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL?op.result:layout.local_base+op.local_slot,
                op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL?layout.local_base+op.local_slot:op.left);
        case VJ_CPP_OPCODE_RECORD_PRIMITIVE:case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
            if(op.immediate!=4)return false;
            if (operation.operands().size() != 1) return false;
            budget();return copy(layout,op.result,operation.operands().front().value);
        case VJ_CPP_OPCODE_ADD_INT:case VJ_CPP_OPCODE_SUBTRACT_INT:case VJ_CPP_OPCODE_MULTIPLY_INT:
        case VJ_CPP_OPCODE_LESS_THAN_INT:case VJ_CPP_OPCODE_EQUAL_INT:case VJ_CPP_OPCODE_EQUAL_BOOL:
            budget();
            if (op.right == cached_input && cached_input != UINT32_MAX) {
                check(a_.mov(x10,x9)); cached_right = true;
            }
            scalar(op.left,x9);scalar(op.right,x10);
            if(op.opcode==VJ_CPP_OPCODE_ADD_INT)check(a_.add(x9,x9,x10));
            else if(op.opcode==VJ_CPP_OPCODE_SUBTRACT_INT)check(a_.sub(x9,x9,x10));
            else if(op.opcode==VJ_CPP_OPCODE_MULTIPLY_INT)check(a_.mul(x9,x9,x10));
            else {check(a_.cmp(x9,x10));check(a_.cset(x9,static_cast<unsigned>(op.opcode==VJ_CPP_OPCODE_LESS_THAN_INT?asmjit::arm::CondCode::kLT:asmjit::arm::CondCode::kEQ)));}
            producer();return true;
        case VJ_CPP_OPCODE_ADD_FLOAT:
        case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
        case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
        case VJ_CPP_OPCODE_DIVIDE_FLOAT:
            budget();
            {
                const bool cached_float = optimizing_ && cached_input_is_float;
                const bool cached_right_only = cached_float && op.right == cached_input &&
                    op.left != cached_input;
                if (cached_right_only) check(a_.fmov(d1, d0));
                if (!float_scalar(layout, op.left, d0, cached_input, cached_float) ||
                    !float_scalar(layout, op.right, d1, cached_input, cached_float,
                                  cached_right_only)) return false;
            }
            if (op.opcode == VJ_CPP_OPCODE_ADD_FLOAT) check(a_.fadd(d0, d0, d1));
            else if (op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT) check(a_.fsub(d0, d0, d1));
            else if (op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT) check(a_.fmul(d0, d0, d1));
            else check(a_.fdiv(d0, d0, d1));
            return float_producer(layout, op.result, d0);
        case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
        case VJ_CPP_OPCODE_EQUAL_FLOAT:
            budget();
            {
                const bool cached_float = optimizing_ && cached_input_is_float;
                const bool cached_right_only = cached_float && op.right == cached_input &&
                    op.left != cached_input;
                if (cached_right_only) check(a_.fmov(d1, d0));
                if (!float_scalar(layout, op.left, d0, cached_input, cached_float) ||
                    !float_scalar(layout, op.right, d1, cached_input, cached_float,
                                  cached_right_only)) return false;
            }
            check(a_.fcmp(d0, d1));
            check(a_.cset(x9, static_cast<unsigned>(op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT ?
                asmjit::arm::CondCode::kLT : asmjit::arm::CondCode::kEQ)));
            // AArch64's EQ/LT flags also match unordered comparisons; VJ's
            // checked float comparisons are ordered and therefore false for NaN.
            check(a_.cset(x10, static_cast<unsigned>(asmjit::arm::CondCode::kVC)));
            check(a_.and_(x9, x9, x10));
            producer();
            return true;
        case VJ_CPP_OPCODE_NEGATE_INT:case VJ_CPP_OPCODE_NOT_BOOL:
            budget();scalar(op.left,x9);
            if(op.opcode==VJ_CPP_OPCODE_NEGATE_INT)check(a_.neg(x9,x9));
            else {check(a_.cmp(x9,0));check(a_.cset(x9,static_cast<unsigned>(asmjit::arm::CondCode::kEQ)));}
            producer();return true;
        case VJ_CPP_OPCODE_NEGATE_FLOAT:
            budget();
            if (!float_scalar(layout, op.left, d0, cached_input,
                              optimizing_ && cached_input_is_float)) return false;
            check(a_.fneg(d0, d0));
            return float_producer(layout, op.result, d0);
        case VJ_CPP_OPCODE_INT_TO_FLOAT:
            if (op.result >= values.size() ||
                layout.frame->owner()->layouts()[values[op.result].shape].kind != ValueLayoutKind::Scalar ||
                layout.frame->owner()->layouts()[values[op.result].shape].words != 1) {
                error_ = "component baseline int-to-float producer is not scalar";
                return false;
            }
            budget();
            scalar(op.left, x9);
            check(a_.scvtf(d0, x9));
            return float_producer(layout, op.result, d0);
        default:return false;
        }
    }
public:
    ArmComponentEmitter(asmjit::CodeHolder& code,std::string& error,std::uint32_t function_id,
        bool optimizing = false, const ComponentTracePlan* trace = nullptr,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {},
        ComponentNativeImageFunction::Relocations* image_relocations = nullptr)
        :native_errors_(error,"baseline encoding"),a_(),error_(error),
         candidate_memory_(std::move(candidate_memory)),
         function_id_(function_id),optimizing_(optimizing),trace_(trace),
         image_relocations_(image_relocations),
         range_(0,0,candidate_memory_){
        a_.set_error_handler(&native_errors_);
        check(code.attach(&a_));
    }
    std::uint64_t removed_loads() const noexcept { return removed_loads_; }
    std::string eligibility() const {
        return "cursor.supported" + std::to_string(supported_operations_) +
            ".handoff" + std::to_string(unsupported_operations_);
    }
    DirectFunctionRange emit(const CheckedFunctionTables& body,const CheckedComponentProgram::FunctionLayout& layout){
        range_.offset=a_.offset();
        range_.size=0;
        range_.cfi.clear();
        exit_=a_.new_label();handoff_=a_.new_label();trace_budget_handoff_=a_.new_label();yield_=a_.new_label();activation_=a_.new_label();continue_=a_.new_label();return_=a_.new_label();await_=a_.new_label();uninitialized_=a_.new_label();invalid_=a_.new_label();rejected_=a_.new_label();
        CandidateVector<Label> entries(body.blocks.size(), ComponentCandidateAllocator<Label>{candidate_memory_});
        CandidateVector<Label> resumes(body.blocks.size(), ComponentCandidateAllocator<Label>{candidate_memory_});
        for(auto& label:entries)label=a_.new_label();for(auto& label:resumes)label=a_.new_label();
        const auto block_table=a_.new_label();
        prologue();check(a_.cbz(x24,yield_));
        check(a_.ldr(w9,ptr(x20,offsetof(ComponentNativeCursor,block))));imm(x10,entries.size());check(a_.cmp(x9,x10));check(a_.b_hs(invalid_));
        table_jump(block_table,x9);
        const auto restore_cached_result = [&]() {
            if (cached_result_ == UINT32_MAX) return;
            const auto& values = layout.frame->ranges().values;
            if (cached_result_ >= values.size()) {
                error_ = "optimizing continuation cache is outside the checked frame";
                return;
            }
            if (cached_result_is_float_)
                check(a_.ldr(d0, address(x22, values[cached_result_].offset * 8, 8)));
            else
                load_word(x9, layout, cached_result_);
        };
        for(std::size_t b=0;b<body.blocks.size();++b){
            const auto& block=body.blocks[b];const auto& plan=layout.blocks[b];
            const auto& term=block.terminator;
            CandidateVector<Label> instructions(block.instruction_count+1,
                ComponentCandidateAllocator<Label>{candidate_memory_});
            for(auto& label:instructions)label=a_.new_label();
            CandidateVector<Label> fast_instructions{ComponentCandidateAllocator<Label>{candidate_memory_}};
            if (optimizing_) {
                fast_instructions.resize(instructions.size());
                for (auto& label : fast_instructions) label = a_.new_label();
            }
            cached_result_ = UINT32_MAX;
            cached_result_is_float_ = false;
            const auto table=a_.new_label();const auto entered=a_.new_label();
            bind(resumes[block.id]);check(a_.ldr(w9,ptr(x20,offsetof(ComponentNativeCursor,entered))));check(a_.cbnz(w9,entered));
            bind(entries[block.id]);check(a_.cbz(x24,yield_));phi(plan, block.id);
            cursor(offsetof(ComponentNativeCursor,instruction),plan.first_non_phi);cursor(offsetof(ComponentNativeCursor,entered),1);
            jump(instructions[plan.first_non_phi-block.first_instruction]);
            bind(entered);check(a_.ldr(w9,ptr(x20,offsetof(ComponentNativeCursor,instruction))));
            imm(x10,plan.first_non_phi);check(a_.cmp(x9,x10));check(a_.b_lo(invalid_));
            imm(x10,block.first_instruction+block.instruction_count);check(a_.cmp(x9,x10));check(a_.b_hi(invalid_));
            imm(x10,block.first_instruction);check(a_.sub(x9,x9,x10));table_jump(table,x9);
            for(std::uint32_t relative=0;relative<block.instruction_count;++relative){
                bind(instructions[relative]);const auto index=block.first_instruction+relative;
                const auto* region=trace_region(block.id,index);
                const bool in_trace=region != nullptr;
                const auto trace_end=in_trace ? region->first_instruction+region->instruction_count : 0;
                if (optimizing_) {
                    // A resume enters here; the sequential fast edge skips
                    // this suffix guard, except at the region's first entry.
                    if (in_trace && index!=region->first_instruction)
                        trace_entry(trace_end-index);
                    restore_cached_result();
                    bind(fast_instructions[relative]);
                    if (in_trace && index==region->first_instruction) {
                        trace_entry(trace_end-index);
                        restore_cached_result();
                    }
                }
                trace_operation_=in_trace;
                if(index<plan.first_non_phi){jump(invalid_);continue;}
                std::uint32_t batch_count=0;
                if(!in_trace && index<layout.operations.size() && layout.operations[index].nonallocating() &&
                    layout.operations[index].kind()!=ComponentOperationPlan::Kind::RecordRead &&
                    body.instructions[index].opcode!=VJ_CPP_OPCODE_CALL_DIRECT){
                    while(batch_count<256 && index+batch_count<block.first_instruction+block.instruction_count &&
                        !trace_region(block.id,index+batch_count) &&
                        layout.operations[index+batch_count].nonallocating() &&
                        layout.operations[index+batch_count].kind()!=ComponentOperationPlan::Kind::RecordRead &&
                        body.instructions[index+batch_count].opcode!=VJ_CPP_OPCODE_CALL_DIRECT)++batch_count;
                }
                if(batch_count>=2){
                    cached_result_ = UINT32_MAX;
                    cached_result_is_float_ = false;
                    synchronous_batch(layout.operations,index,batch_count);
                    // The batch helper emits one authenticated native
                    // operation-batch call for every instruction in the
                    // admitted run. Keep eligibility accounting aligned with
                    // the actual native image; otherwise batched work is
                    // silently omitted from the supported-operation count.
                    supported_operations_ += batch_count;
                    cursor(offsetof(ComponentNativeCursor,instruction),index+batch_count);
                    // The batch helper returned Success before the cursor was
                    // committed, so every opcode in this exact batch is now
                    // a completed native instruction.
                    complete_opcode(batch_count);
                    jump(instructions[relative+batch_count]);continue;
                }
                const bool terminal_direct_return = term.kind == VJ_CPP_TERMINATOR_RETURN &&
                    index + 1 == block.first_instruction + block.instruction_count &&
                    body.instructions[index].opcode == VJ_CPP_OPCODE_CALL_DIRECT;
                opcode_attempt_ = true;
                if (in_trace && trace_inline_scalar(body.instructions[index], layout.operations[index]))
                    trace_inline_instruction_ = index;
                const bool emitted = operation(body.instructions[index],body,layout,terminal_direct_return);
                trace_inline_instruction_ = UINT32_MAX;
                opcode_attempt_ = false;
                if (!emitted) ++unsupported_operations_;
                else ++supported_operations_;
                if(!emitted){
                    if (in_trace && error_.empty()) error_="native trace contains an unsupported instruction";
                    handoff_reason(ComponentNativeHandoffReason::UnsupportedInstruction);jump(handoff_);continue;
                }
                // Within one admitted region, only an inline scalar
                // may run before the next cursor commit. Its initialization
                // exit materializes the uncommitted instruction in require().
                if (!in_trace || index+1 == trace_end ||
                    !trace_inline_scalar(body.instructions[index+1], layout.operations[index+1]))
                    cursor(offsetof(ComponentNativeCursor,instruction),index+1);
                complete_opcode();
                if (in_trace && index+1==trace_end) trace_complete();
                jump(optimizing_ ? fast_instructions[relative+1] : instructions[relative+1]);
            }
            trace_operation_=false;
            bind(instructions.back());
            if (optimizing_) bind(fast_instructions.back());
            auto branch=[&](std::uint32_t target){
                observe_backedge(block.id, target);
                cursor(offsetof(ComponentNativeCursor,predecessor),block.id);cursor(offsetof(ComponentNativeCursor,block),target);
                cursor(offsetof(ComponentNativeCursor,entered),0);jump(entries[target]);
            };
            if(term.kind==VJ_CPP_TERMINATOR_BRANCH){budget();branch(term.first_block);}
            else if(term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH){
                budget();require(term.value,layout);load_word(x9,layout,term.value);
                const auto second=a_.new_label();check(a_.cbz(x9,second));branch(term.first_block);bind(second);branch(term.second_block);
            }else if(term.kind==VJ_CPP_TERMINATOR_RETURN){jump(return_);}
            else if(term.kind==VJ_CPP_TERMINATOR_SUSPEND){budget();jump(await_);}
            else {handoff_reason(ComponentNativeHandoffReason::Terminator);jump(handoff_);}
            check(a_.align(asmjit::AlignMode::kData,4));bind(table);
            for(auto label:instructions)check(a_.embed_label_delta(label,table,4));
        }
        bind(trace_budget_handoff_);
        handoff_reason(ComponentNativeHandoffReason::TraceBudget);
        finish(handoff_,ComponentNativeExit::Handoff);finish(yield_,ComponentNativeExit::Yield);
        // Fused async/direct activation has already published the child frame
        // in the same job. Continue in the current scheduler turn so the
        // parent does not make a needless ready-queue round trip. A real
        // suspension still exits through await_ and remains a host boundary.
        finish(activation_,ComponentNativeExit::Continue);
        finish(continue_,ComponentNativeExit::Continue);
        finish(return_,ComponentNativeExit::Return);finish(await_,ComponentNativeExit::Await);
        finish(uninitialized_,ComponentNativeExit::Uninitialized);finish(invalid_,ComponentNativeExit::InvalidCursor);finish(rejected_,ComponentNativeExit::HelperRejected);
        bind(exit_);epilogue();range_.size=a_.offset()-range_.offset;
        check(a_.align(asmjit::AlignMode::kData,4));bind(block_table);
        for(std::size_t id=0;id<resumes.size();++id)check(a_.embed_label_delta(resumes[id],block_table,4));
        return range_;
    }
};
} // namespace

class ComponentBaselineCode::Version final {
    friend class ComponentBaselineCode;
    std::unique_ptr<DirectCodeAllocation> allocation_;
    std::shared_ptr<const std::uint8_t> identity_;
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan_;
    std::uint32_t function_;
    std::uintptr_t entry_;
    std::uint64_t removed_loads_;
    bool has_scalar_candidate_;
    std::shared_ptr<const ComponentTracePlan> trace_;
public:
    Version(std::unique_ptr<DirectCodeAllocation> allocation,
        std::shared_ptr<const std::uint8_t> identity,
        std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan, std::uint32_t function,
        std::uintptr_t entry, std::uint64_t removed_loads, bool has_scalar_candidate,
        std::shared_ptr<const ComponentTracePlan> trace)
        : allocation_(std::move(allocation)), identity_(std::move(identity)),
          program_(std::move(program)), plan_(std::move(plan)), function_(function),
          entry_(entry), removed_loads_(removed_loads), has_scalar_candidate_(has_scalar_candidate),
          trace_(std::move(trace)) {}
};
const CheckedComponentProgram::FunctionPlan* ComponentBaselineCode::version_plan(const Version& version) noexcept {
    return version.plan_.get();
}

struct ComponentBaselineCode::Storage {
    // Keeps the executable entries and their unwind registrations alive.
    std::shared_ptr<const ComponentBaselineCode> shared_base;
    bool eager = false;
    std::unique_ptr<DirectCodeMemory> memory;
    struct Function {
        std::unique_ptr<DirectCodeAllocation> allocation;
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan;
        std::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>, ComponentCandidateAllocator<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>>> relocation_plans;
        std::atomic<std::uintptr_t> entry{0};
        std::atomic<const Version*> optimized_version{nullptr};
        std::atomic<const Version*> trace_version{nullptr};
        // Versions are immutable after publication and remain alive for the
        // whole checked-program generation. Native readers can therefore
        // load the dispatch pointer without taking libc++'s shared_ptr lock;
        // Storage destruction is ordered after every reader has released its
        // owning ComponentBaselineCode reference.
        std::vector<std::shared_ptr<const Version>, ComponentCandidateAllocator<std::shared_ptr<const Version>>> retained_versions;
        explicit Function(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : relocation_plans(ComponentCandidateAllocator<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>>{memory}),
              retained_versions(ComponentCandidateAllocator<std::shared_ptr<const Version>>{std::move(memory)}) {}
        // The fixed catalog is sized before publication. Slot movement is
        // construction-only; published slots never move or replace code.
        Function(Function&& other) noexcept
            : allocation(std::move(other.allocation)),
              plan(std::move(other.plan)), relocation_plans(std::move(other.relocation_plans)),
              entry(other.entry.load(std::memory_order_relaxed)),
              optimized_version(other.optimized_version.load(std::memory_order_relaxed)),
              trace_version(other.trace_version.load(std::memory_order_relaxed)),
              retained_versions(std::move(other.retained_versions)) {}
    };
    mutable std::mutex mutex;
    std::vector<Function, ComponentCandidateAllocator<Function>> functions;
    explicit Storage(std::shared_ptr<ComponentCandidateMemory> memory)
        : functions(ComponentCandidateAllocator<Function>{std::move(memory)}) {}
    // Authenticated native bytes remain immutable and are relocated per
    // function on first execution. Keeping the image here avoids making
    // ordinary artifact startup pay for unused native functions.
    std::shared_ptr<const ComponentNativeImage> deferred_image;
    VjCppStartupTraceEventFn trace = nullptr;
    void* trace_context = nullptr;
};
ComponentBaselineCode::ComponentBaselineCode(std::shared_ptr<const CheckedComponentProgram> program)
    :program_(std::move(program)),identity_(component_candidate_make_shared<const std::uint8_t>(program_->candidate_memory_owner(), 0)),
     storage_(std::allocate_shared<Storage>(
        ComponentCandidateAllocator<Storage>{program_->candidate_memory_owner()},
        program_->candidate_memory_owner())){}
std::shared_ptr<ComponentBaselineCode> ComponentBaselineCode::create_owner(
    std::shared_ptr<const CheckedComponentProgram> program) {
    const auto memory = program->candidate_memory_owner();
    if (!memory) return std::shared_ptr<ComponentBaselineCode>(
        new ComponentBaselineCode(std::move(program)));
    void* storage = memory->allocate(sizeof(ComponentBaselineCode), alignof(ComponentBaselineCode));
    ComponentBaselineCode* owner = nullptr;
    try {
        owner = ::new (storage) ComponentBaselineCode(std::move(program));
    } catch (...) {
        memory->deallocate(storage, sizeof(ComponentBaselineCode), alignof(ComponentBaselineCode));
        throw;
    }
    auto destroy = [memory](ComponentBaselineCode* value) noexcept {
        std::destroy_at(value);
        memory->deallocate(value, sizeof(ComponentBaselineCode), alignof(ComponentBaselineCode));
    };
    return std::shared_ptr<ComponentBaselineCode>(owner, std::move(destroy),
        ComponentCandidateAllocator<std::byte>{memory});
}
ComponentBaselineCode::~ComponentBaselineCode()=default;
std::string_view ComponentBaselineCode::function_name(std::uint32_t function) const noexcept {
    if (!program_ || !program_->source()) return {};
    const auto names = program_->source()->function_names();
    if (function >= names.size()) return {};
    const auto& name = names[function];
    return {name.data(), name.size()};
}
std::size_t ComponentBaselineCode::code_bytes() const noexcept {
    std::lock_guard lock(storage_->mutex);
    std::size_t total = 0;
    for (const auto& function : storage_->functions) {
        if (function.allocation) total += function.allocation->size();
        for (const auto& version : function.retained_versions)
            if (version) total += version->allocation_->size();
    }
    return total;
}
bool ComponentBaselineCode::ensure_compiled(std::uint32_t function, std::string& error) const try {
    error.clear();
    if (function >= program_->functions().size()) {
        error = "component baseline function is outside its generation"; return false;
    }
    if (storage_->functions[function].entry.load(std::memory_order_acquire)) return true;
    if (const auto& base = storage_->shared_base) {
        if (!base->ensure_compiled(function, error)) return false;
        const auto& source = base->storage_->functions[function];
        const auto entry = source.entry.load(std::memory_order_acquire);
        std::lock_guard lock(storage_->mutex);
        auto& slot = storage_->functions[function];
        if (!slot.entry.load(std::memory_order_relaxed)) {
            slot.plan = source.plan;
            slot.entry.store(entry, std::memory_order_release);
        }
        return true;
    }
    // Baseline code generation consumes the checked body and operation plan;
    // it does not need the mutable call-site catalog. Publish that catalog
    // only when execution reaches an actual call, closure, or indirect-call
    // boundary.
    auto plan_owner=program_->function_plan(function,error);
    if (!plan_owner) return false;
    const auto lock_catalog = [&] {
        const auto wait_started = storage_->trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        std::unique_lock lock(storage_->mutex);
        if (storage_->trace) {
            const auto elapsed = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - wait_started).count();
            storage_->trace(storage_->trace_context, "cpp.component-baseline.compile-lock-wait", elapsed);
        }
        return lock;
    };
    auto& state = storage_->functions[function];
    const auto started = storage_->trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    if (storage_->deferred_image) {
        auto lock = lock_catalog();
        if (state.entry.load(std::memory_order_relaxed)) return true;
        const auto& source = storage_->deferred_image->functions[function];
        const auto candidate_memory = program_->candidate_memory_owner();
        DirectFunctionRange range{0, source.code.size(), candidate_memory};
        range.cfi.reserve(source.cfi.size());
        for (const auto& step : source.cfi)
            range.cfi.push_back({step.code_offset, static_cast<DirectCfiKind>(step.kind),
                                 step.dwarf_register, step.offset});
        std::vector<DirectPointerPatch, ComponentCandidateAllocator<DirectPointerPatch>> patches{
            ComponentCandidateAllocator<DirectPointerPatch>{candidate_memory}};
        patches.reserve(source.relocations.size());
        std::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>, ComponentCandidateAllocator<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>>> relocation_plans{
            ComponentCandidateAllocator<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>>{candidate_memory}};
        // The function slot already pins its own plan. Keep extra owners
        // only for relocated addresses into another function's plan.
        for (const auto& relocation : source.relocations) {
            const auto* target_plan = plan_owner.get();
            if (relocation.function != function) {
                auto target_owner = program_->function_plan(relocation.function, error);
                if (!target_owner) return false;
                target_plan = target_owner.get();
                relocation_plans.push_back(std::move(target_owner));
            }
            const auto& target = *target_plan;
            std::uintptr_t address = 0;
            switch (relocation.kind) {
                case ComponentNativeImageRelocationKind::Operation:
                case ComponentNativeImageRelocationKind::OperationBatch:
                    address = reinterpret_cast<std::uintptr_t>(&target.operations[relocation.index]);
                    break;
                case ComponentNativeImageRelocationKind::Transfer: {
                    if(relocation.auxiliary>=target.block_indices.size() ||
                        target.block_indices[relocation.auxiliary]>=target.blocks.size()){
                        error="component native image transfer relocation has an invalid block";return false;
                    }
                    const auto& incoming=target.blocks[target.block_indices[relocation.auxiliary]].incoming;
                    const auto edge=incoming.find(relocation.index);
                    if(edge==incoming.end() || edge->second.empty()){
                        error="component native image transfer relocation has no admitted edge";return false;
                    }
                    address = reinterpret_cast<std::uintptr_t>(edge->second.data());
                    break;
                }
                default:
                    error = "component native image contains an unknown relocation kind";
                    return false;
            }
            patches.push_back({relocation.code_offset, address, 1});
        }
        auto allocation = storage_->memory->admit_serialized(
            source.code, std::span<const DirectFunctionRange>(&range, 1), patches, error);
        if (!allocation) return false;
        const auto entries = allocation->entries();
        if (entries.size() != 1) {
            error = "component native image produced an invalid entry catalog";
            return false;
        }
        state.allocation = std::move(allocation);
        state.relocation_plans = std::move(relocation_plans);
        state.plan = std::move(plan_owner);
        state.entry.store(entries.front(), std::memory_order_release);
        state.allocation->profile_component_code_range(identity_.get(), function, function_name(function), "baseline-image");
        if (storage_->trace) {
            const auto phase = std::string("cpp.component-native-image.relocated.f") + std::to_string(function);
            storage_->trace(storage_->trace_context, phase.c_str(),
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
        }
        return true;
    }
    CandidateCodeHolder candidate_code(program_->candidate_memory_owner());
    auto& code = candidate_code.get();
    const auto report_candidate_allocation_failure = [&]() noexcept {
        if (!storage_->trace) return;
        const char* phase = "cpp.component-baseline.candidate-allocation-unattributed";
        switch (candidate_code.allocation_failure()) {
        case CandidateCodeHolder::AllocationFailure::CandidateQuota:
            phase = "cpp.component-baseline.candidate-allocation-quota";
            break;
        case CandidateCodeHolder::AllocationFailure::SystemAllocator:
            phase = "cpp.component-baseline.candidate-allocation-system";
            break;
        case CandidateCodeHolder::AllocationFailure::RequestOverflow:
            phase = "cpp.component-baseline.candidate-allocation-overflow";
            break;
        case CandidateCodeHolder::AllocationFailure::Reservation:
            phase = "cpp.component-baseline.candidate-allocation-reservation";
            break;
        case CandidateCodeHolder::AllocationFailure::None:
            break;
        }
        try {
            storage_->trace(storage_->trace_context, phase,
                static_cast<double>(candidate_code.failed_allocation_bytes()));
        } catch (...) {
            // Allocation attribution is diagnostic only. Reporting it must
            // not turn a recoverable native-code allocation failure into a
            // process-terminating exception on a compiler worker.
        }
    };
    bool initialized = false;
    try {
        initialized = !native_code_error(
            code.init(storage_->memory->environment()), "baseline assembler initialization", error);
    } catch (const std::bad_alloc&) {
        report_candidate_allocation_failure();
        throw;
    }
    if (!initialized) return false;
    ArmComponentEmitter emitter(code, error, function, false, nullptr,
        program_->candidate_memory_owner());
    const auto body_owner=plan_owner->body_owner;
    if(!body_owner){error="component baseline has no executable body";return false;}
    const auto range = [&] {
        try {
            return emitter.emit(*body_owner, *plan_owner);
        } catch (const std::bad_alloc&) {
            report_candidate_allocation_failure();
            throw;
        }
    }();
    if (!error.empty()) return false;
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.eligibility.") +
            emitter.eligibility() + ".f" + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(), 0.0);
    }
    // Only admission and publication mutate the shared catalog. Another
    // compiler may have published this entry while this emitter was active.
    auto lock = lock_catalog();
    if (state.entry.load(std::memory_order_relaxed)) return true;
    auto allocation = storage_->memory->admit(code, std::span<const DirectFunctionRange>(&range, 1), error);
    if (!allocation) return false;
    const auto entries = allocation->entries();
    if (entries.size() != 1) {
        error = "component baseline emitted an invalid function catalog"; return false;
    }
    state.allocation = std::move(allocation);
    state.plan = std::move(plan_owner);
    state.entry.store(entries.front(), std::memory_order_release);
    state.allocation->profile_component_code_range(identity_.get(), function, function_name(function), "baseline");
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.compile.f") + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(),
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
    }
    return true;
} catch (const std::bad_alloc&) {
    // Baseline native code is optional: no native instruction has run yet, so
    // the caller can resume the same authenticated checked cursor. Keep this
    // at the compiler owner so every entry path gets the same fallback rather
    // than relying on event-loop and scheduler callers to catch allocation
    // failures independently.
    error.clear();
    if (storage_ && storage_->trace) {
        try {
            storage_->trace(storage_->trace_context,
                "cpp.component-baseline.compile-allocation-fallback", 0.0);
        } catch (...) {
            // A diagnostic must not turn an optional-tier allocation failure
            // into a process-terminating exception.
        }
    }
    try {
        error = "allocation";
    } catch (...) {
        error.clear();
    }
    return false;
}
bool ComponentBaselineCode::run(std::uint32_t function, ComponentNativeFrame& frame,
    ComponentNativeCursor& cursor, ComponentNativeControl& control, std::string& error,
    ComponentNativeEntryTier tier,const CheckedComponentProgram::FunctionPlan& active_plan) const {
    try {
        if (!ensure_compiled(function, error)) return false;
    } catch (const std::bad_alloc&) {
        // Lazy native compilation is optional. No native instruction has run,
        // so the owning scheduler can resume the unchanged checked cursor.
        error.clear();
        control.exit = ComponentNativeExit::Handoff;
        control.reserved = static_cast<std::uint32_t>(ComponentNativeHandoffReason::BaselineUnavailable);
        control.trace_suffix = 0;
        return true;
    }
    const auto& slot = storage_->functions[function];
    const auto* version = tier == ComponentNativeEntryTier::Trace
        ? slot.trace_version.load(std::memory_order_acquire)
        : (tier == ComponentNativeEntryTier::Baseline ? nullptr
            : slot.optimized_version.load(std::memory_order_acquire));
    const auto* plan = version ? version->plan_.get() : slot.plan.get();
    if(!plan || plan!=&active_plan){
        control.exit=ComponentNativeExit::Handoff;
        control.reserved=static_cast<std::uint32_t>(ComponentNativeHandoffReason::PlanMismatch);
        control.trace_suffix=0;
        return true;
    }
    const auto& ranges=plan->frame->ranges();
    if(frame.word_count!=ranges.words || frame.value_count!=ranges.values.size() ||
        (frame.word_count && !frame.words) || (frame.value_count && !frame.initialized) ||
        !frame.helper_context || !frame.publish_reference || !frame.parallel_transfer){
        error="component baseline frame differs from its exact layout";return false;
    }
    using Entry=void(*)(ComponentNativeFrame*,ComponentNativeCursor*,ComponentNativeControl*) noexcept;
    const auto entry = version ? version->entry_ :
        storage_->functions[function].entry.load(std::memory_order_acquire);
    if (version && version->trace_ && frame.trace_attempt) frame.trace_attempt(frame.helper_context);
    reinterpret_cast<Entry>(entry)(&frame,&cursor,&control);
    if (version && version->trace_ && frame.trace_exit) frame.trace_exit(frame.helper_context, control.exit);
    return true;
}
std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::compile(std::shared_ptr<const CheckedComponentProgram> program,std::string& error,
    VjCppStartupTraceEventFn trace, void* trace_context, bool eager){
    error.clear();if(!program){error="component baseline requires an immutable checked program";return {};}
    auto memory=DirectCodeMemory::create(error, program->candidate_memory_owner());if(!memory)return {};
    if(memory->environment().arch()!=asmjit::Arch::kAArch64){error="component baseline has no qualified port for this architecture";return {};}
    auto owner=create_owner(std::move(program));
    owner->storage_->memory=std::move(memory);
    owner->storage_->trace=trace;
    owner->storage_->trace_context=trace_context;
    owner->storage_->functions.reserve(owner->program_->functions().size());
    for (std::size_t i=0; i<owner->program_->functions().size(); ++i)
        owner->storage_->functions.emplace_back(owner->program_->candidate_memory_owner());
    if (owner->storage_->functions.empty()) {
        error="component baseline requires at least one admitted function";return {};
    }
    // Keep the baseline owner allocation-only during startup.  Native code is
    // emitted by run() after the product has completed its first typed-slot
    // request, so code generation cannot extend artifact admission or the
    // first-response critical path.
    if (eager) {
        for (std::uint32_t function = 0; function < owner->storage_->functions.size(); ++function) {
            if (!owner->ensure_compiled(function, error)) return {};
        }
        owner->storage_->eager = true;
    }
    return owner;
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::create_worker_catalog(
    std::shared_ptr<const ComponentBaselineCode> shared_base, std::string& error,
    VjCppStartupTraceEventFn trace, void* trace_context) {
    error.clear();
    if (!shared_base || (!shared_base->storage_->eager && !shared_base->storage_->deferred_image)) {
        error = "component worker catalog requires an eager baseline or admitted image";
        return {};
    }
    auto memory = DirectCodeMemory::create(error, shared_base->program_->candidate_memory_owner());
    if (!memory) return {};
    auto worker = create_owner(shared_base->program_);
    auto& storage = *worker->storage_;
    storage.memory = std::move(memory);
    storage.trace = trace;
    storage.trace_context = trace_context;
    storage.functions.reserve(shared_base->storage_->functions.size());
    for (const auto& source : shared_base->storage_->functions) {
        const auto entry = source.entry.load(std::memory_order_acquire);
        auto& slot = storage.functions.emplace_back(worker->program_->candidate_memory_owner());
        if (entry) {
            slot.plan = source.plan;
            slot.entry.store(entry, std::memory_order_relaxed);
        }
    }
    storage.shared_base = std::move(shared_base);
    return worker;
}

std::shared_ptr<const ComponentBaselineCode::Version> ComponentBaselineCode::prepare_version(
    std::uint32_t function, std::string& error, std::shared_ptr<const ComponentTracePlan> trace) const {
    error.clear();
    if (trace && (trace->program().get()!=program_.get() || trace->function()!=function || trace->instruction_count()<1)) {
        error="native trace differs from its checked generation"; return {};
    }
    if (function >= program_->functions().size()) {
        error = "optimizing function is outside its checked generation"; return {};
    }
    auto plan_owner=program_->function_plan(function,error);
    if (!plan_owner) return {};
    if(trace && trace->function_plan()!=plan_owner){error="trace plan is stale";return {};}
    const auto body = plan_owner->body_owner;
    if (!body) { error = "optimizing function has no checked body"; return {}; }
    const auto started = storage_->trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    CandidateCodeHolder candidate_code(program_->candidate_memory_owner());
    auto& code = candidate_code.get();
    if (native_code_error(code.init(storage_->memory->environment()), "optimizing assembler initialization", error)) return {};
    ArmComponentEmitter emitter(code,error,function,true,trace.get(),
        program_->candidate_memory_owner());
    const auto range = emitter.emit(*body,*plan_owner);
    if (storage_->trace) {
        storage_->trace(storage_->trace_context, "cpp.component-trace.emit",
            std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count());
    }
    if (!error.empty()) return {};
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-optimized.eligibility.") +
            emitter.eligibility() + ".f" + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(), 0.0);
    }
    const bool has_scalar_candidate = std::any_of(body->instructions.begin(), body->instructions.end(),
        [](const auto& instruction) {
            switch (instruction.opcode) {
            case VJ_CPP_OPCODE_LOAD_LOCAL:
            case VJ_CPP_OPCODE_ADD_INT:
            case VJ_CPP_OPCODE_SUBTRACT_INT:
            case VJ_CPP_OPCODE_MULTIPLY_INT:
            case VJ_CPP_OPCODE_LESS_THAN_INT:
            case VJ_CPP_OPCODE_EQUAL_INT:
            case VJ_CPP_OPCODE_EQUAL_BOOL:
            case VJ_CPP_OPCODE_NEGATE_INT:
            case VJ_CPP_OPCODE_NOT_BOOL:
            case VJ_CPP_OPCODE_ADD_FLOAT:
            case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
            case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
            case VJ_CPP_OPCODE_DIVIDE_FLOAT:
            case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
            case VJ_CPP_OPCODE_EQUAL_FLOAT:
            case VJ_CPP_OPCODE_NEGATE_FLOAT:
            case VJ_CPP_OPCODE_INT_TO_FLOAT:
                return true;
            default:
                return false;
            }
        });
    if (!emitter.removed_loads() && !has_scalar_candidate && !trace) {
        error = "optimizing version has no profitable scalar reuse"; return {};
    }
    // Machine-code emission is pure with respect to the immutable checked
    // program and uses only local CodeHolder/emitter state. Do not hold the
    // catalog mutex across this potentially long operation: a trace build
    // must not stop already-published baseline code from serving the worker.
    // Keep the lock around allocator admission and version publication, the
    // only operations that mutate the shared catalog.
    std::lock_guard lock(storage_->mutex);
    auto allocation = storage_->memory->admit(code,std::span<const DirectFunctionRange>(&range,1),error);
    if (!allocation) return {};
    const auto entries = allocation->entries();
    if (entries.size()!=1) { error = "optimizing version emitted an invalid entry"; return {}; }
    const auto entry = entries.front();
    allocation->profile_component_code_range(identity_.get(), function,
        function_name(function),
        trace ? "trace" : "optimized");
    auto version = component_candidate_make_shared<const Version>(program_->candidate_memory_owner(),
        std::move(allocation),identity_,program_,std::move(plan_owner),function,entry,
        emitter.removed_loads(),has_scalar_candidate,trace);
    if (storage_->trace) {
        const auto phase = std::string(trace ? "cpp.component-trace.compile.f" : "cpp.component-optimized.compile.f")+std::to_string(function);
        storage_->trace(storage_->trace_context,phase.c_str(),
            std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count());
    }
    return version;
}
bool ComponentBaselineCode::publish_version(std::uint32_t function,
    std::shared_ptr<const Version> version, bool* retryable) const noexcept {
    if (retryable) *retryable = false;
    if (!version || function >= storage_->functions.size() || version->identity_.get() != identity_.get() || version->program_.get() != program_.get() ||
        version->function_ != function ||
        (!version->removed_loads_ && !version->has_scalar_candidate_ && !version->trace_)) return false;
    auto& slot=storage_->functions[function];
    std::lock_guard lock(storage_->mutex);
    if(!program_->is_current_function_plan(function,version->plan_.get()))return false;
    auto& published = version->trace_ ? slot.trace_version : slot.optimized_version;
    const auto* current=published.load(std::memory_order_acquire);
    if(current==version.get())return true;
    try {
        if(std::find_if(slot.retained_versions.begin(),slot.retained_versions.end(),
            [&](const auto& retained){return retained.get()==version.get();})==slot.retained_versions.end()) {
            if(slot.retained_versions.size()>=16)return false;
            slot.retained_versions.push_back(version);
        }
    } catch (const std::bad_alloc&) {
        if (retryable) *retryable = true;
        return false;
    } catch (...) {
        // Keep the current native entry selected if ownership cannot be
        // retained. The caller then follows its existing checked fallback.
        return false;
    }
    published.store(version.get(),std::memory_order_release);
    return true;
}
std::uint64_t ComponentBaselineCode::removed_scalar_loads(std::uint32_t function) const noexcept {
    if (function >= storage_->functions.size()) return 0;
    const auto* version = storage_->functions[function].optimized_version.load(std::memory_order_acquire);
    return version ? version->removed_loads_ : 0;
}

std::optional<ComponentNativeImage> ComponentBaselineCode::emit_image(
    std::shared_ptr<const CheckedComponentProgram> program, std::string& error) {
    error.clear();
    if (!program) { error = "component native image requires an immutable checked program"; return std::nullopt; }
    if (!program->ensure_all_function_plans(error) ||
        !program->ensure_all_call_sites(error)) return std::nullopt;
    auto memory = DirectCodeMemory::create(error, program->candidate_memory_owner());
    if (!memory || memory->environment().arch() != asmjit::Arch::kAArch64) {
        if (error.empty()) error = "component native image has no qualified AArch64 target";
        return std::nullopt;
    }
    const auto candidate_memory = program->candidate_memory_owner();
    ComponentNativeImage image{candidate_memory};
    image.functions.reserve(program->functions().size());
    CandidateCodeHolder candidate_code(candidate_memory);
    auto& code = candidate_code.get();
    for (std::uint32_t function = 0; function < program->functions().size(); ++function) {
        // Release scratch between functions when it shares the image's quota.
        if (candidate_memory) code.reset(asmjit::ResetPolicy::kHard);
        const auto initialized = code.is_initialized()
            ? code.reinit() : code.init(memory->environment());
        if (native_code_error(initialized, "image assembler initialization", error)) {
            return std::nullopt;
        }
        ComponentNativeImageFunction function_image{candidate_memory};
        ArmComponentEmitter emitter(code, error, function, false, nullptr,
            candidate_memory, &function_image.relocations);
        const auto plan_owner=program->function_plan(function,error);
        if(!plan_owner)return std::nullopt;
        const auto body_owner=plan_owner->body_owner;
        if(!body_owner){error="component native image has no executable body";return std::nullopt;}
        const auto range = emitter.emit(*body_owner, *plan_owner);
        if (!error.empty()) return std::nullopt;
        if (native_code_error(code.flatten(), "image layout", error) ||
            native_code_error(code.resolve_cross_section_fixups(), "image fixup", error) ||
            code.has_unresolved_fixups()) {
            if (error.empty()) error = "component native image contains unresolved fixups";
            return std::nullopt;
        }
        const auto size = code.code_size();
        if (!size || size > UINT32_MAX) { error = "component native image function is empty or oversized"; return std::nullopt; }
        function_image.code.resize(size);
        if (native_code_error(code.copy_flattened_data(function_image.code.data(), size,
                asmjit::CopySectionFlags::kPadSectionBuffer), "image copy", error)) {
            return std::nullopt;
        }
        function_image.cfi.reserve(range.cfi.size());
        for (const auto& step : range.cfi)
            function_image.cfi.push_back({static_cast<std::uint32_t>(step.code_offset),
                static_cast<std::uint8_t>(step.kind), step.dwarf_register, step.offset});
        for (const auto& relocation : function_image.relocations) {
            if (relocation.code_offset % 4 || relocation.code_offset > function_image.code.size() ||
                16 > function_image.code.size() - relocation.code_offset) {
                error = "component native image relocation is outside emitted code";
                return std::nullopt;
            }
        }
        image.functions.push_back(std::move(function_image));
    }
    return image;
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::load_image(
    std::shared_ptr<const CheckedComponentProgram> program,
    std::shared_ptr<const ComponentNativeImage> image, std::string& error,
    VjCppStartupTraceEventFn trace, void* trace_context) {
    if (!image) {
        error = "component native image has no owner";
        return {};
    }
    return admit_image(std::move(program), *image, image, error, trace, trace_context);
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::load_image(
    std::shared_ptr<const CheckedComponentProgram> program,
    const ComponentNativeImage& image, std::string& error,
    VjCppStartupTraceEventFn trace, void* trace_context) {
    return admit_image(std::move(program), image, {}, error, trace, trace_context);
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::admit_image(
    std::shared_ptr<const CheckedComponentProgram> program, const ComponentNativeImage& image,
    std::shared_ptr<const ComponentNativeImage> owned_image, std::string& error,
    VjCppStartupTraceEventFn trace, void* trace_context) {
    error.clear();
    if (!program || image.emitter_version != ComponentNativeImage::current_emitter_version || image.functions.size() != program->functions().size()) {
        error = "component native image does not match its checked program";
        return {};
    }
    auto memory = DirectCodeMemory::create(error, program->candidate_memory_owner());
    if (!memory || memory->environment().arch() != asmjit::Arch::kAArch64) {
        if (error.empty()) error = "component native image has no qualified AArch64 loader";
        return {};
    }
    auto owner = create_owner(std::move(program));
    // Relocation admission below dereferences target executable plans. Image
    // hydration publishes those plans lazily, so complete the immutable plan
    // catalog before validating any relocation target. Without this boundary,
    // a valid AOT image can reach `target.operations.size()` through a null
    // executable descriptor and crash during startup.
    if (!owner->program_->ensure_all_function_plans(error)) return {};
    owner->storage_->memory = std::move(memory);
    owner->storage_->functions.reserve(owner->program_->functions().size());
    for (std::size_t i=0; i<owner->program_->functions().size(); ++i)
        owner->storage_->functions.emplace_back(owner->program_->candidate_memory_owner());
    const auto candidate_memory = owner->program_->candidate_memory_owner();
    bool retain_image = owned_image && image.functions.get_allocator().memory() == candidate_memory;
    // Validate all semantic relocation indexes before publishing the image,
    // but defer address formation and executable memory allocation until a
    // function is actually entered.
    for (std::uint32_t function = 0; function < image.functions.size(); ++function) {
        const auto& source = image.functions[function];
        const auto source_plan = owner->program_->function_plan(function, error);
        if (!source_plan) return {};
        retain_image = retain_image &&
            source.code.get_allocator().memory() == candidate_memory &&
            source.cfi.get_allocator().memory() == candidate_memory &&
            source.relocations.get_allocator().memory() == candidate_memory;
        if (!source.code.size() || source.code.size() > UINT32_MAX) {
            error = "component native image function is empty or oversized";
            return {};
        }
        for (const auto& step : source.cfi) {
            if (step.kind > static_cast<std::uint8_t>(DirectCfiKind::RestoreRegister)) {
                error = "component native image contains an unknown CFI operation";
                return {};
            }
        }
        for (const auto& relocation : source.relocations) {
            if (relocation.code_offset % 4 || relocation.code_offset > source.code.size() ||
                16 > source.code.size() - relocation.code_offset) {
                error = "component native image relocation is outside emitted code";
                return {};
            }
            if (relocation.function >= owner->program_->functions().size()) {
                error = "component native image relocation targets a foreign function";
                return {};
            }
            const auto foreign_plan = relocation.function == function
                ? nullptr : owner->program_->function_plan(relocation.function, error);
            const auto* target_plan = relocation.function == function ? source_plan.get() : foreign_plan.get();
            if (!target_plan) return {};
            const auto& target = *target_plan;
            switch (relocation.kind) {
                case ComponentNativeImageRelocationKind::Operation:
                case ComponentNativeImageRelocationKind::OperationBatch:
                    if (relocation.index >= target.operations.size()) {
                        error = "component native image operation relocation is outside its plan";
                        return {};
                    }
                    break;
                case ComponentNativeImageRelocationKind::Transfer: {
                    if(relocation.auxiliary>=target.block_indices.size() ||
                        target.block_indices[relocation.auxiliary]>=target.blocks.size()){
                        error="component native image transfer relocation has an invalid block";return {};
                    }
                    const auto& incoming = target.blocks[target.block_indices[relocation.auxiliary]].incoming;
                    const auto it = incoming.find(relocation.index);
                    if (it == incoming.end() || it->second.empty()) {
                        error = "component native image transfer relocation has no admitted edge";
                        return {};
                    }
                    break;
                }
                default:
                    error = "component native image contains an unknown relocation kind";
                    return {};
            }
        }
    }
    owner->storage_->trace = trace;
    owner->storage_->trace_context = trace_context;
    if (retain_image) {
        owner->storage_->deferred_image = std::move(owned_image);
        return owner;
    }
    ComponentNativeImage retained_image{candidate_memory};
    retained_image.emitter_version = image.emitter_version;
    retained_image.functions.reserve(image.functions.size());
    for (const auto& source : image.functions) {
        ComponentNativeImageFunction function{candidate_memory};
        function.code.assign(source.code.begin(), source.code.end());
        function.cfi.assign(source.cfi.begin(), source.cfi.end());
        function.relocations.assign(source.relocations.begin(), source.relocations.end());
        retained_image.functions.push_back(std::move(function));
    }
    owner->storage_->deferred_image = component_candidate_make_shared<const ComponentNativeImage>(
        candidate_memory, std::move(retained_image));
    return owner;
}
} // namespace vj::engine::cpp
