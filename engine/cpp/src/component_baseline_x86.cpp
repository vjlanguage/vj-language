#include "native_code_status.hpp"
#include "vj/component_baseline_code.hpp"
#include "vj/component_job_operations.hpp"
#include "vj/component_trace_plan.hpp"
#include "direct_code_memory.hpp"

#include <asmjit/x86.h>
#include <algorithm>
#include <chrono>
#include <mutex>
#include <vector>

namespace vj::engine::cpp {
namespace {
using namespace asmjit::x86;
using Label = asmjit::Label;

class X86ComponentEmitter final {
    NativeCodeErrorHandler errors_;
    Assembler a_;
    std::string& error_;
    Label handoff_, yield_, uninitialized_, invalid_, dispatch_, terminal_;
    const ComponentTracePlan* trace_ = nullptr;
    bool trace_operation_ = false;
    std::uint64_t removed_loads_ = 0;
    const char* scalar_rejection_ = nullptr;

    // SysV caller-saved registers. The emitted code performs no calls, so it
    // does not need a frame; this keeps the entry ABI small and preserves the
    // checked scheduler as the ownership boundary for unsupported operations.
    static constexpr auto frame_ = r8;
    static constexpr auto cursor_ = r9;
    static constexpr auto control_ = r10;
    static constexpr auto words_ = r11;
    static constexpr auto initialized_ = rcx;
    static constexpr auto remaining_ = rdx;
    static constexpr auto value_ = rax;
    static constexpr auto right_ = rsi;

    void check(asmjit::Error status) {
        (void)native_code_error(status, "x86 baseline encoding", error_);
    }
    void bind(Label label) { check(a_.bind(label)); }
    void jump(Label label) { check(a_.jmp(label)); }
    void budget() {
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
        check(a_.mov(rsi, right_));
        check(a_.call(value_));
        check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, trace_suffix)), 0));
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
    void require(std::uint32_t id) {
        // The initialized/destination tables are indexed by checked value id;
        // only the component word array uses the payload offset.  Mixing the
        // two layouts can mark a different value or write past the flag table.
        check(a_.cmp(byte_ptr(initialized_, id), 0));
        check(a_.je(uninitialized_));
    }
    void load(std::uint32_t id, Gp reg, const CheckedComponentProgram::FunctionLayout& layout) {
        const auto& value = layout.frame->ranges().values[id];
        require(id);
        check(a_.mov(reg, qword_ptr(words_, static_cast<std::int32_t>(value.offset * 8))));
    }
    void store(std::uint32_t id, Gp reg, const CheckedComponentProgram::FunctionLayout& layout) {
        const auto& value = layout.frame->ranges().values[id];
        check(a_.mov(qword_ptr(words_, static_cast<std::int32_t>(value.offset * 8)), reg));
        check(a_.mov(byte_ptr(initialized_, id), 1));
    }
    void advance(std::uint32_t instruction, std::uint32_t block_end) {
        check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)), instruction + 1));
        const auto* region = trace_region(instruction);
        if (region && instruction + 1 == region->first_instruction + region->instruction_count)
            trace_complete();
        (void)block_end;
        check(a_.jmp(dispatch_));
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

public:
    X86ComponentEmitter(asmjit::CodeHolder& code, std::string& error,
                        const ComponentTracePlan* trace = nullptr)
        : errors_(error, "x86 baseline encoding"), a_(), error_(error), trace_(trace) {
        a_.set_error_handler(&errors_);
        check(code.attach(&a_));
    }
    std::uint64_t removed_loads() const noexcept { return removed_loads_; }
    const char* scalar_rejection() const noexcept { return scalar_rejection_; }

    DirectFunctionRange emit(const CheckedFunctionTables& body,
                             const CheckedComponentProgram::FunctionLayout& layout) {
        DirectFunctionRange range{a_.offset(), 0, {}};
        handoff_ = a_.new_label();
        yield_ = a_.new_label();
        uninitialized_ = a_.new_label();
        invalid_ = a_.new_label();
        dispatch_ = a_.new_label();
        terminal_ = a_.new_label();
        const auto unsupported = a_.new_label();

        // Native entry is enabled only for a closed, proof-friendly scalar
        // CFG.  Branches and bounded loops are safe because every iteration
        // consumes the shared scheduler quantum and every unsupported edge
        // returns through the checked cursor.  PHI nodes, calls, locals that
        // escape the frame, aggregate values, and host effects stay on the
        // checked path.  This widens baseline coverage without creating a
        // second ownership or deoptimization boundary.
        bool safe_scalar_leaf = !body.blocks.empty();
        const auto allowed = [](std::uint16_t opcode) {
            switch (opcode) {
            case VJ_CPP_OPCODE_BOOL_CONSTANT:
            case VJ_CPP_OPCODE_INT_CONSTANT:
            case VJ_CPP_OPCODE_FLOAT_CONSTANT:
            case VJ_CPP_OPCODE_ADD_INT:
            case VJ_CPP_OPCODE_SUBTRACT_INT:
            case VJ_CPP_OPCODE_MULTIPLY_INT:
            case VJ_CPP_OPCODE_LESS_THAN_INT:
            case VJ_CPP_OPCODE_EQUAL_INT:
            case VJ_CPP_OPCODE_EQUAL_BOOL:
            case VJ_CPP_OPCODE_LOAD_LOCAL:
            case VJ_CPP_OPCODE_STORE_LOCAL:
            case VJ_CPP_OPCODE_NEGATE_INT:
            case VJ_CPP_OPCODE_NOT_BOOL:
                return true;
            default:
                return false;
            }
        };
        const auto scalar_instruction = [&](const auto& op) {
            switch (op.opcode) {
            case VJ_CPP_OPCODE_BOOL_CONSTANT:
            case VJ_CPP_OPCODE_INT_CONSTANT:
            case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                return allowed(op.opcode) && scalar(op.result, layout);
            case VJ_CPP_OPCODE_NEGATE_INT:
            case VJ_CPP_OPCODE_NOT_BOOL:
                return allowed(op.opcode) && scalar(op.result, layout) && scalar(op.left, layout);
            case VJ_CPP_OPCODE_LOAD_LOCAL:
                return allowed(op.opcode) && op.local_slot < layout.shared_locals.size() &&
                    !layout.shared_locals[op.local_slot] && scalar(op.result, layout) &&
                    scalar(layout.local_base + op.local_slot, layout);
            case VJ_CPP_OPCODE_STORE_LOCAL:
                return allowed(op.opcode) && op.local_slot < layout.shared_locals.size() &&
                    !layout.shared_locals[op.local_slot] && scalar(op.left, layout) &&
                    scalar(layout.local_base + op.local_slot, layout);
            default:
                return allowed(op.opcode) && scalar(op.result, layout) &&
                    scalar(op.left, layout) && scalar(op.right, layout);
            }
        };
        for (const auto& block : body.blocks) {
            if (block.terminator.kind != VJ_CPP_TERMINATOR_BRANCH &&
                block.terminator.kind != VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH &&
                block.terminator.kind != VJ_CPP_TERMINATOR_RETURN) {
                scalar_rejection_ = "terminator";
                safe_scalar_leaf = false;
                break;
            }
            const auto end = std::min<std::size_t>(body.instructions.size(),
                static_cast<std::size_t>(block.first_instruction) + block.instruction_count);
            for (std::size_t index = block.first_instruction; index < end; ++index) {
                const auto& op = body.instructions[index];
                if (!scalar_instruction(op)) {
                    scalar_rejection_ = "opcode-or-shape";
                    safe_scalar_leaf = false;
                    break;
                }
            }
            if (!safe_scalar_leaf) break;
            if (block.terminator.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH &&
                !scalar(block.terminator.value, layout)) {
                scalar_rejection_ = "branch-value";
                safe_scalar_leaf = false;
                break;
            }
        }
        // A trace version is allowed to contain managed neighbors.  The
        // trace plan owns only its proof-bounded regions; every other
        // instruction remains an explicit checked handoff.  A baseline
        // version without a trace still requires the whole scalar CFG.
        if (!safe_scalar_leaf && !trace_) {
            check(a_.mov(control_, rdx));
            check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
            const auto no_budget = a_.new_label();
            check(a_.test(remaining_, remaining_));
            check(a_.jz(no_budget));
            check(a_.dec(remaining_));
            check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, remaining)), remaining_));
            check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                         static_cast<std::uint32_t>(ComponentNativeExit::Handoff)));
            check(a_.ret());
            bind(no_budget);
            check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                         static_cast<std::uint32_t>(ComponentNativeExit::Yield)));
            check(a_.ret());
            range.size = a_.offset() - range.offset;
            return range;
        }

        // Native baseline owns scalar CFG bodies. Calls, aggregate kernels,
        // host effects, and other unsupported operations still return through
        // the checked scheduler, while checked branch/loop edges remain in
        // this immutable frame so JIT promotion can execute real hot loops.
        // Entry arguments are frame, cursor, control under the existing ABI.
        check(a_.mov(frame_, rdi));
        check(a_.mov(cursor_, rsi));
        check(a_.mov(control_, rdx));
        check(a_.mov(words_, qword_ptr(frame_, offsetof(ComponentNativeFrame, words))));
        check(a_.mov(initialized_, qword_ptr(frame_, offsetof(ComponentNativeFrame, initialized))));
        check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
        check(a_.test(remaining_, remaining_));
        check(a_.jz(yield_));

        const auto dispatch_done = a_.new_label();
        const auto block_ready = a_.new_label();
        std::vector<Label> block_entries;
        std::vector<Label> block_terms;
        block_entries.reserve(body.blocks.size());
        block_terms.reserve(body.blocks.size());
        for (std::size_t i = 0; i < body.blocks.size(); ++i) {
            block_entries.push_back(a_.new_label());
            block_terms.push_back(a_.new_label());
        }
        bind(dispatch_);
        // Block entry, including PHI transfer, belongs to the checked loop.
        // A block without PHIs can be entered directly, while a block with a
        // PHI prefix must return to the checked cursor before native loads.
        for (std::size_t i = 0; i < body.blocks.size(); ++i) {
            check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, block)), body.blocks[i].id));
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
                std::vector<std::pair<std::uint32_t, Label>> incoming_labels;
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
                    for (const auto& transfer : layout.blocks[i].incoming.at(predecessor)) {
                        if (!scalar(transfer.source, layout) || !scalar(transfer.destination, layout)) {
                            jump(unsupported);
                            continue;
                        }
                        load(transfer.source, value_, layout);
                        store(transfer.destination, value_, layout);
                    }
                    jump(phi_done);
                }
                bind(phi_done);
            }
            check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)), block.first_instruction));
            check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, entered)), 1));
            jump(block_ready);
            bind(entered);
            jump(block_ready);
        }
        bind(block_ready);
        check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)),
                     static_cast<std::uint32_t>(body.instructions.size())));
        const auto safe_terminal = a_.new_label();
        if (safe_scalar_leaf) {
            // The safe subset has a single direct-return terminator.  Treat
            // the checked cursor's end as that terminator instead of routing
            // it through the generic unsupported-operation fallback.
            check(a_.je(safe_terminal));
        } else {
            check(a_.je(terminal_));
        }
        // Block-entry cursors are owned by the checked loop; leave them
        // untouched so the shared fallback can perform phi handling.
        check(a_.jae(unsupported));
        std::vector<Label> entries(body.instructions.size());
        for (auto& label : entries) label = a_.new_label();
        for (std::uint32_t i = 0; i < body.instructions.size(); ++i) {
            check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)), i));
            check(a_.je(entries[i]));
        }
        for (std::size_t i = 0; i < body.blocks.size(); ++i) {
            const auto end = body.blocks[i].first_instruction + body.blocks[i].instruction_count;
            check(a_.cmp(dword_ptr(cursor_, offsetof(ComponentNativeCursor, instruction)), end));
            check(a_.je(block_terms[i]));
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
            bool emitted = true;
            switch (op.opcode) {
            case VJ_CPP_OPCODE_BOOL_CONSTANT:
            case VJ_CPP_OPCODE_INT_CONSTANT:
            case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                budget();
                check(a_.mov(value_, static_cast<std::uint64_t>(op.immediate)));
                if (!scalar(op.result, layout)) { emitted = false; break; }
                store(op.result, value_, layout);
                advance(i, block_end);
                break;
            case VJ_CPP_OPCODE_LOAD_LOCAL:
                if (op.local_slot >= layout.shared_locals.size() || layout.shared_locals[op.local_slot] || !scalar(op.result, layout) ||
                    !scalar(layout.local_base + op.local_slot, layout)) { emitted = false; break; }
                budget(); load(layout.local_base + op.local_slot, value_, layout);
                ++removed_loads_;
                store(op.result, value_, layout); advance(i, block_end); break;
            case VJ_CPP_OPCODE_STORE_LOCAL:
                if (op.local_slot >= layout.shared_locals.size() || layout.shared_locals[op.local_slot] || !scalar(op.left, layout) ||
                    !scalar(layout.local_base + op.local_slot, layout)) { emitted = false; break; }
                budget(); load(op.left, value_, layout);
                store(layout.local_base + op.local_slot, value_, layout); advance(i, block_end); break;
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
            case VJ_CPP_OPCODE_FUNCTION_ID: {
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
                jump(unsupported);
                bind(rejected);
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                            static_cast<std::uint32_t>(ComponentNativeExit::HelperRejected)));
                jump(dispatch_done);
                bind(done);
                advance(i, block_end);
                break;
            }
            case VJ_CPP_OPCODE_CALL_DIRECT: {
                // Direct calls are a managed boundary, but the helper owns
                // the same quantum and may activate a child frame. Preserve
                // every live caller-saved register across the SysV callback.
                budget();
                check(a_.mov(qword_ptr(control_, offsetof(ComponentNativeControl, remaining)), remaining_));
                const auto no_helper = a_.new_label();
                const auto success = a_.new_label();
                const auto handoff = a_.new_label();
                const auto activation = a_.new_label();
                const auto call_activation = a_.new_label();
                const auto rejected = a_.new_label();
                check(a_.push(frame_)); check(a_.push(cursor_)); check(a_.push(control_));
                check(a_.push(words_)); check(a_.push(initialized_));
                check(a_.mov(rdi, qword_ptr(frame_, offsetof(ComponentNativeFrame, helper_context))));
                check(a_.mov(esi, i)); check(a_.mov(edx, op.target_function));
                check(a_.mov(value_, qword_ptr(frame_, offsetof(ComponentNativeFrame, direct_call))));
                check(a_.test(value_, value_)); check(a_.jz(no_helper));
                check(a_.call(value_));
                check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
                check(a_.pop(cursor_)); check(a_.pop(frame_));
                check(a_.mov(remaining_, qword_ptr(control_, offsetof(ComponentNativeControl, remaining))));
                check(a_.cmp(eax, static_cast<std::uint32_t>(ComponentNativeHelperStatus::Success))); check(a_.je(success));
                check(a_.cmp(eax, static_cast<std::uint32_t>(ComponentNativeHelperStatus::Handoff))); check(a_.je(handoff));
                check(a_.cmp(eax, static_cast<std::uint32_t>(ComponentNativeHelperStatus::Activation))); check(a_.je(activation));
                check(a_.cmp(eax, static_cast<std::uint32_t>(ComponentNativeHelperStatus::CallActivation))); check(a_.je(call_activation));
                jump(rejected);
                bind(no_helper);
                check(a_.pop(initialized_)); check(a_.pop(words_)); check(a_.pop(control_));
                check(a_.pop(cursor_)); check(a_.pop(frame_));
                jump(unsupported);
                bind(success);
                advance(i, block_end);
                bind(handoff);
                // The helper did not commit this direct-call operation; undo
                // the caller's reservation before returning to checked code.
                check(a_.add(remaining_, 1));
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, reserved)),
                            static_cast<std::uint32_t>(ComponentNativeHandoffReason::DirectCall)));
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                            static_cast<std::uint32_t>(ComponentNativeExit::Handoff)));
                jump(dispatch_done);
                bind(activation); bind(call_activation);
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                            static_cast<std::uint32_t>(ComponentNativeExit::Continue)));
                jump(dispatch_done);
                bind(rejected);
                check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                            static_cast<std::uint32_t>(ComponentNativeExit::HelperRejected)));
                jump(dispatch_done);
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
            if (!emitted && error_.empty()) jump(unsupported);
        }

        trace_operation_ = false;
        bind(safe_terminal);
        check(a_.mov(dword_ptr(control_, offsetof(ComponentNativeControl, exit)),
                    static_cast<std::uint32_t>(ComponentNativeExit::Return)));
        jump(dispatch_done);
        bind(terminal_);
        jump(unsupported);
        for (std::size_t i = 0; i < body.blocks.size(); ++i) {
            bind(block_terms[i]);
            const auto& term = body.blocks[i].terminator;
            auto branch = [&](std::uint32_t target) {
                if (target >= block_entries.size()) { jump(invalid_); return; }
                check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, predecessor)),
                            static_cast<std::uint32_t>(body.blocks[i].id)));
                check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, block)), target));
                check(a_.mov(dword_ptr(cursor_, offsetof(ComponentNativeCursor, entered)), 0));
                jump(dispatch_);
            };
            budget();
            if (term.kind == VJ_CPP_TERMINATOR_BRANCH) {
                branch(term.first_block);
            } else if (term.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) {
                if (!scalar(term.value, layout)) { jump(unsupported); continue; }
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
    std::uint32_t function = 0;
    std::uintptr_t entry = 0;
    std::uint64_t removed_loads = 1;
    std::shared_ptr<const ComponentTracePlan> trace;
};
struct ComponentBaselineCode::Storage {
    struct Slot {
        std::unique_ptr<DirectCodeAllocation> allocation;
        std::uintptr_t entry = 0;
        std::shared_ptr<const Version> version;
    };
    std::unique_ptr<DirectCodeMemory> memory;
    std::vector<Slot> functions;
    mutable std::mutex mutex;
    VjCppStartupTraceEventFn trace = nullptr;
    void* trace_context = nullptr;
};

ComponentBaselineCode::ComponentBaselineCode(std::shared_ptr<const CheckedComponentProgram> program)
    : program_(std::move(program)), identity_(std::make_shared<const std::uint8_t>(0)), storage_(std::make_unique<Storage>()) {}
ComponentBaselineCode::~ComponentBaselineCode() = default;

bool ComponentBaselineCode::ensure_compiled(std::uint32_t function, std::string& error) const {
    error.clear();
    if (function >= program_->functions().size()) { error = "x86 component function is outside its checked program"; return false; }
    auto& slot = storage_->functions[function];
    if (slot.entry) return true;
    std::lock_guard lock(storage_->mutex);
    if (slot.entry) return true;
    if (!program_->ensure_function_plan(function, error)) return false;
    auto body = program_->executable_body(function);
    if (!body) { error = "x86 component has no executable body"; return false; }
    const auto started = storage_->trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    asmjit::CodeHolder code;
    if (native_code_error(code.init(storage_->memory->environment()), "x86 assembler initialization", error)) return false;
    X86ComponentEmitter emitter(code, error);
    const auto range = emitter.emit(*body, *program_->functions()[function].executable);
    if (!error.empty()) return false;
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.eligibility.") +
            (emitter.scalar_rejection() ? "rejected." : "accepted.") +
            (emitter.scalar_rejection() ? emitter.scalar_rejection() : "scalar-cfg") +
            ".f" + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(), 0.0);
    }
    auto allocation = storage_->memory->admit(code, std::span<const DirectFunctionRange>(&range, 1), error);
    if (!allocation || allocation->entries().size() != 1) { if (error.empty()) error = "x86 component admission failed"; return false; }
    slot.entry = allocation->entries().front(); slot.allocation = std::move(allocation);
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.compile.f") + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(),
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
    }
    return true;
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::compile(std::shared_ptr<const CheckedComponentProgram> program, std::string& error, VjCppStartupTraceEventFn trace, void* trace_context, bool eager) {
    error.clear(); if (!program) { error = "x86 component baseline requires an immutable checked program"; return {}; }
    auto memory = DirectCodeMemory::create(error); if (!memory) return {};
    auto owner = std::shared_ptr<ComponentBaselineCode>(new ComponentBaselineCode(std::move(program)));
    owner->storage_->memory = std::move(memory); owner->storage_->functions.resize(owner->program_->functions().size());
    owner->storage_->trace = trace;
    owner->storage_->trace_context = trace_context;
    if (owner->storage_->functions.empty()) { error = "x86 component baseline requires an admitted function"; return {}; }
    if (eager) for (std::uint32_t i = 0; i < owner->storage_->functions.size(); ++i) if (!owner->ensure_compiled(i, error)) return {};
    return owner;
}

std::shared_ptr<const ComponentBaselineCode::Version> ComponentBaselineCode::prepare_version(
    std::uint32_t function, std::string& error, std::shared_ptr<const ComponentTracePlan> trace) const {
    error.clear();
    if (trace && (trace->program().get() != program_.get() || trace->function() != function ||
                  trace->instruction_count() < 2)) {
        error = "x86 trace differs from its checked generation"; return {};
    }
    if (function >= program_->functions().size()) {
        error = "x86 version function is outside its checked generation"; return {};
    }
    if (!program_->ensure_function_plan(function, error)) return {};
    auto body = program_->executable_body(function);
    if (!body) { error = "x86 version has no executable body"; return {}; }
    // A language call is a full activation boundary.  The x86 trace emitter
    // does not own the callee frame ABI, roots, or continuation registers;
    // publishing a trace for such a function would leave a handoff stub
    // attached to the original trace plan and retry the same unsafe version
    // forever.  Reject before code generation so the checked cursor remains
    // the single fallback owner and no trace version can be published.
    if (trace && std::any_of(body->instructions.begin(), body->instructions.end(),
        [](const auto& instruction) {
            return instruction.opcode == VJ_CPP_OPCODE_CALL_DIRECT ||
                instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT;
        })) {
        error = "x86 trace crosses a managed call boundary";
        return {};
    }
    std::lock_guard lock(storage_->mutex);
    const auto started = storage_->trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    asmjit::CodeHolder code;
    if (native_code_error(code.init(storage_->memory->environment()), "x86 version assembler initialization", error)) return {};
    X86ComponentEmitter emitter(code, error, trace.get());
    const auto range = emitter.emit(*body, *program_->functions()[function].executable);
    if (!error.empty()) return {};
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-version.eligibility.") +
            (emitter.scalar_rejection() ? "rejected." : "accepted.") +
            (emitter.scalar_rejection() ? emitter.scalar_rejection() : "scalar-cfg") +
            ".f" + std::to_string(function);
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
    auto version = std::make_shared<Version>();
    version->allocation = std::move(allocation);
    version->identity = identity_; version->program = program_; version->function = function;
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
    std::shared_ptr<const Version> version) const noexcept {
    if (!version || function >= storage_->functions.size() || version->identity.get() != identity_.get() ||
        version->program.get() != program_.get() || version->function != function) return false;
    std::atomic_store_explicit(&storage_->functions[function].version, std::move(version), std::memory_order_release);
    return true;
}
std::uint64_t ComponentBaselineCode::removed_scalar_loads(std::uint32_t function) const noexcept {
    if (function >= storage_->functions.size()) return 0;
    const auto version = std::atomic_load_explicit(&storage_->functions[function].version, std::memory_order_acquire);
    return version ? version->removed_loads : 0;
}

std::optional<ComponentNativeImage> ComponentBaselineCode::emit_image(std::shared_ptr<const CheckedComponentProgram> program, std::string& error) {
    error.clear(); if (!program || program->functions().empty()) { error = "x86 component image requires an admitted checked program"; return std::nullopt; }
    auto memory = DirectCodeMemory::create(error); if (!memory) return std::nullopt;
    ComponentNativeImage image; image.functions.reserve(program->functions().size());
    for (std::uint32_t function = 0; function < program->functions().size(); ++function) {
        if (!program->ensure_function_plan(function, error)) return std::nullopt;
        auto body = program->executable_body(function);
        if (!body) { error = "x86 component image has no executable body"; return std::nullopt; }
        asmjit::CodeHolder code;
        if (native_code_error(code.init(memory->environment()), "x86 image assembler initialization", error)) return std::nullopt;
        X86ComponentEmitter emitter(code, error);
        const auto range = emitter.emit(*body, *program->functions()[function].executable);
        if (!error.empty()) return std::nullopt;
        if (native_code_error(code.flatten(), "x86 image layout", error) ||
            native_code_error(code.resolve_cross_section_fixups(), "x86 image fixup", error) ||
            code.has_unresolved_fixups()) {
            if (error.empty()) error = "x86 image contains unresolved fixups";
            return std::nullopt;
        }
        const auto size = code.code_size();
        if (!size || size > UINT32_MAX) { error = "x86 component image function is empty or oversized"; return std::nullopt; }
        ComponentNativeImageFunction f;
        f.code.resize(size);
        if (native_code_error(code.copy_flattened_data(f.code.data(), size,
                asmjit::CopySectionFlags::kPadSectionBuffer), "x86 image copy", error)) return std::nullopt;
        image.functions.push_back(std::move(f));
    }
    return image;
}

std::shared_ptr<const ComponentBaselineCode> ComponentBaselineCode::load_image(std::shared_ptr<const CheckedComponentProgram> program, const ComponentNativeImage& image, std::string& error, VjCppStartupTraceEventFn, void*) {
    error.clear(); if (!program || image.emitter_version != ComponentNativeImage::current_emitter_version || image.functions.size() != program->functions().size()) { error = "x86 component image does not match its checked program"; return {}; }
    auto memory = DirectCodeMemory::create(error); if (!memory) return {};
    auto owner = std::shared_ptr<ComponentBaselineCode>(new ComponentBaselineCode(std::move(program))); owner->storage_->memory = std::move(memory); owner->storage_->functions.resize(owner->program_->functions().size());
    for (std::uint32_t function = 0; function < image.functions.size(); ++function) {
        const auto& source = image.functions[function]; if (source.code.empty() || !source.relocations.empty() || !source.cfi.empty()) { error = "x86 component image contains unsupported relocation or CFI"; return {}; }
        DirectFunctionRange range{0, source.code.size(), {}}; auto allocation = owner->storage_->memory->admit_serialized(source.code, std::span<const DirectFunctionRange>(&range, 1), {}, error); if (!allocation || allocation->entries().size() != 1) { if (error.empty()) error = "x86 component image admission failed"; return {}; }
        owner->storage_->functions[function].entry = allocation->entries().front(); owner->storage_->functions[function].allocation = std::move(allocation);
    }
    return owner;
}

bool ComponentBaselineCode::run(std::uint32_t function, ComponentNativeFrame& frame, ComponentNativeCursor& cursor, ComponentNativeControl& control, std::string& error) const {
    if (!ensure_compiled(function, error)) return false;
    using Entry = void (*)(ComponentNativeFrame*, ComponentNativeCursor*, ComponentNativeControl*) noexcept;
    const auto version = std::atomic_load_explicit(&storage_->functions[function].version, std::memory_order_acquire);
    const auto entry = version ? version->entry : storage_->functions[function].entry;
    control.trace_completed_instructions = 0;
    if (version && version->trace && frame.trace_attempt) frame.trace_attempt(frame.helper_context);
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.invoke.before.f") + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(), 0.0);
    }
    reinterpret_cast<Entry>(entry)(&frame, &cursor, &control);
    if (version && version->trace && frame.trace_exit) frame.trace_exit(frame.helper_context, control.exit);
    // Trace completion is reported only by the emitted region epilogue.  A
    // handoff, yield, invalid cursor, or helper rejection may have consumed
    // part of a region, but that work is not a completed trace execution and
    // must remain attributed to checked fallback.
    if (storage_->trace) {
        const auto phase = std::string("cpp.component-baseline.invoke.after.f") + std::to_string(function);
        storage_->trace(storage_->trace_context, phase.c_str(), 0.0);
    }
    return true;
}
std::size_t ComponentBaselineCode::code_bytes() const noexcept { std::size_t total = 0; for (const auto& slot : storage_->functions) if (slot.allocation) total += slot.allocation->size(); return total; }

} // namespace vj::engine::cpp
