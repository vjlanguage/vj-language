#include "native_code_status.hpp"
#include "vj/component_baseline_code.hpp"
#include "vj/component_job_operations.hpp"
#include "vj/component_trace_plan.hpp"
#include "candidate_code_holder.hpp"
#include "direct_code_memory.hpp"

#include <asmjit/x86.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <new>
#include <vector>

namespace vj::engine::cpp {
namespace {
using namespace asmjit::x86;
using Label = asmjit::Label;

bool frame_scalar_value(const ComponentFrameLayout& frame, std::uint32_t value) noexcept {
    const auto& ranges=frame.ranges().values;
    if(value>=ranges.size() || ranges[value].shape>=frame.owner()->layouts().size())return false;
    const auto& shape=frame.owner()->layouts()[ranges[value].shape];
    return shape.kind==ValueLayoutKind::Scalar && shape.words==1;
}

bool frame_string_value(const ComponentFrameLayout& frame, std::uint32_t value) noexcept {
    const auto& ranges=frame.ranges().values;
    if(value>=ranges.size() || ranges[value].shape>=frame.owner()->layouts().size())return false;
    const auto shape_index=ranges[value].shape;
    const auto& shape=frame.owner()->layouts()[shape_index];
    const auto& nodes=frame.owner()->graph().nodes();
    return shape_index<nodes.size() && nodes[shape_index].kind==IR_TYPE_STRING &&
        shape.kind==ValueLayoutKind::Reference && shape.contains_references && shape.words==1;
}

// Native code passes only checked slot identities to this helper. Managed
// references stay in the active checked frame, and allocating string kernels
// must use the existing bounded-capacity callback before publishing a result.
bool trace_host_call_admitted(const ComponentOperationPlan& operation,
                                std::uint32_t result) noexcept {
    const auto* frame=operation.frame();
    if(!frame || !operation.nonallocating())return false;
    bool string_kernel=false;
    if(operation.kind()==ComponentOperationPlan::Kind::String){
        if(!ComponentStringContract::trace_safe_nonallocating(operation.string_identity()) ||
            !frame_scalar_value(*frame,result))return false;
        string_kernel=true;
    }else if(!operation.nonallocating() || !frame_scalar_value(*frame,result)){
        return false;
    }
    for(const auto& operand:operation.operands())
        if(!frame_scalar_value(*frame,operand.value) &&
            !(string_kernel && frame_string_value(*frame,operand.value)))return false;
    return true;
}

class X86ComponentEmitter final {
    template<class T>
    using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    struct OperationRelocation {
        std::uint32_t code_offset = 0;
        std::uint32_t operation = 0;
    };
    struct TransferRelocation {
        std::uint32_t code_offset = 0;
        std::uint32_t predecessor = 0;
        std::uint32_t block_id = 0;
    };
    NativeCodeErrorHandler errors_;
    Assembler a_;
    std::string& error_;
    std::shared_ptr<ComponentCandidateMemory> candidate_memory_;
    Label handoff_, yield_, uninitialized_, invalid_, dispatch_;
    const ComponentTracePlan* trace_ = nullptr;
    bool allow_operation_pointers_ = true;
    bool serialized_ = false;
    CandidateVector<OperationRelocation> operation_relocations_;
    CandidateVector<TransferRelocation> transfer_relocations_;
    bool trace_operation_ = false;
    bool opcode_attempt_ = false;
    std::uint64_t removed_loads_ = 0;
    std::uint32_t supported_operations_ = 0, unsupported_operations_ = 0;

    // Keep the long-lived frame owner in a SysV callee-saved register. The
    // emitter crosses checked helper callbacks, so a caller-saved frame
    // register is not a valid lifetime for this pointer.
    static constexpr auto frame_ = r12;
    static constexpr auto cursor_ = r9;
    static constexpr auto control_ = r10;
    static constexpr auto words_ = r11;
    static constexpr auto initialized_ = rcx;
    static constexpr auto remaining_ = rdx;
    static constexpr auto value_ = rax;
    static constexpr auto right_ = rsi;
    static constexpr auto float_value_ = xmm0;
    static constexpr auto float_right_ = xmm1;

    void check(asmjit::Error status) {
        (void)native_code_error(status, "x86 baseline encoding", error_);
    }
    void bind(Label label) { check(a_.bind(label)); }
    void jump(Label label) { check(a_.jmp(label)); }
    void complete_opcode(std::uint32_t count=1) {
        if(trace_operation_) return;
        const auto disabled=a_.new_label();
        check(a_.cmp(dword_ptr(control_,offsetof(ComponentNativeControl,count_native_opcode_attempts)),0));
        check(a_.je(disabled));
        if(count==1) check(a_.inc(qword_ptr(control_,offsetof(ComponentNativeControl,trace_completed_instructions))));
        else {
            check(a_.add(qword_ptr(control_,offsetof(ComponentNativeControl,trace_completed_instructions)),count));
        }
        bind(disabled);
    }
    void budget() {
        if (opcode_attempt_) {
            const auto disabled = a_.new_label();
            check(a_.cmp(dword_ptr(control_, offsetof(ComponentNativeControl, count_native_opcode_attempts)), 0));
            check(a_.je(disabled));
            check(a_.inc(qword_ptr(control_, offsetof(ComponentNativeControl, native_opcode_attempts))));
            if (trace_operation_)
                check(a_.inc(qword_ptr(control_, offsetof(ComponentNativeControl, trace_opcode_attempts))));
            bind(disabled);
        }
        if (!trace_operation_) {
            check(a_.test(remaining_, remaining_));
            check(a_.jz(yield_));
        }
        check(a_.dec(remaining_));
    }
    void trace_entry(std::uint32_t suffix) {
        check(a_.cmp(remaining_, suffix));
        const auto enough = a_.new_label();
        check(a_.jae(enough));
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                     static_cast<std::uint32_t>(ComponentNativeHandoffReason::Budget)));
        jump(handoff_);
        bind(enough);
        const auto done = a_.new_label();
        // Retain the original suffix across instruction-by-instruction
        // dispatch. Replacing it with each shorter suffix loses trace work.
        check(a_.cmp(qword_ptr(control_, offsetof(ComponentNativeControl, trace_suffix)), 0));
        check(a_.jne(done));
        check(a_.mov(value_, qword_ptr(frame_, offsetof(ComponentNativeFrame, trace_completed))));
        check(a_.test(value_, value_));
        check(a_.jz(done));
        check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, trace_suffix)), suffix));
        bind(done);
    }
    void trace_complete() {
        const auto done = a_.new_label();
        check(a_.push(frame_)); check(a_.push(cursor_)); check(a_.push(control_));
        check(a_.push(words_)); check(a_.push(initialized_));
        // The callback is an external C ABI boundary. Publish the live
        // register budget before testing or invoking it, then reload it after
        // preserving the same checked quantum even when no callback is wired.
        check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, remaining)), remaining_));
        check(a_.mov(value_, qword_ptr(frame_, offsetof(ComponentNativeFrame, trace_completed))));
        check(a_.test(value_, value_)); check(a_.jz(done));
        check(a_.mov(rdi, qword_ptr(frame_, offsetof(ComponentNativeFrame, helper_context))));
        check(a_.mov(right_, qword_ptr(control_, offsetof(ComponentNativeControl, trace_suffix))));
        check(a_.add(qword_ptr(control_, offsetof(ComponentNativeControl, trace_completed_instructions)), right_));
        check(a_.add(qword_ptr(control_, offsetof(ComponentNativeControl, trace_region_completed_instructions)), right_));
        check(a_.mov(rsi, right_));
        // r10 is caller-saved under SysV. Finish stores through control_
        // before the callback is allowed to clobber that register.
        check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, trace_suffix)), 0));
        check(a_.call(value_));
        bind(done);
        check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
        check(a_.pop(cursor_)); check(a_.pop(frame_));
        check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
    }
    const ComponentTracePlan::Region* trace_region(std::uint32_t instruction) const noexcept {
        if (!trace_) return nullptr;
        for (const auto& region : trace_->regions()) {
            if (instruction >= region.first_instruction &&
                instruction - region.first_instruction < region.instruction_count)
                return &region;
        }
        return nullptr;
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
        const auto offset = static_cast<std::int32_t>(value * sizeof(std::uint64_t));
        check(a_.mov(r8, qword_ptr(frame_, offsetof(ComponentNativeFrame, borrowed_values))));
        check(a_.test(r8, r8)); check(a_.jz(owned));
        check(a_.mov(r9, qword_ptr(r8, offset)));
        check(a_.test(r9, r9)); check(a_.jz(owned));
        check(a_.mov(qword_ptr(r8, offset), 0));
        bind(owned);
    }
    void require(std::uint32_t id, const CheckedComponentProgram::FunctionLayout& layout) {
        // The initialized/destination tables are indexed by checked value id;
        // only the component word array uses the payload offset.  Mixing the
        // two layouts can mark a different value or write past the flag table.
        if (parameter_value(layout,id)) {
            const auto owned = a_.new_label(), initialized = a_.new_label();
            check(a_.mov(r8, qword_ptr(frame_, offsetof(ComponentNativeFrame, borrowed_values))));
            check(a_.test(r8,r8)); check(a_.jz(owned));
            check(a_.mov(r8,qword_ptr(r8,static_cast<std::int32_t>(id*sizeof(std::uint64_t)))));
            check(a_.test(r8,r8)); check(a_.jnz(initialized));
            bind(owned);
            check(a_.cmp(byte_ptr(initialized_, id), 0));
            check(a_.jne(initialized));
            check(a_.jmp(uninitialized_));
            bind(initialized);
            return;
        }
        check(a_.cmp(byte_ptr(initialized_, id), 0));
        check(a_.je(uninitialized_));
    }
    void load(std::uint32_t id, Gp reg, const CheckedComponentProgram::FunctionLayout& layout) {
        const auto& value = layout.frame->ranges().values[id];
        require(id,layout);
        if (parameter_value(layout,id)) {
            const auto owned = a_.new_label(), done = a_.new_label();
            check(a_.mov(r8, qword_ptr(frame_, offsetof(ComponentNativeFrame, borrowed_values))));
            check(a_.test(r8,r8)); check(a_.jz(owned));
            check(a_.mov(r8,qword_ptr(r8,static_cast<std::int32_t>(id*sizeof(std::uint64_t)))));
            check(a_.test(r8,r8)); check(a_.jz(owned));
            check(a_.mov(reg,qword_ptr(r8)));
            check(a_.jmp(done));
            bind(owned);
            check(a_.mov(reg, qword_ptr(words_, static_cast<std::int32_t>(value.offset * 8))));
            bind(done);
        } else {
            check(a_.mov(reg, qword_ptr(words_, static_cast<std::int32_t>(value.offset * 8))));
        }
    }
    void load_word(std::uint32_t id, std::uint64_t relative,
                   const CheckedComponentProgram::FunctionLayout& layout) {
        const auto& value = layout.frame->ranges().values[id];
        if (parameter_value(layout, id)) {
            const auto owned = a_.new_label(), done = a_.new_label();
            check(a_.mov(r8, qword_ptr(frame_, offsetof(ComponentNativeFrame, borrowed_values))));
            check(a_.test(r8, r8)); check(a_.jz(owned));
            check(a_.mov(r8, qword_ptr(r8, static_cast<std::int32_t>(id * sizeof(std::uint64_t)))));
            check(a_.test(r8, r8)); check(a_.jz(owned));
            check(a_.mov(value_, qword_ptr(r8, static_cast<std::int32_t>(relative * sizeof(std::uint64_t)))));
            check(a_.jmp(done));
            bind(owned);
            check(a_.mov(value_, qword_ptr(words_, static_cast<std::int32_t>(
                (value.offset + relative) * sizeof(std::uint64_t)))));
            bind(done);
        } else {
            check(a_.mov(value_, qword_ptr(words_, static_cast<std::int32_t>(
                (value.offset + relative) * sizeof(std::uint64_t)))));
        }
    }
    bool copy_value(const CheckedComponentProgram::FunctionLayout& layout,
                    std::uint32_t destination, std::uint32_t source) {
        const auto& values = layout.frame->ranges().values;
        if (destination >= values.size() || source >= values.size() ||
            values[destination].shape != values[source].shape) {
            error_ = "x86 component local copy differs from the admitted value shape";
            return false;
        }
        require(source, layout);
        const auto count = layout.frame->owner()->layouts()[values[source].shape].words;
        if (source != destination) {
            for (std::uint64_t word = 0; word < count; ++word) {
                load_word(source, word, layout);
                if (word == 0) detach_parameter_alias(layout, destination);
                check(a_.mov(qword_ptr(words_, static_cast<std::int32_t>(
                    (values[destination].offset + word) * sizeof(std::uint64_t))), value_));
            }
        }
        check(a_.mov(byte_ptr(initialized_, destination), 1));
        return true;
    }
    void store(std::uint32_t id, Gp reg, const CheckedComponentProgram::FunctionLayout& layout) {
        const auto& value = layout.frame->ranges().values[id];
        check(a_.mov(qword_ptr(words_, static_cast<std::int32_t>(value.offset * 8)), reg));
        check(a_.mov(byte_ptr(initialized_, id), 1));
    }
    void load_float(std::uint32_t id, const Vec& reg,
                    const CheckedComponentProgram::FunctionLayout& layout) {
        const auto& value = layout.frame->ranges().values[id];
        require(id,layout);
        if (parameter_value(layout,id)) {
            const auto owned = a_.new_label(), done = a_.new_label();
            check(a_.mov(r8, qword_ptr(frame_, offsetof(ComponentNativeFrame, borrowed_values))));
            check(a_.test(r8,r8)); check(a_.jz(owned));
            check(a_.mov(r8,qword_ptr(r8,static_cast<std::int32_t>(id*sizeof(std::uint64_t)))));
            check(a_.test(r8,r8)); check(a_.jz(owned));
            check(a_.mov(r8,qword_ptr(r8)));
            check(a_.movq(reg,r8));
            check(a_.jmp(done));
            bind(owned);
            check(a_.movq(reg, qword_ptr(words_, static_cast<std::int32_t>(value.offset * 8))));
            bind(done);
        } else {
            check(a_.movq(reg, qword_ptr(words_, static_cast<std::int32_t>(value.offset * 8))));
        }
    }
    void store_float(std::uint32_t id, const Vec& reg,
                     const CheckedComponentProgram::FunctionLayout& layout) {
        const auto& value = layout.frame->ranges().values[id];
        check(a_.movq(qword_ptr(words_, static_cast<std::int32_t>(value.offset * 8)), reg));
        check(a_.mov(byte_ptr(initialized_, id), 1));
    }
    void advance(std::uint32_t instruction, std::uint32_t block_end) {
        check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)), instruction + 1));
        complete_opcode();
        const auto* region = trace_region(instruction);
        if (region && instruction + 1 == region->first_instruction + region->instruction_count)
            trace_complete();
        (void)block_end;
        check(a_.jmp(dispatch_));
    }
    void observe_backedge(std::uint32_t source, std::uint32_t target) {
        // Reverse edges are advisory only; the checked owner validates the
        // identities and the trace builder proves the region before publish.
        // Preserve all live caller-saved state across the C++ callback; the
        // next dispatch still owns the exact checked cursor and budget.
        check(a_.push(cursor_)); check(a_.push(control_)); check(a_.push(words_));
        check(a_.push(initialized_)); check(a_.push(remaining_));
        const auto done = a_.new_label();
        check(a_.xor_(eax, eax));
        check(a_.mov(value_, qword_ptr(frame_, offsetof(ComponentNativeFrame, observe_backedge))));
        check(a_.test(value_, value_)); check(a_.je(done));
        check(a_.mov(rdi, qword_ptr(frame_, offsetof(ComponentNativeFrame, helper_context))));
        check(a_.mov(esi, source)); check(a_.mov(edx, target));
        check(a_.call(value_)); bind(done);
        check(a_.pop(remaining_)); check(a_.pop(initialized_)); check(a_.pop(words_));
        check(a_.pop(control_)); check(a_.pop(cursor_));
        const auto continue_execution = a_.new_label();
        check(a_.test(eax, eax)); check(a_.jz(continue_execution));
        // The branch's unit was charged before this safe point, but its cursor
        // has not been published. Refund it so resume executes the edge once.
        check(a_.add(remaining_, 1)); check(a_.jmp(yield_));
        bind(continue_execution);
    }
    bool scalar(std::uint32_t id, const CheckedComponentProgram::FunctionLayout& layout) {
        if (id >= layout.frame->ranges().values.size()) {
            return false;
        }
        const auto& shape = layout.frame->owner()->layouts()[layout.frame->ranges().values[id].shape];
        if (shape.kind != ValueLayoutKind::Scalar || shape.words != 1) {
            return false;
        }
        return true;
    }
    bool checked_operation(std::uint32_t instruction,
                            const CheckedComponentProgram::FunctionLayout& layout,
                            Label dispatch_done) {
        if (!allow_operation_pointers_ || instruction >= layout.operations.size()) return false;
        const auto& operation = layout.operations[instruction];
        if (trace_operation_ && !operation.nonallocating()) return false;
        if (operation.frame() != layout.frame.get() || operation.instruction() != instruction) return false;
        budget();
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                     static_cast<unsigned>(operation.requires_allocation()
                         ? ComponentNativeHandoffReason::Capacity : ComponentNativeHandoffReason::Operation)));
        check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, remaining)), remaining_));
        check(a_.push(frame_)); check(a_.push(cursor_)); check(a_.push(control_));
        check(a_.push(words_)); check(a_.push(initialized_));
        check(a_.mov(rdi, qword_ptr(frame_, offsetof(ComponentNativeFrame, helper_context))));
        if (serialized_) {
            check(a_.align(asmjit::AlignMode::kCode, 4));
            const auto patch_offset = static_cast<std::uint32_t>(a_.offset());
            check(a_.movabs(rsi, std::uint64_t{0}));
            for (unsigned padding=0; padding!=6; ++padding) check(a_.nop());
            operation_relocations_.push_back({patch_offset, instruction});
        } else check(a_.mov(rsi, reinterpret_cast<std::uint64_t>(&operation)));
        check(a_.mov(value_, qword_ptr(frame_, offsetof(ComponentNativeFrame, synchronous_operation))));
        const auto no_helper = a_.new_label(), result = a_.new_label();
        const auto success = a_.new_label(), declined = a_.new_label();
        check(a_.test(value_, value_)); check(a_.jz(no_helper));
        check(a_.call(value_));
        jump(result);
        bind(no_helper);
        check(a_.mov(eax, static_cast<unsigned>(ComponentNativeHelperStatus::Handoff)));
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                     static_cast<unsigned>(ComponentNativeHandoffReason::OperationHelperMissing)));
        bind(result);
        check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
        check(a_.pop(cursor_)); check(a_.pop(frame_));
        check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
        check(a_.cmp(eax, static_cast<unsigned>(ComponentNativeHelperStatus::Success))); check(a_.je(success));
        check(a_.cmp(eax, static_cast<unsigned>(ComponentNativeHelperStatus::Handoff))); check(a_.je(declined));
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                     static_cast<unsigned>(ComponentNativeExit::HelperRejected)));
        // A rejected helper is terminal for this native invocation. The owner
        // propagates its existing checked error/exception without advancing.
        jump(dispatch_done);
        bind(declined);
        check(a_.add(remaining_, 1));
        jump(handoff_);
        bind(success);
        advance(instruction, 0);
        return true;
    }

    bool indexed_operation(std::uint32_t instruction, std::uint32_t block_end,
        const CheckedComponentProgram::FunctionLayout& layout, std::size_t callback,
        ComponentNativeHandoffReason declined_reason, Label dispatch_done,
        bool permits_activation, std::optional<std::uint32_t> target = {}) {
        if (trace_operation_ || instruction >= layout.operations.size()) return false;
        const auto& operation = layout.operations[instruction];
        if (operation.frame() != layout.frame.get() || operation.instruction() != instruction) return false;
        budget();
        check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, remaining)), remaining_));
        const auto no_helper=a_.new_label(), success=a_.new_label(), handoff=a_.new_label();
        const auto activation=a_.new_label(), rejected=a_.new_label();
        check(a_.push(frame_)); check(a_.push(cursor_)); check(a_.push(control_));
        check(a_.push(words_)); check(a_.push(initialized_));
        check(a_.mov(rdi, qword_ptr(frame_, offsetof(ComponentNativeFrame, helper_context))));
        check(a_.mov(esi, instruction));
        if (target) check(a_.mov(edx, *target));
        check(a_.mov(value_, qword_ptr(frame_, static_cast<std::int32_t>(callback))));
        check(a_.test(value_, value_)); check(a_.jz(no_helper));
        check(a_.call(value_));
        check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
        check(a_.pop(cursor_)); check(a_.pop(frame_));
        check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
        check(a_.cmp(eax, static_cast<unsigned>(ComponentNativeHelperStatus::Success))); check(a_.je(success));
        check(a_.cmp(eax, static_cast<unsigned>(ComponentNativeHelperStatus::Handoff))); check(a_.je(handoff));
        if (permits_activation) {
            check(a_.cmp(eax, static_cast<unsigned>(ComponentNativeHelperStatus::Activation))); check(a_.je(activation));
            check(a_.cmp(eax, static_cast<unsigned>(ComponentNativeHelperStatus::CallActivation))); check(a_.je(activation));
        }
        jump(rejected);
        bind(no_helper);
        check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
        check(a_.pop(cursor_)); check(a_.pop(frame_));
        check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
        check(a_.add(remaining_, 1));
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                     static_cast<unsigned>(ComponentNativeHandoffReason::OperationHelperMissing)));
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                     static_cast<unsigned>(ComponentNativeExit::Handoff)));
        jump(dispatch_done);
        bind(handoff);
        check(a_.add(remaining_, 1));
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)), static_cast<unsigned>(declined_reason)));
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)), static_cast<unsigned>(ComponentNativeExit::Handoff)));
        jump(dispatch_done);
        bind(activation);
        // The owner installed the child and its exact parent continuation.
        // Do not execute a caller suffix or invent a managed return value.
        complete_opcode();
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)), static_cast<unsigned>(ComponentNativeExit::Continue)));
        jump(dispatch_done);
        bind(rejected);
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)), static_cast<unsigned>(ComponentNativeExit::HelperRejected)));
        jump(dispatch_done);
        bind(success);
        advance(instruction, block_end);
        return true;
    }

public:
    X86ComponentEmitter(asmjit::CodeHolder& code, std::string& error,
                        const ComponentTracePlan* trace = nullptr,
                        bool allow_operation_pointers = true,
                        bool serialized = false,
                        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {})
        : errors_(error, "x86 baseline encoding"), a_(), error_(error),
          candidate_memory_(std::move(candidate_memory)), trace_(trace),
          allow_operation_pointers_(allow_operation_pointers),
          serialized_(serialized),
          operation_relocations_(ComponentCandidateAllocator<OperationRelocation>{candidate_memory_}),
          transfer_relocations_(ComponentCandidateAllocator<TransferRelocation>{candidate_memory_}) {
        a_.set_error_handler(&errors_);
        check(code.attach(&a_));
    }
    std::uint64_t removed_loads() const noexcept { return removed_loads_; }
    std::string eligibility() const {
        return "cursor.supported" + std::to_string(supported_operations_) +
            ".handoff" + std::to_string(unsupported_operations_);
    }
    const auto& operation_relocations() const noexcept { return operation_relocations_; }
    const auto& transfer_relocations() const noexcept { return transfer_relocations_; }

    DirectFunctionRange emit(const CheckedFunctionTables& body,
                             const CheckedComponentProgram::FunctionLayout& layout) {
        DirectFunctionRange range{a_.offset(), 0, candidate_memory_};
        handoff_ = a_.new_label();
        yield_ = a_.new_label();
        uninitialized_ = a_.new_label();
        invalid_ = a_.new_label();
        dispatch_ = a_.new_label();
        const auto unsupported = a_.new_label();

        // The checked plan owns CFG and type admission. Native guards are
        // instruction-local; unsupported work returns the exact uncommitted
        // cursor, without suppressing a supported prefix or suffix.
        const auto dispatch_done = a_.new_label();
        check(a_.push(frame_));
        check(a_.sub(rsp, 8));
        check(a_.mov(frame_, rdi));
        check(a_.mov(cursor_, rsi));
        check(a_.mov(control_, rdx));
        check(a_.mov(words_, qword_ptr(frame_, offsetof(ComponentNativeFrame, words))));
        check(a_.mov(initialized_, qword_ptr(frame_, offsetof(ComponentNativeFrame, initialized))));
        check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
        check(a_.test(remaining_, remaining_));
        check(a_.jz(yield_));
        const auto block_ready = a_.new_label();
        CandidateVector<Label> block_entries{ComponentCandidateAllocator<Label>{candidate_memory_}};
        CandidateVector<Label> block_terms{ComponentCandidateAllocator<Label>{candidate_memory_}};
        CandidateVector<std::uint32_t> block_id_by_index(body.blocks.size(), UINT32_MAX,
            ComponentCandidateAllocator<std::uint32_t>{candidate_memory_});
        for (std::uint32_t id = 0; id < layout.block_indices.size(); ++id) {
            const auto index = layout.block_indices[id];
            if (index < block_id_by_index.size()) block_id_by_index[index] = id;
        }
        block_entries.reserve(body.blocks.size());
        block_terms.reserve(body.blocks.size());
        for (std::size_t i = 0; i < body.blocks.size(); ++i) {
            block_entries.push_back(a_.new_label());
            block_terms.push_back(a_.new_label());
        }
        bind(dispatch_);
        // Block entry uses the same checked transfer map and callback as the
        // interpreter. No native instruction copies a managed PHI value.
        for (std::size_t i = 0; i < body.blocks.size(); ++i) {
            if (block_id_by_index[i] == UINT32_MAX) {
                jump(invalid_);
                continue;
            }
            check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, block)), block_id_by_index[i]));
            check(a_.je(block_entries[i]));
        }
        jump(invalid_);
        for (std::size_t i = 0; i < body.blocks.size(); ++i) {
            bind(block_entries[i]);
            const auto& block = body.blocks[i];
            bool has_phi = false;
            const auto end = std::min<std::size_t>(body.instructions.size(),
                static_cast<std::size_t>(block.first_instruction) + block.instruction_count);
            for (std::size_t instruction = block.first_instruction; instruction < end; ++instruction) {
                if (body.instructions[instruction].opcode == VJ_CPP_OPCODE_PHI) { has_phi = true; break; }
            }
            const auto entered = a_.new_label();
            check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, entered)), 0));
            check(a_.jne(entered));
            if (has_phi) {
                const auto phi_done = a_.new_label();
                CandidateVector<std::pair<std::uint32_t, Label>> incoming_labels{
                    ComponentCandidateAllocator<std::pair<std::uint32_t, Label>>{candidate_memory_}};
                for (const auto& [predecessor, transfers] : layout.blocks[i].incoming) {
                    (void)transfers;
                    incoming_labels.emplace_back(predecessor, a_.new_label());
                }
                std::sort(incoming_labels.begin(), incoming_labels.end(),
                          [](const auto& left, const auto& right) { return left.first < right.first; });
                for (const auto& [predecessor, label] : incoming_labels) {
                    check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, predecessor)), predecessor));
                    check(a_.je(label));
                }
                jump(invalid_);
                for (const auto& [predecessor, label] : incoming_labels) {
                    bind(label);
                    budget();
                    const auto no_helper = a_.new_label();
                    const auto rejected = a_.new_label();
                    const auto handed_off = a_.new_label();
                    check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, remaining)), remaining_));
                    check(a_.push(frame_)); check(a_.push(cursor_)); check(a_.push(control_));
                    check(a_.push(words_)); check(a_.push(initialized_));
                    check(a_.mov(rdi, qword_ptr(frame_, offsetof(ComponentNativeFrame, helper_context))));
                    const auto& transfers = layout.blocks[i].incoming.at(predecessor);
                    if (serialized_) {
                        check(a_.align(asmjit::AlignMode::kCode, 4));
                        const auto patch_offset = static_cast<std::uint32_t>(a_.offset());
                        check(a_.movabs(rsi, std::uint64_t{0}));
                        for (unsigned padding = 0; padding != 6; ++padding) check(a_.nop());
                        transfer_relocations_.push_back({patch_offset, predecessor,
                            static_cast<std::uint32_t>(block.id)});
                    } else {
                        check(a_.mov(rsi, reinterpret_cast<std::uint64_t>(transfers.data())));
                    }
                    check(a_.mov(rdx, static_cast<std::uint64_t>(transfers.size())));
                    check(a_.mov(value_, qword_ptr(frame_, offsetof(ComponentNativeFrame, parallel_transfer))));
                    check(a_.test(value_, value_)); check(a_.jz(no_helper));
                    check(a_.call(value_));
                    check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
                    check(a_.pop(cursor_)); check(a_.pop(frame_));
                    check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
                    check(a_.test(eax, eax)); check(a_.je(phi_done));
                    check(a_.cmp(eax, static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff)));
                    check(a_.je(handed_off)); jump(rejected);
                    bind(handed_off);
                    check(a_.add(remaining_, 1));
                    check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                        static_cast<std::uint32_t>(ComponentNativeHandoffReason::Capacity)));
                    jump(handoff_);
                    bind(no_helper);
                    check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
                    check(a_.pop(cursor_)); check(a_.pop(frame_));
                    check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
                    check(a_.add(remaining_, 1)); jump(unsupported);
                    bind(rejected);
                    check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                        static_cast<std::uint32_t>(ComponentNativeExit::HelperRejected)));
                    jump(dispatch_done);
                }
                bind(phi_done);
                check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)),
                    layout.blocks[i].first_non_phi));
                check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, entered)), 1));
                jump(block_ready);
            }
            check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)),
                has_phi ? layout.blocks[i].first_non_phi : block.first_instruction));
            check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, entered)), 1));
            jump(block_ready);
            bind(entered);
            jump(block_ready);
        }
        bind(block_ready);
        const auto instruction_dispatch = a_.new_label();
        // A shared instruction offset can be one block's end and another
        // block's first instruction. Authenticate the block before its range.
        for (std::size_t i = 0; i < body.blocks.size(); ++i) {
            const auto next_block = a_.new_label();
            check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, block)), body.blocks[i].id));
            check(a_.jne(next_block));
            check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)),
                         layout.blocks[i].first_non_phi));
            check(a_.jb(invalid_));
            const auto end = body.blocks[i].first_instruction + body.blocks[i].instruction_count;
            check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)), end));
            check(a_.je(block_terms[i]));
            check(a_.ja(invalid_));
            jump(instruction_dispatch);
            bind(next_block);
        }
        jump(invalid_);
        bind(instruction_dispatch);
        CandidateVector<Label> entries(body.instructions.size(),
            ComponentCandidateAllocator<Label>{candidate_memory_});
        for (auto& label : entries) label = a_.new_label();
        for (std::uint32_t i = 0; i < body.instructions.size(); ++i) {
            check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)), i));
            check(a_.je(entries[i]));
        }
        jump(unsupported);

        for (std::uint32_t i = 0; i < body.instructions.size(); ++i) {
            bind(entries[i]);
            const auto& op = body.instructions[i];
            std::uint32_t block_end = static_cast<std::uint32_t>(body.instructions.size());
            for (const auto& block : body.blocks) {
                const auto end = static_cast<std::size_t>(block.first_instruction) + block.instruction_count;
                if (i >= block.first_instruction && i < end) {
                    block_end = static_cast<std::uint32_t>(end);
                    break;
                }
            }
            const auto* region = trace_region(i);
            const bool in_trace = region != nullptr;
            const auto trace_end = in_trace ? region->first_instruction + region->instruction_count : 0;
            if (in_trace) trace_entry(trace_end - i);
            trace_operation_ = in_trace;
            opcode_attempt_ = true;
            bool emitted = true;
            switch (op.opcode) {
            case VJ_CPP_OPCODE_BOOL_CONSTANT:
            case VJ_CPP_OPCODE_INT_CONSTANT:
            case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                if (!scalar(op.result, layout)) { emitted = false; break; }
                budget();
                check(a_.mov(value_, static_cast<std::uint64_t>(op.immediate)));
                store(op.result, value_, layout);
                advance(i, block_end);
                break;
            case VJ_CPP_OPCODE_LOAD_LOCAL:
            case VJ_CPP_OPCODE_STORE_LOCAL: {
                if (op.local_slot >= layout.shared_locals.size() || layout.shared_locals[op.local_slot]) {
                    emitted = false; break;
                }
                const auto source = op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ? layout.local_base + op.local_slot : op.left;
                const auto destination = op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ? op.result : layout.local_base + op.local_slot;
                const auto& ranges = layout.frame->ranges().values;
                if (source >= ranges.size() || destination >= ranges.size() ||
                    ranges[source].shape != ranges[destination].shape) { emitted = false; break; }
                const bool scalar_copy = scalar(source, layout) && scalar(destination, layout);
                budget();
                emitted = copy_value(layout, destination, source);
                if (emitted) {
                    if (scalar_copy && op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL) ++removed_loads_;
                    advance(i, block_end);
                }
                break;
            }
            case VJ_CPP_OPCODE_STRING_CONSTANT:
            case VJ_CPP_OPCODE_RECORD_PRIMITIVE:
            case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
                // The immutable plan carries type, publication and allocation
                // semantics. Keep managed words in the rooted checked slots;
                // the existing synchronous helper owns capacity and failure.
                if (i >= layout.operations.size() ||
                    layout.operations[i].kind() == ComponentOperationPlan::Kind::Boundary)
                    emitted = false;
                else emitted = checked_operation(i, layout, dispatch_done);
                break;
            case VJ_CPP_OPCODE_ADD_INT:
            case VJ_CPP_OPCODE_SUBTRACT_INT:
            case VJ_CPP_OPCODE_MULTIPLY_INT:
            case VJ_CPP_OPCODE_LESS_THAN_INT:
            case VJ_CPP_OPCODE_EQUAL_INT:
            case VJ_CPP_OPCODE_EQUAL_BOOL:
                if (!scalar(op.left, layout) || !scalar(op.right, layout) || !scalar(op.result, layout)) {
                    emitted = false; break;
                }
                budget(); load(op.left, value_, layout); load(op.right, right_, layout);
                if (op.opcode == VJ_CPP_OPCODE_ADD_INT) check(a_.add(value_, right_));
                else if (op.opcode == VJ_CPP_OPCODE_SUBTRACT_INT) check(a_.sub(value_, right_));
                else if (op.opcode == VJ_CPP_OPCODE_MULTIPLY_INT) check(a_.imul(value_, right_));
                else {
                    check(a_.cmp(value_, right_));
                    check(a_.sete(al));
                    if (op.opcode == VJ_CPP_OPCODE_LESS_THAN_INT) check(a_.setl(al));
                    check(a_.movzx(value_.r32(), al));
                }
                store(op.result, value_, layout); advance(i, block_end); break;
            case VJ_CPP_OPCODE_ADD_FLOAT:
            case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
            case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
            case VJ_CPP_OPCODE_DIVIDE_FLOAT:
            case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
            case VJ_CPP_OPCODE_EQUAL_FLOAT:
                if (!scalar(op.left, layout) || !scalar(op.right, layout) || !scalar(op.result, layout)) {
                    emitted = false; break;
                }
                budget();
                load_float(op.left, float_value_, layout);
                load_float(op.right, float_right_, layout);
                if (op.opcode == VJ_CPP_OPCODE_ADD_FLOAT) check(a_.addsd(float_value_, float_right_));
                else if (op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT) check(a_.subsd(float_value_, float_right_));
                else if (op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT) check(a_.mulsd(float_value_, float_right_));
                else if (op.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT) check(a_.divsd(float_value_, float_right_));
                else {
                    check(a_.ucomisd(float_value_, float_right_));
                    if (op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT) check(a_.setb(al));
                    else check(a_.sete(al));
                    // Unordered compares (NaN) are false for VJ's double
                    // comparison operators, just as they are in the checked
                    // evaluator.  CF/ZF alone would incorrectly accept NaN.
                    check(a_.setnp(sil));
                    check(a_.and_(al, sil));
                    check(a_.movzx(value_.r32(), al));
                    store(op.result, value_, layout);
                    advance(i, block_end);
                    break;
                }
                store_float(op.result, float_value_, layout);
                advance(i, block_end);
                break;
            case VJ_CPP_OPCODE_NEGATE_FLOAT:
                if (!scalar(op.left, layout) || !scalar(op.result, layout)) { emitted = false; break; }
                budget();
                load_float(op.left, float_value_, layout);
                check(a_.xorpd(float_right_, float_right_));
                check(a_.subsd(float_right_, float_value_));
                store_float(op.result, float_right_, layout);
                advance(i, block_end);
                break;
            case VJ_CPP_OPCODE_INT_TO_FLOAT:
                if (!scalar(op.left, layout) || !scalar(op.result, layout)) { emitted = false; break; }
                budget();
                load(op.left, value_, layout);
                check(a_.cvtsi2sd(float_value_, value_.r64()));
                store_float(op.result, float_value_, layout);
                advance(i, block_end);
                break;
            case VJ_CPP_OPCODE_FUNCTION_ID: {
                if (op.result >= layout.frame->ranges().values.size()) { emitted = false; break; }
                // Publish an authenticated callable through the frame helper;
                // this keeps function references out of raw native storage.
                budget();
                const auto no_helper = a_.new_label();
                const auto done = a_.new_label();
                const auto rejected = a_.new_label();
                check(a_.push(frame_)); check(a_.push(cursor_)); check(a_.push(control_));
                check(a_.push(words_)); check(a_.push(initialized_));
                check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, remaining)), remaining_));
                check(a_.mov(rdi, qword_ptr(frame_, offsetof(ComponentNativeFrame, helper_context))));
                check(a_.mov(esi, op.result));
                check(a_.mov(rdx, static_cast<std::uint64_t>(op.immediate)));
                check(a_.mov(value_, qword_ptr(frame_, offsetof(ComponentNativeFrame, publish_reference))));
                check(a_.test(value_, value_)); check(a_.jz(no_helper));
                check(a_.call(value_));
                check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
                check(a_.pop(cursor_)); check(a_.pop(frame_));
                check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
                check(a_.test(eax, eax)); check(a_.je(done)); jump(rejected);
                bind(no_helper);
                check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
                check(a_.pop(cursor_)); check(a_.pop(frame_));
                check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
                check(a_.add(remaining_, 1));
                jump(unsupported);
                bind(rejected);
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                            static_cast<std::uint32_t>(ComponentNativeExit::HelperRejected)));
                jump(dispatch_done);
                bind(done);
                advance(i, block_end);
                break;
            }
            case VJ_CPP_OPCODE_CALL_DIRECT:
            case VJ_CPP_OPCODE_CALL_INDIRECT:
            case VJ_CPP_OPCODE_MAKE_CLOSURE: {
                const bool direct=op.opcode==VJ_CPP_OPCODE_CALL_DIRECT;
                const bool closure=op.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE;
                if ((op.result!=UINT32_MAX || closure) && op.result>=layout.frame->ranges().values.size()) {
                    emitted=false; break;
                }
                const auto callback=direct?offsetof(ComponentNativeFrame,direct_call):
                    closure?offsetof(ComponentNativeFrame,closure_operation):offsetof(ComponentNativeFrame,indirect_call);
                const auto reason=direct?ComponentNativeHandoffReason::DirectCall:
                    closure?ComponentNativeHandoffReason::ClosureDeferred:ComponentNativeHandoffReason::IndirectCall;
                emitted=indexed_operation(i,block_end,layout,callback,reason,dispatch_done,!closure,
                    direct?std::optional<std::uint32_t>(op.target_function):std::nullopt);
                break;
            }
            case VJ_CPP_OPCODE_CALL_HOST: {
                const auto operation_index = static_cast<std::size_t>(&op - body.instructions.data());
                if (!allow_operation_pointers_ || operation_index >= layout.operations.size()) { emitted = false; break; }
                const auto& operation=layout.operations[operation_index];
                if (operation.frame()!=layout.frame.get() || operation.instruction()!=operation_index ||
                    (in_trace && !trace_host_call_admitted(operation,op.result))) { emitted = false; break; }
                // Keep checked operation owners separate from host effects:
                // only Boundary plans use the effect callback. Other host
                // operations stay with the synchronous operation owner, as on
                // the AArch64 emitter. Trace regions retain their stricter
                // nonallocating proof.
                const bool boundary = operation.kind() == ComponentOperationPlan::Kind::Boundary;
                budget();
                check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, remaining)), remaining_));
                check(a_.push(frame_)); check(a_.push(cursor_)); check(a_.push(control_));
                check(a_.push(words_)); check(a_.push(initialized_));
                check(a_.mov(rdi, qword_ptr(frame_, offsetof(ComponentNativeFrame, helper_context))));
                if (serialized_) {
                    check(a_.align(asmjit::AlignMode::kCode, 4));
                    const auto patch_offset = static_cast<std::uint32_t>(a_.offset());
                    check(a_.movabs(rsi, std::uint64_t{0}));
                    for (unsigned padding = 0; padding != 6; ++padding) check(a_.nop());
                    operation_relocations_.push_back({patch_offset, static_cast<std::uint32_t>(operation_index)});
                } else {
                    check(a_.mov(rsi, reinterpret_cast<std::uint64_t>(&layout.operations[operation_index])));
                }
                check(a_.mov(value_, qword_ptr(frame_, boundary
                    ? offsetof(ComponentNativeFrame, host_operation)
                    : offsetof(ComponentNativeFrame, synchronous_operation))));
                const auto no_helper = a_.new_label();
                check(a_.test(value_, value_)); check(a_.jz(no_helper));
                check(a_.call(value_));
                check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
                check(a_.pop(cursor_)); check(a_.pop(frame_));
                check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
                const auto success = a_.new_label();
                const auto handoff = a_.new_label();
                check(a_.cmp(eax, static_cast<std::uint32_t>(ComponentNativeHelperStatus::Success))); check(a_.je(success));
                check(a_.cmp(eax, static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff))); check(a_.je(handoff));
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                             static_cast<std::uint32_t>(ComponentNativeExit::HelperRejected)));
                jump(dispatch_done);
                bind(no_helper);
                check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
                check(a_.pop(cursor_)); check(a_.pop(frame_));
                check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
                check(a_.add(remaining_, 1));
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                             static_cast<std::uint32_t>(boundary
                                 ? ComponentNativeHandoffReason::HostHelperMissing
                                 : ComponentNativeHandoffReason::OperationHelperMissing)));
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                             static_cast<std::uint32_t>(ComponentNativeExit::Handoff)));
                jump(dispatch_done);
                bind(handoff);
                check(a_.add(remaining_, 1));
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                             static_cast<std::uint32_t>(boundary
                                 ? ComponentNativeHandoffReason::HostDeferred : operation.requires_allocation()
                                 ? ComponentNativeHandoffReason::Capacity : ComponentNativeHandoffReason::Operation)));
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                             static_cast<std::uint32_t>(ComponentNativeExit::Handoff)));
                jump(dispatch_done);
                bind(success);
                advance(i, block_end);
                break;
            }
            case VJ_CPP_OPCODE_LOAD_GLOBAL:
            case VJ_CPP_OPCODE_STORE_GLOBAL: {
                // The same module owner authenticates routes, roots and typed
                // publication in either direction. Stores have no result slot.
                const auto value=op.opcode==VJ_CPP_OPCODE_LOAD_GLOBAL?op.result:op.left;
                if(value>=layout.frame->ranges().values.size() || i>=layout.operations.size() ||
                    layout.operations[i].kind()!=ComponentOperationPlan::Kind::Boundary) {
                    emitted=false;break;
                }
                emitted=indexed_operation(i,block_end,layout,offsetof(ComponentNativeFrame,global_operation),
                    ComponentNativeHandoffReason::GlobalDeferred,dispatch_done,false);
                break;
            }
            case VJ_CPP_OPCODE_NEGATE_INT:
            case VJ_CPP_OPCODE_NOT_BOOL:
                if (!scalar(op.left, layout) || !scalar(op.result, layout)) { emitted = false; break; }
                budget(); load(op.left, value_, layout);
                if (op.opcode == VJ_CPP_OPCODE_NEGATE_INT) check(a_.neg(value_));
                else { check(a_.test(value_, value_)); check(a_.sete(al)); check(a_.movzx(value_.r32(), al)); }
                store(op.result, value_, layout); advance(i, block_end); break;
            default:
                emitted = false; break;
            }
            opcode_attempt_ = false;
            if (emitted) ++supported_operations_;
            else {
                ++unsupported_operations_;
                if (error_.empty()) jump(unsupported);
            }
        }

        trace_operation_ = false;
        for (std::size_t i = 0; i < body.blocks.size(); ++i) {
            bind(block_terms[i]);
            const auto& term = body.blocks[i].terminator;
            auto branch = [&](std::uint32_t target) {
                if (target >= layout.block_indices.size() || layout.block_indices[target] >= body.blocks.size()) {
                    jump(invalid_); return;
                }
                if (layout.block_indices[target] <= i)
                    observe_backedge(static_cast<std::uint32_t>(body.blocks[i].id), target);
                check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, predecessor)),
                            static_cast<std::uint32_t>(body.blocks[i].id)));
                check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, block)), target));
                check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, entered)), 0));
                jump(dispatch_);
            };
            if (term.kind == VJ_CPP_TERMINATOR_BRANCH) {
                budget();
                branch(term.first_block);
            } else if (term.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) {
                if (!scalar(term.value, layout)) { jump(unsupported); continue; }
                budget();
                load(term.value, value_, layout);
                const auto false_edge = a_.new_label();
                check(a_.test(value_, value_));
                check(a_.jz(false_edge));
                branch(term.first_block);
                bind(false_edge);
                branch(term.second_block);
            } else if (term.kind == VJ_CPP_TERMINATOR_RETURN) {
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                            static_cast<std::uint32_t>(ComponentNativeExit::Return)));
                jump(dispatch_done);
            } else {
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                            static_cast<std::uint32_t>(ComponentNativeHandoffReason::Terminator)));
                jump(handoff_);
            }
        }
        bind(unsupported);
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                     static_cast<std::uint32_t>(ComponentNativeHandoffReason::Operation)));
        jump(handoff_);
        bind(yield_);
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                     static_cast<std::uint32_t>(ComponentNativeExit::Yield)));
        jump(dispatch_done);
        bind(uninitialized_);
        // Every raw read follows one reservation and precedes any result write.
        check(a_.add(remaining_, 1));
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                     static_cast<std::uint32_t>(ComponentNativeExit::Uninitialized)));
        jump(dispatch_done);
        bind(invalid_);
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                     static_cast<std::uint32_t>(ComponentNativeExit::InvalidCursor)));
        jump(dispatch_done);
        bind(handoff_);
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                     static_cast<std::uint32_t>(ComponentNativeExit::Handoff)));
        bind(dispatch_done);
        check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, remaining)), remaining_));
        check(a_.add(rsp, 8));
        check(a_.pop(frame_));
        check(a_.ret());
        range.size = a_.offset() - range.offset;
        return range;
    }
};

} // namespace

class ComponentBaselineCode::Version {
public:
    std::unique_ptr<DirectCodeAllocation> allocation;
    std::shared_ptr<const std::uint8_t> identity;
    std::shared_ptr<const CheckedComponentProgram> program;
    std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan;
    std::uint32_t function = 0;
    std::uintptr_t entry = 0;
    std::uint64_t removed_loads = 1;
    std::shared_ptr<const ComponentTracePlan> trace;
};
const CheckedComponentProgram::FunctionPlan* ComponentBaselineCode::version_plan(const Version& version) noexcept {
    return version.plan.get();
}
struct ComponentBaselineCode::Storage {
    // Keeps the executable entries and their unwind registrations alive.
    std::shared_ptr<const ComponentBaselineCode> shared_base;
    bool eager = false;
    struct Slot {
        std::unique_ptr<DirectCodeAllocation> allocation;
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan;
        std::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>, ComponentCandidateAllocator<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>>> relocation_plans;
        std::atomic<std::uintptr_t> entry{0};
        std::atomic<const Version*> optimized_version{nullptr};
        std::atomic<const Version*> trace_version{nullptr};
        // Versions stay owned by this checked-program generation. Dispatch
        // reads only the raw pointer; Storage is destroyed after all readers
        // release their ComponentBaselineCode generation owner.
        std::vector<std::shared_ptr<const Version>, ComponentCandidateAllocator<std::shared_ptr<const Version>>> retained_versions;

        explicit Slot(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : relocation_plans(ComponentCandidateAllocator<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>>{memory}),
              retained_versions(ComponentCandidateAllocator<std::shared_ptr<const Version>>{std::move(memory)}) {}
        // The fixed function catalog is sized before publication; moving is
        // construction-only, so published slots never relocate.
        Slot(const Slot&) = delete;
        Slot& operator=(const Slot&) = delete;
        Slot(Slot&& other) noexcept
            : allocation(std::move(other.allocation)),
              plan(std::move(other.plan)), relocation_plans(std::move(other.relocation_plans)),
              entry(other.entry.load(std::memory_order_relaxed)),
              optimized_version(other.optimized_version.load(std::memory_order_relaxed)),
              trace_version(other.trace_version.load(std::memory_order_relaxed)),
              retained_versions(std::move(other.retained_versions)) {}
    };
    std::unique_ptr<DirectCodeMemory> memory;
    std::vector<Slot, ComponentCandidateAllocator<Slot>> functions;
    explicit Storage(std::shared_ptr<ComponentCandidateMemory> memory)
        : functions(ComponentCandidateAllocator<Slot>{std::move(memory)}) {}
    mutable std::mutex mutex;
    VjCppStartupTraceEventFn trace = nullptr;
    void* trace_context = nullptr;
};

ComponentBaselineCode::ComponentBaselineCode(std::shared_ptr<const CheckedComponentProgram> program)
    : program_(std::move(program)), identity_(component_candidate_make_shared<const std::uint8_t>(program_->candidate_memory_owner(), 0)),
      storage_(std::allocate_shared<Storage>(ComponentCandidateAllocator<Storage>{program_->candidate_memory_owner()},
          program_->candidate_memory_owner())) {}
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
ComponentBaselineCode::~ComponentBaselineCode() = default;

bool ComponentBaselineCode::ensure_compiled(std::uint32_t function, std::string& error) const {
    error.clear();
    if (function >= program_->functions().size()) { error = "x86 component function is outside its checked program"; return false; }
    auto& slot = storage_->functions[function];
    if (slot.entry.load(std::memory_order_acquire)) return true;
    std::lock_guard lock(storage_->mutex);
    if (slot.entry.load(std::memory_order_relaxed)) return true;
    auto plan_owner=program_->function_plan(function,error);
    if (!plan_owner) return false;
    auto body = plan_owner->body_owner;
    if (!body) { error = "x86 component has no executable body"; return false; }
    const auto started = storage_->trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    CandidateCodeHolder candidate_code(program_->candidate_memory_owner());
    auto& code = candidate_code.get();
    if (native_code_error(code.init(storage_->memory->environment()), "x86 assembler initialization", error)) return false;
    const auto& plan = *plan_owner;
    X86ComponentEmitter emitter(code, error, nullptr, true, false,
        program_->candidate_memory_owner());
    const auto range = emitter.emit(*body, plan);
    if (!error.empty()) return false;
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.eligibility.") +
            emitter.eligibility() + ".f" + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(), 0.0);
    }
    auto allocation = storage_->memory->admit(code, std::span<const DirectFunctionRange>(&range, 1), error);
    if (!allocation || allocation->entries().size() != 1) { if (error.empty()) error = "x86 component admission failed"; return false; }
    const auto entry = allocation->entries().front();
    slot.allocation = std::move(allocation);
    slot.plan = std::move(plan_owner);
    // Publish the callable only after its owning allocation is installed.
    // Readers that acquire this entry then observe a live executable mapping.
    slot.entry.store(entry, std::memory_order_release);
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.compile.f") + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(),
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
    }
    return true;
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::compile(std::shared_ptr<const CheckedComponentProgram> program, std::string& error, VjCppStartupTraceEventFn trace, void* trace_context, bool eager) {
    error.clear(); if (!program) { error = "x86 component baseline requires an immutable checked program"; return {}; }
    auto memory = DirectCodeMemory::create(error, program->candidate_memory_owner()); if (!memory) return {};
    auto owner = create_owner(std::move(program));
    owner->storage_->memory = std::move(memory);
    owner->storage_->functions.reserve(owner->program_->functions().size());
    for (std::size_t i=0; i<owner->program_->functions().size(); ++i)
        owner->storage_->functions.emplace_back(owner->program_->candidate_memory_owner());
    owner->storage_->trace = trace;
    owner->storage_->trace_context = trace_context;
    if (owner->storage_->functions.empty()) { error = "x86 component baseline requires an admitted function"; return {}; }
    if (eager) {
        for (std::uint32_t i = 0; i < owner->storage_->functions.size(); ++i)
            if (!owner->ensure_compiled(i, error)) return {};
        owner->storage_->eager = true;
    }
    return owner;
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::create_worker_catalog(
    std::shared_ptr<const ComponentBaselineCode> shared_base, std::string& error,
    VjCppStartupTraceEventFn trace, void* trace_context) {
    error.clear();
    if (!shared_base || !shared_base->storage_->eager) {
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
        slot.plan = source.plan;
        slot.entry.store(entry, std::memory_order_relaxed);
    }
    storage.shared_base = std::move(shared_base);
    return worker;
}

std::shared_ptr<const ComponentBaselineCode::Version> ComponentBaselineCode::prepare_version(
    std::uint32_t function, std::string& error, std::shared_ptr<const ComponentTracePlan> trace) const {
    error.clear();
    if (trace && (trace->program().get() != program_.get() || trace->function() != function ||
                  trace->instruction_count() < 1)) {
        error = "x86 trace differs from its checked generation"; return {};
    }
    if (function >= program_->functions().size()) {
        error = "x86 version function is outside its checked generation"; return {};
    }
    auto plan_owner=program_->function_plan(function,error);
    if (!plan_owner) return {};
    if(trace && trace->function_plan()!=plan_owner){error="x86 trace plan is stale";return {};}
    auto body = plan_owner->body_owner;
    if (!body) { error = "x86 version has no executable body"; return {}; }
    // A language call is a full activation boundary.  It is safe for a
    // function to contain a managed call outside the selected trace region:
    // the ordinary emitter keeps that instruction on the checked/native
    // helper boundary. Reject only a malformed trace plan that places the
    // call itself inside the specialized region.
    if (trace) {
        const auto in_trace = [&](std::size_t instruction) {
            for (const auto& region : trace->regions())
                if (instruction >= region.first_instruction &&
                    instruction - region.first_instruction < region.instruction_count)
                    return true;
            return false;
        };
        for (std::size_t instruction = 0; instruction < body->instructions.size(); ++instruction) {
            const auto opcode = body->instructions[instruction].opcode;
            if (in_trace(instruction) &&
                (opcode == VJ_CPP_OPCODE_CALL_DIRECT || opcode == VJ_CPP_OPCODE_CALL_INDIRECT)) {
                error = "x86 trace region crosses a managed call boundary";
                return {};
            }
        }
    }
    std::lock_guard lock(storage_->mutex);
    const auto started = storage_->trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    CandidateCodeHolder candidate_code(program_->candidate_memory_owner());
    auto& code = candidate_code.get();
    if (native_code_error(code.init(storage_->memory->environment()), "x86 version assembler initialization", error)) return {};
    const auto& plan = *plan_owner;
    X86ComponentEmitter emitter(code, error, trace.get(), true, false,
        program_->candidate_memory_owner());
    const auto range = emitter.emit(*body, plan);
    if (!error.empty()) return {};
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-version.eligibility.") +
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
    if (!trace && !emitter.removed_loads() && !has_scalar_candidate) {
        error = "optimizing version has no profitable scalar reuse";
        return {};
    }
    auto allocation = storage_->memory->admit(code, std::span<const DirectFunctionRange>(&range, 1), error);
    if (!allocation || allocation->entries().size() != 1) {
        if (error.empty()) error = "x86 version admission failed"; return {};
    }
    auto version = component_candidate_make_shared<Version>(program_->candidate_memory_owner());
    version->allocation = std::move(allocation);
    version->identity = identity_; version->program = program_; version->function = function;
    version->plan = std::move(plan_owner);
    version->entry = version->allocation->entries().front();
    version->removed_loads = emitter.removed_loads() ? emitter.removed_loads() : (has_scalar_candidate ? 1 : 0);
    version->trace = std::move(trace);
    if (storage_->trace) {
        const auto phase = std::string(trace ? "cpp.component-trace.compile.f" : "cpp.component-optimized.compile.f") + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(),
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
    }
    return version;
}
bool ComponentBaselineCode::publish_version(std::uint32_t function,
    std::shared_ptr<const Version> version, bool* retryable) const noexcept {
    if (retryable) *retryable = false;
    if (!version || function >= storage_->functions.size() || version->identity.get() != identity_.get() ||
        version->program.get() != program_.get() || version->function != function) return false;
    auto& slot = storage_->functions[function];
    std::lock_guard lock(storage_->mutex);
    if(!program_->is_current_function_plan(function,version->plan.get()))return false;
    auto& published = version->trace ? slot.trace_version : slot.optimized_version;
    try {
        if (std::find_if(slot.retained_versions.begin(), slot.retained_versions.end(),
                [&](const auto& retained) { return retained.get() == version.get(); }) ==
            slot.retained_versions.end()) {
            if(slot.retained_versions.size()>=16)return false;
            slot.retained_versions.push_back(version);
        }
    } catch (const std::bad_alloc&) {
        if (retryable) *retryable = true;
        return false;
    } catch (...) {
        return false;
    }
    published.store(version.get(), std::memory_order_release);
    return true;
}
std::uint64_t ComponentBaselineCode::removed_scalar_loads(std::uint32_t function) const noexcept {
    if (function >= storage_->functions.size()) return 0;
    const auto* version = storage_->functions[function].optimized_version.load(std::memory_order_acquire);
    return version ? version->removed_loads : 0;
}
std::optional<ComponentNativeImage> ComponentBaselineCode::emit_image(std::shared_ptr<const CheckedComponentProgram> program, std::string& error) {
    error.clear(); if (!program || program->functions().empty()) { error = "x86 component image requires an admitted checked program"; return std::nullopt; }
    auto memory = DirectCodeMemory::create(error, program->candidate_memory_owner()); if (!memory) return std::nullopt;
    const auto candidate_memory = program->candidate_memory_owner();
    ComponentNativeImage image{candidate_memory}; image.functions.reserve(program->functions().size());
    for (std::uint32_t function = 0; function < program->functions().size(); ++function) {
        auto plan_owner=program->function_plan(function,error);
        if (!plan_owner) return std::nullopt;
        auto body = plan_owner->body_owner;
        if (!body) { error = "x86 component image has no executable body"; return std::nullopt; }
        CandidateCodeHolder candidate_code(program->candidate_memory_owner());
        auto& code = candidate_code.get();
        if (native_code_error(code.init(memory->environment()), "x86 image assembler initialization", error)) return std::nullopt;
        const auto& plan = *plan_owner;
        X86ComponentEmitter emitter(code, error, nullptr, true, true,
            program->candidate_memory_owner());
        const auto range = emitter.emit(*body, plan);
        if (!error.empty()) return std::nullopt;
        if (native_code_error(code.flatten(), "x86 image layout", error) ||
            native_code_error(code.resolve_cross_section_fixups(), "x86 image fixup", error) ||
            code.has_unresolved_fixups()) {
            if (error.empty()) error = "x86 image contains unresolved fixups";
            return std::nullopt;
        }
        const auto size = code.code_size();
        if (!size || size > UINT32_MAX) { error = "x86 component image function is empty or oversized"; return std::nullopt; }
        ComponentNativeImageFunction f{candidate_memory};
        f.code.resize(size);
        if (native_code_error(code.copy_flattened_data(f.code.data(), size,
                asmjit::CopySectionFlags::kPadSectionBuffer), "x86 image copy", error)) return std::nullopt;
        for (const auto& relocation : emitter.operation_relocations()) {
            if (relocation.code_offset > size || 16 > size - relocation.code_offset) {
                error = "x86 image operation relocation is outside emitted code";
                return std::nullopt;
            }
            f.relocations.push_back(ComponentNativeImageRelocation{
                relocation.code_offset, ComponentNativeImageRelocationKind::Operation,
                function, relocation.operation, 0});
        }
        for (const auto& relocation : emitter.transfer_relocations()) {
            if (relocation.code_offset > size || 16 > size - relocation.code_offset ||
                relocation.block_id >= plan.block_indices.size() ||
                plan.block_indices[relocation.block_id] >= plan.blocks.size()) {
                error = "x86 image transfer relocation is outside emitted code or its checked plan";
                return std::nullopt;
            }
            const auto& incoming = plan.blocks[plan.block_indices[relocation.block_id]].incoming;
            const auto edge = incoming.find(relocation.predecessor);
            if (edge == incoming.end() || edge->second.empty()) {
                error = "x86 image transfer relocation has no admitted predecessor edge";
                return std::nullopt;
            }
            f.relocations.push_back(ComponentNativeImageRelocation{
                relocation.code_offset, ComponentNativeImageRelocationKind::Transfer,
                function, relocation.predecessor, relocation.block_id});
        }
        image.functions.push_back(std::move(f));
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
    return load_image(std::move(program), *image, error, trace, trace_context);
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::load_image(std::shared_ptr<const CheckedComponentProgram> program, const ComponentNativeImage& image, std::string& error, VjCppStartupTraceEventFn, void*) {
    error.clear(); if (!program || image.emitter_version != ComponentNativeImage::current_emitter_version || image.functions.size() != program->functions().size()) { error = "x86 component image does not match its checked program"; return {}; }
    auto memory = DirectCodeMemory::create(error, program->candidate_memory_owner()); if (!memory) return {};
    auto owner = create_owner(std::move(program)); owner->storage_->memory = std::move(memory);
    owner->storage_->functions.reserve(owner->program_->functions().size());
    for (std::size_t i=0; i<owner->program_->functions().size(); ++i)
        owner->storage_->functions.emplace_back(owner->program_->candidate_memory_owner());
    for (std::uint32_t function = 0; function < image.functions.size(); ++function) {
        const auto& source = image.functions[function];
        auto& slot = owner->storage_->functions[function];
        slot.plan=owner->program_->function_plan(function,error);
        if(!slot.plan)return {};
        if (source.code.empty() || !source.cfi.empty()) { error = "x86 component image contains unsupported CFI"; return {}; }
        std::vector<DirectPointerPatch, ComponentCandidateAllocator<DirectPointerPatch>> patches{
            ComponentCandidateAllocator<DirectPointerPatch>{owner->program_->candidate_memory_owner()}};
        patches.reserve(source.relocations.size());
        try {
            slot.relocation_plans.reserve(source.relocations.size());
        } catch (const std::bad_alloc&) {
            error = "x86 component image relocation allocation failed";
            return {};
        }
        for (const auto& relocation : source.relocations) {
            if (relocation.function >= owner->program_->functions().size()) {
                error = "x86 component image contains an unsupported relocation"; return {};
            }
            const auto target_owner=relocation.function==function ? slot.plan : owner->program_->function_plan(relocation.function,error);
            if(!target_owner)return {};
            slot.relocation_plans.push_back(target_owner);
            const auto& target = *target_owner;
            std::uintptr_t address = 0;
            if (relocation.kind == ComponentNativeImageRelocationKind::Operation) {
                if (relocation.index >= target.operations.size()) {
                    error = "x86 component image operation relocation is outside its checked plan"; return {};
                }
                address = reinterpret_cast<std::uintptr_t>(&target.operations[relocation.index]);
            } else if (relocation.kind == ComponentNativeImageRelocationKind::Transfer) {
                if(relocation.auxiliary>=target.block_indices.size() ||
                    target.block_indices[relocation.auxiliary]>=target.blocks.size()){
                    error="x86 component image transfer relocation has an invalid block";return {};
                }
                const auto& incoming = target.blocks[target.block_indices[relocation.auxiliary]].incoming;
                const auto edge = incoming.find(relocation.index);
                if (edge == incoming.end() || edge->second.empty()) {
                    error = "x86 component image transfer relocation has no admitted edge"; return {};
                }
                address = reinterpret_cast<std::uintptr_t>(edge->second.data());
            } else {
                error = "x86 component image contains an unsupported relocation"; return {};
            }
            patches.push_back({relocation.code_offset,
                               address,
                               1, 1});
        }
        DirectFunctionRange range{0, source.code.size(), owner->program_->candidate_memory_owner()};
        auto allocation = owner->storage_->memory->admit_serialized(source.code, std::span<const DirectFunctionRange>(&range, 1), patches, error); if (!allocation || allocation->entries().size() != 1) { if (error.empty()) error = "x86 component image admission failed"; return {}; }
        const auto entry = allocation->entries().front();
        slot.allocation = std::move(allocation);
        slot.entry.store(entry, std::memory_order_release);
    }
    owner->storage_->eager = true;
    return owner;
}

bool ComponentBaselineCode::run(std::uint32_t function, ComponentNativeFrame& frame, ComponentNativeCursor& cursor, ComponentNativeControl& control, std::string& error,
    ComponentNativeEntryTier tier,const CheckedComponentProgram::FunctionPlan& active_plan) const {
    if (!ensure_compiled(function, error)) return false;
    const auto& slot = storage_->functions[function];
    const auto* version = tier == ComponentNativeEntryTier::Trace
        ? slot.trace_version.load(std::memory_order_acquire)
        : (tier == ComponentNativeEntryTier::Baseline ? nullptr
            : slot.optimized_version.load(std::memory_order_acquire));
    const auto owner=version ? version->plan : slot.plan;
    if(!owner || owner.get()!=&active_plan){
        control.exit=ComponentNativeExit::Handoff;
        control.reserved=static_cast<std::uint32_t>(ComponentNativeHandoffReason::PlanMismatch);
        control.trace_suffix=0;
        return true;
    }
    const auto& ranges = owner->frame->ranges();
    if (frame.word_count != ranges.words || frame.value_count != ranges.values.size() ||
        (frame.word_count && !frame.words) || (frame.value_count && !frame.initialized)) {
        error = "x86 component baseline frame differs from its exact layout";
        return false;
    }
    using Entry = void (*)(ComponentNativeFrame*, ComponentNativeCursor*, ComponentNativeControl*) noexcept;
    const auto entry = version ? version->entry :
        storage_->functions[function].entry.load(std::memory_order_acquire);
    control.trace_suffix = 0;
    if (version && version->trace && frame.trace_attempt) frame.trace_attempt(frame.helper_context);
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.invoke.before.f") + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(), 0.0);
    }
    reinterpret_cast<Entry>(entry)(&frame, &cursor, &control);
    if (version && version->trace && frame.trace_exit) frame.trace_exit(frame.helper_context, control.exit);
    // Trace completion is reported only by the emitted region epilogue.  A
    // handoff, yield, invalid cursor, or helper rejection may have consumed
    // part of a region. Committed prefix work remains charged native quantum;
    // only a successfully completed suffix receives completed-trace credit.
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.invoke.after.f") + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(), 0.0);
    }
    return true;
}
std::size_t ComponentBaselineCode::code_bytes() const noexcept {
    std::lock_guard lock(storage_->mutex);
    std::size_t total = 0;
    for (const auto& slot : storage_->functions) {
        if (slot.allocation) total += slot.allocation->size();
        for (const auto& version : slot.retained_versions)
            if (version && version->allocation) total += version->allocation->size();
    }
    return total;
}

} // namespace vj::engine::cpp
