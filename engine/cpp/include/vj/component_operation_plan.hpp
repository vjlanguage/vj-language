#pragma once

#include "vj/component_frame_layout.hpp"
#include "vj/component_string_contract.hpp"
#include "vj/variant_runtime.hpp"
#include "vj/optional_runtime.hpp"
#include "vj/any_runtime.hpp"
#include "vj/interface_runtime.hpp"
#include "vj/object_runtime.hpp"
#include "vj/language_runtime.hpp"
#include "vj/component_scalar_cfg_abi.h"
#include "vj/component_candidate_allocator.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#ifdef __APPLE__
#include <csignal>
#include <execinfo.h>
#include <mach/mach.h>
#include <mach/arm/thread_status.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <unistd.h>
#endif
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>

namespace vj::engine::cpp {

#ifdef __APPLE__
inline void diagnostic_protect_frame(const ComponentFrameLayout& frame) {
    if (!std::getenv("VJ_FRAME_PAGE_TRACE")) return;
    static const bool installed = [] {
        std::signal(SIGSEGV, +[](int) {
            void* stack[80];
            const int count = ::backtrace(stack, 80);
            ::backtrace_symbols_fd(stack, count, STDERR_FILENO);
            std::_Exit(139);
        });
        return true;
    }();
    (void)installed;
    const auto page = static_cast<std::size_t>(::getpagesize());
    const auto bytes = (frame.ranges().values.size() * sizeof(ValueRange) + page - 1) / page * page;
    if (::mprotect(const_cast<ValueRange*>(frame.ranges().values.data()), bytes, PROT_READ) != 0)
        std::perror("mprotect diagnostic frame");
}
inline void diagnostic_watch_frame(const ComponentFrameLayout& frame) {
    if (!std::getenv("VJ_FRAME_HW_TRACE")) return;
    std::signal(SIGTRAP, +[](int) {
        void* stack[80];
        const int count=::backtrace(stack,80);
        ::backtrace_symbols_fd(stack,count,STDERR_FILENO);
        std::_Exit(140);
    });
    const auto address=reinterpret_cast<std::uintptr_t>(&frame.ranges().values[42].shape);
    Dl_info info{};
    (void)::dladdr(reinterpret_cast<const void*>(&diagnostic_watch_frame),&info);
    std::fprintf(stderr,"watch-frame address=%p image=%p\n",reinterpret_cast<void*>(address),info.dli_fbase);
    thread_act_array_t threads=nullptr;
    mach_msg_type_number_t thread_count=0;
    if(task_threads(mach_task_self(),&threads,&thread_count)!=KERN_SUCCESS) return;
    const auto self=mach_thread_self();
    for(mach_msg_type_number_t i=0;i<thread_count;++i) {
        const bool current=threads[i]==self;
        if(!current && thread_suspend(threads[i])!=KERN_SUCCESS) continue;
        arm_debug_state64_t state{};
        mach_msg_type_number_t count=ARM_DEBUG_STATE64_COUNT;
        auto status=thread_get_state(threads[i],ARM_DEBUG_STATE64,reinterpret_cast<thread_state_t>(&state),&count);
        if(status==KERN_SUCCESS) {
            state.__wvr[0]=address & ~std::uintptr_t{7};
            state.__wcr[0]=1 | (2 << 1) | (2 << 3) | (15 << (5 + (address & 7)));
            status=thread_set_state(threads[i],ARM_DEBUG_STATE64,reinterpret_cast<thread_state_t>(&state),ARM_DEBUG_STATE64_COUNT);
        }
        std::fprintf(stderr,"watch-thread port=%u status=%d\n",threads[i],status);
        if(!current) thread_resume(threads[i]);
        mach_port_deallocate(mach_task_self(),threads[i]);
    }
    mach_port_deallocate(mach_task_self(),self);
    vm_deallocate(mach_task_self(),reinterpret_cast<vm_address_t>(threads),thread_count*sizeof(thread_t));
}
#endif

class CheckedComponentProgram;

// Program-owned immutable execution facts. Only admitted-program construction
// can create a populated plan; a copied plan has no execution-owner authority.
class ComponentOperationPlan final {
    friend class CheckedComponentProgram;
public:
    enum class Kind : std::uint8_t { Boundary, Literal, RecordBuild, RecordRead,
        RecordUpdate, RecordCopy, ArrayBuild, ArrayRead, ArrayUpdate, ArrayCopy,
        ArrayLength, ArrayAppend, VariantBuild, VariantTag, VariantPayload,
        VariantCopy, VariantIs, OptionalNone, OptionalWrap, OptionalHas,
        OptionalUnwrap, String, ArrayExtend, AnyBox, AnyDisplay, AnyUnbox,
        InterfaceBox, InterfaceMethod, ObjectConstruct, ObjectRead, ObjectWrite, ObjectSpread, ObjectNarrow, ObjectEqual, ObjectIndex, ObjectIndexWrite, OptionalUndefined, AnyMatchesCallable };
    // The artifact loader has already authenticated the complete operation
    // record and its frame relation. This constructor only binds that
    // immutable record to the execution frame; it is intentionally separate
    // from restore(), which performs the admission checks.
    static ComponentOperationPlan restore_authenticated(
        std::uint32_t function, std::uint32_t instruction, Kind kind,
        std::uint32_t result, std::uint32_t result_shape,
        std::uint32_t aggregate_shape, std::int64_t literal,
        VJCompilerHostIdentity string, std::uint32_t module,
        const ComponentFrameLayout& frame,
        std::span<const VjCppScalarCfgCallArgument> operands,
        std::uint32_t operation_index = 0) noexcept {
        ComponentOperationPlan p;
        p.kind_ = kind;
        p.function_ = function;
        p.instruction_ = instruction;
        p.result_ = result;
        p.result_shape_ = result_shape;
        if (kind == Kind::Literal) {
            p.payload_.literal = literal;
        } else {
            p.payload_.plan.aggregate_shape = aggregate_shape;
            p.payload_.plan.host_function = static_cast<std::uint32_t>(string);
        }
        // For CALL_HOST records, string_identity carries the authenticated
        // host ordinal as well.  Keeping the ordinal on the immutable plan
        // lets the hot direct-host path validate identity without reloading
        // the owning body on every invocation.
        p.module_ = module;
        if (kind == Kind::InterfaceMethod || kind == Kind::AnyMatchesCallable)
            p.payload_.plan.host_function = operation_index;
        p.frame_ = &frame;
        p.operands_ = operands;
        if (kind == Kind::Literal && instruction == 64 && result == 42 &&
            (std::getenv("VJ_FRAME_PAGE_TRACE") || std::getenv("VJ_FRAME_HW_TRACE"))) {
            ComponentFrameLayout::diagnostic_track(&frame);
            std::fprintf(stderr, "literal-created restore function=%u frame=%p ranges=%p shape=%u range=%u owner=%p capacity=%zu\n", function,
                static_cast<const void*>(&frame), static_cast<const void*>(frame.ranges().values.data()), result_shape,
                frame.ranges().values[result].shape, static_cast<void*>(frame.ranges().values.get_allocator().memory().get()), frame.ranges().values.capacity());
#ifdef __APPLE__
            if (function == 304) { diagnostic_protect_frame(frame); diagnostic_watch_frame(frame); }
#endif
        }
        return p;
    }
private:
    // Literals carry an immediate; other kinds carry aggregate and host
    // dispatch facts. The payloads are mutually exclusive by Kind.
    union Payload {
        struct Plan final {
            std::uint32_t aggregate_shape;
            std::uint32_t host_function;
        } plan;
        std::int64_t literal;

        constexpr Payload() noexcept : plan{0, 0} {}
    };

    Kind kind_ = Kind::Boundary;
    std::uint32_t function_ = 0, instruction_ = 0, result_ = UINT32_MAX, module_ = 0;
    std::uint32_t result_shape_ = 0;
    Payload payload_{};
    const ComponentFrameLayout* frame_ = nullptr;
    std::span<const VjCppScalarCfgCallArgument> operands_;
    static bool validate_object(Kind kind, std::uint32_t module, std::uint32_t result_shape,
        std::span<const VjCppScalarCfgCallArgument> operands, const ComponentFrameLayout& frame,
        std::string& error) {
        const auto& graph = frame.owner()->graph();
        const auto& ranges = frame.ranges().values;
        const auto count = kind == Kind::ObjectConstruct ? 0u : kind == Kind::ObjectNarrow ? 1u :
            (kind == Kind::ObjectWrite || kind == Kind::ObjectIndexWrite) ? 3u : 2u;
        if (module != object_runtime_module || operands.size() != count ||
            result_shape >= graph.nodes().size() || graph.nodes()[result_shape].kind !=
                (kind == Kind::ObjectEqual ? IR_TYPE_I1 : IR_TYPE_ANY)) {
            error = "object operation has an invalid owner, result, or arity"; return false;
        }
        if (kind == Kind::ObjectEqual && operands[0].value < ranges.size() &&
            operands[1].value < ranges.size()) {
            const auto lhs = ranges[operands[0].value].shape;
            const auto rhs = ranges[operands[1].value].shape;
            if (lhs < graph.nodes().size() && graph.nodes()[lhs].kind == IR_TYPE_FUNCTION) {
                if (rhs < graph.nodes().size() && graph.relocatable_equivalent(lhs, rhs)) return true;
                error = "function equality requires matching checked signatures";
                return false;
            }
        }
        for (std::size_t index = 0; index < operands.size(); ++index) {
            const auto value = operands[index].value;
            const auto expected = index == 1 && (kind == Kind::ObjectIndex || kind == Kind::ObjectIndexWrite) ? IR_TYPE_I64 :
                index == 1 && (kind == Kind::ObjectRead || kind == Kind::ObjectWrite) ? IR_TYPE_STRING : IR_TYPE_ANY;
            if (value >= ranges.size() || ranges[value].shape >= graph.nodes().size() ||
                graph.nodes()[ranges[value].shape].kind != expected) {
                error = "object operation has an incompatible operand"; return false;
            }
        }
        return true;
    }
    static std::optional<ComponentOperationPlan> resolve(std::uint32_t function,
        std::uint32_t instruction, const VjCppScalarCfgInstruction& op,
        std::span<const VjCppScalarCfgCallArgument> arguments,
        const ComponentFrameLayout& frame, std::string& error) {
        ComponentOperationPlan p;
        p.function_=function; p.instruction_=instruction; p.frame_=&frame;
        p.module_=op.host_module_index;
        const auto operation_index = op.immediate >= 0 &&
            static_cast<std::uint64_t>(op.immediate) <= UINT32_MAX
            ? static_cast<std::uint32_t>(op.immediate) : UINT32_MAX;
        p.payload_.plan.host_function=op.host_function_ordinal;
        switch(op.opcode) {
        case VJ_CPP_OPCODE_STRING_CONSTANT: p.kind_=Kind::Literal; break;
        case VJ_CPP_OPCODE_RECORD_PRIMITIVE:
            switch(op.immediate) {
            case 1:p.kind_=Kind::RecordBuild;break;
            case 2:case 5:p.kind_=Kind::RecordRead;break;
            case 3:p.kind_=Kind::RecordUpdate;break;
            case 4:p.kind_=Kind::RecordCopy;break;
            default:error="record plan has an unsupported admitted operation";return {};
            } break;
        case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
            switch(op.immediate) {
            case 1:p.kind_=Kind::ArrayBuild;break;
            case 2:case 7:p.kind_=Kind::ArrayRead;break;
            case 3:p.kind_=Kind::ArrayUpdate;break;
            case 4:p.kind_=Kind::ArrayCopy;break;
            case 5:p.kind_=Kind::ArrayLength;break;
            case 6:p.kind_=Kind::ArrayAppend;break;
            case 8:p.kind_=Kind::ArrayExtend;break;
            default:error="array plan has an unsupported admitted operation";return {};
            } break;
        case VJ_CPP_OPCODE_CALL_HOST:
            if(op.host_module_index==variant_runtime_module) {
                switch(static_cast<VariantOperation>(op.host_function_ordinal)) {
                case VariantOperation::Construct:p.kind_=Kind::VariantBuild;break;
                case VariantOperation::Tag:p.kind_=Kind::VariantTag;break;
                case VariantOperation::Payload:p.kind_=Kind::VariantPayload;break;
                case VariantOperation::Copy:p.kind_=Kind::VariantCopy;break;
                case VariantOperation::Is:p.kind_=Kind::VariantIs;break;
                default:error="variant plan has an unsupported admitted operation";return {};
                }
            } else if(op.host_module_index==optional_runtime_module) {
                switch(static_cast<OptionalOperation>(op.host_function_ordinal)) {
                case OptionalOperation::None:p.kind_=Kind::OptionalNone;break;
                case OptionalOperation::Undefined:p.kind_=Kind::OptionalUndefined;break;
                case OptionalOperation::Wrap:p.kind_=Kind::OptionalWrap;break;
                case OptionalOperation::HasValue:p.kind_=Kind::OptionalHas;break;
                case OptionalOperation::Unwrap:p.kind_=Kind::OptionalUnwrap;break;
                default:error="optional plan has an unsupported admitted operation";return {};
                }
            } else if (op.host_module_index == any_runtime_module) {
                switch (static_cast<AnyOperation>(op.host_function_ordinal)) {
                case AnyOperation::MatchesCallable:
                    p.kind_ = Kind::AnyMatchesCallable;
                    p.payload_.plan.host_function = op.host_result_type_index;
                    break;
                case AnyOperation::Box: p.kind_ = Kind::AnyBox; break;
                case AnyOperation::Display: p.kind_ = Kind::AnyDisplay; break;
                case AnyOperation::Unbox: p.kind_ = Kind::AnyUnbox; break;
                default: error = "Any plan has an unsupported admitted operation"; return {};
                }
            } else if (op.host_module_index == object_runtime_module) {
                switch (static_cast<ObjectOperation>(op.host_function_ordinal)) {
                case ObjectOperation::Construct: p.kind_ = Kind::ObjectConstruct; break;
                case ObjectOperation::Read: p.kind_ = Kind::ObjectRead; break;
                case ObjectOperation::Write: p.kind_ = Kind::ObjectWrite; break;
                case ObjectOperation::Spread: p.kind_ = Kind::ObjectSpread; break;
                case ObjectOperation::Narrow: p.kind_ = Kind::ObjectNarrow; break;
                case ObjectOperation::Equal: p.kind_ = Kind::ObjectEqual; break;
                case ObjectOperation::Index: p.kind_ = Kind::ObjectIndex; break;
                case ObjectOperation::IndexWrite: p.kind_ = Kind::ObjectIndexWrite; break;
                default: error = "object plan has an unsupported operation"; return {};
                }
            } else if (op.host_module_index == interface_runtime_module) {
                switch (static_cast<InterfaceOperation>(op.host_function_ordinal)) {
                case InterfaceOperation::Box: p.kind_ = Kind::InterfaceBox; break;
                case InterfaceOperation::Method: p.kind_ = Kind::InterfaceMethod; break;
                default: error = "interface plan has an unsupported operation"; return {};
                }
            } else {
                const auto string=static_cast<VJCompilerHostIdentity>(op.host_function_ordinal);
                const auto* c=vj_compiler_host_contract(string);
                const bool language_string = op.host_module_index == language_value_module &&
                    ComponentStringContract::supports(string);
                if((c && c->module==op.host_module_index && ComponentStringContract::supports(string)) || language_string)
                    p.kind_=Kind::String;
            } break;
        default:break;
        }
        const auto& ranges=frame.ranges().values;
        const auto valid_slot = [&](std::uint32_t value) {
            return value == UINT32_MAX || (value < ranges.size() && ranges[value].shape != UINT32_MAX);
        };
        if (!valid_slot(op.left) || !valid_slot(op.right)) {
            error = "operation plan operand slot is outside its admitted frame";
            return {};
        }
        if (!valid_slot(op.result)) {
            error = "operation plan result slot is outside its admitted frame";
            return {};
        }
        if(op.first_call_argument > arguments.size() ||
            op.call_argument_count > arguments.size() - op.first_call_argument) {
            error="operation plan has an invalid admitted destination/operand extent";return {};
        }
        for (std::size_t i = 0; i < op.call_argument_count; ++i) {
            const auto value = arguments[op.first_call_argument + i].value;
            if (value >= ranges.size() || ranges[value].shape == UINT32_MAX) {
                error="operation plan call argument is outside its admitted frame";return {};
            }
        }
        if(p.kind_!=Kind::Literal)
            p.operands_=arguments.subspan(op.first_call_argument,op.call_argument_count);
        else
            p.payload_.literal=op.immediate;
        if(p.kind_==Kind::Boundary)return p;
        p.result_=op.result;p.result_shape_=ranges[op.result].shape;
        if (p.kind_ == Kind::Literal && instruction == 64 && p.result_ == 42 &&
            (std::getenv("VJ_FRAME_PAGE_TRACE") || std::getenv("VJ_FRAME_HW_TRACE"))) {
            ComponentFrameLayout::diagnostic_track(&frame);
            std::fprintf(stderr, "literal-created resolve function=%u frame=%p ranges=%p shape=%u range=%u owner=%p capacity=%zu\n", function,
                static_cast<const void*>(&frame), static_cast<const void*>(ranges.data()), p.result_shape_, ranges[op.result].shape,
                static_cast<void*>(ranges.get_allocator().memory().get()), ranges.capacity());
#ifdef __APPLE__
            if (function == 304) { diagnostic_protect_frame(frame); diagnostic_watch_frame(frame); }
#endif
        }
        for(const auto arg:p.operands_)if(arg.value>=ranges.size()){
            error="operation plan operand is outside its admitted frame";return {};
        }
        const bool boxes_any = p.kind_ == Kind::AnyBox;
        if (p.kind_ == Kind::AnyMatchesCallable || boxes_any || p.kind_ == Kind::AnyDisplay || p.kind_ == Kind::AnyUnbox) {
            if (p.operands_.size() != 1) { error = "Any plan requires one operand"; return {}; }
            const auto& graph = frame.owner()->graph();
            const auto source = ranges[p.operands_[0].value].shape;
            const auto destination = p.result_shape_;
            const auto required_source = boxes_any ? graph.nodes()[source].kind : IR_TYPE_ANY;
            const auto required_result = boxes_any ? IR_TYPE_ANY : p.kind_ == Kind::AnyMatchesCallable ? IR_TYPE_I1 : p.kind_ == Kind::AnyDisplay ? IR_TYPE_STRING : graph.nodes()[destination].kind;
            if (graph.nodes()[source].kind != required_source || graph.nodes()[destination].kind != required_result) {
                error = "Any plan disagrees with its checked source or destination"; return {};
            }
            if (boxes_any && graph.identity(source) != std::optional<std::uint32_t>(op.host_result_type_index)) {
                error = "Any box source differs from its dynamic checked identity"; return {};
            }
            if (p.kind_ == Kind::AnyUnbox && graph.identity(destination) != std::optional<std::uint32_t>(op.host_result_type_index)) {
                error = "Any cast destination differs from its checked identity"; return {};
            }
        }
        if(p.kind_!=Kind::Literal && p.kind_!=Kind::String) {
            const bool construct=p.kind_==Kind::RecordBuild || p.kind_==Kind::ArrayBuild ||
                p.kind_==Kind::VariantBuild || p.kind_==Kind::OptionalNone || p.kind_==Kind::OptionalWrap || p.kind_==Kind::OptionalUndefined ||
                p.kind_==Kind::ObjectConstruct;
            if(!construct && p.operands_.empty()){
                error="operation plan lacks its admitted source";return {};
            }
            p.payload_.plan.aggregate_shape=construct?p.result_shape_:ranges[p.operands_[0].value].shape;
        }
        if (p.kind_ >= Kind::ObjectConstruct && p.kind_ <= Kind::ObjectIndexWrite &&
            !validate_object(p.kind_, p.module_, p.result_shape_, p.operands_, frame, error)) return {};
        if (p.kind_ == Kind::InterfaceBox || p.kind_ == Kind::InterfaceMethod) {
            if (p.kind_ == Kind::InterfaceMethod)
                p.payload_.plan.host_function = operation_index;
            const auto& graph = frame.owner()->graph();
            const auto interface_shape = p.kind_ == Kind::InterfaceBox
                ? p.result_shape_ : p.aggregate_shape();
            const auto identity = graph.identity(interface_shape);
            if (op.host_module_index != interface_runtime_module || !identity ||
                *identity != op.host_result_type_index ||
                !checked_type_node_is_interface_nominal(graph.nodes()[interface_shape])) {
                error = "interface plan differs from its checked interface identity";
                return {};
            }
            if (p.kind_ == Kind::InterfaceMethod &&
                (p.operands_.size() != 1 || operation_index == UINT32_MAX ||
                 graph.nodes()[p.result_shape_].kind != IR_TYPE_FUNCTION)) {
                error = "interface method plan has an invalid method signature";
                return {};
            }
            if (p.kind_ == Kind::InterfaceBox &&
                (p.operands_.empty() || graph.nodes()[p.aggregate_shape()].kind != IR_TYPE_STRUCT)) {
                error = "interface box plan has no concrete record value";
                return {};
            }
        }
        return p;
    }
public:
    static std::optional<ComponentOperationPlan> restore(
        std::uint32_t function, std::uint32_t instruction, Kind kind,
        std::uint32_t result, std::uint32_t result_shape,
        std::uint32_t aggregate_shape, std::int64_t literal,
        VJCompilerHostIdentity string, std::uint32_t module, const ComponentFrameLayout& frame,
        std::span<const VjCppScalarCfgCallArgument> operands, std::string& error,
        std::uint32_t operation_index = 0, std::uint32_t host_result_type_index = 0) {
        error.clear();
        ComponentOperationPlan p;
        p.kind_ = kind;
        p.function_ = function;
        p.instruction_ = instruction;
        p.result_ = result;
        p.result_shape_ = result_shape;
        if (kind == Kind::Literal) {
            p.payload_.literal = literal;
        } else {
            p.payload_.plan.aggregate_shape = aggregate_shape;
            p.payload_.plan.host_function = static_cast<std::uint32_t>(string);
        }
        p.module_ = module;
        p.frame_ = &frame;
        const auto& ranges = frame.ranges().values;
        const auto invalid_slot = [&](std::uint32_t value) {
            return value != UINT32_MAX &&
                (value >= ranges.size() || ranges[value].shape == UINT32_MAX);
        };
        if (invalid_slot(result) || std::any_of(operands.begin(), operands.end(),
                [&](const auto& operand) { return invalid_slot(operand.value); })) {
            error = "execution image operation slot differs from its frame";
            return {};
        }
        if (kind != Kind::Boundary && (result >= ranges.size() || ranges[result].shape != result_shape)) {
            error = "execution image operation destination differs from its frame";
            return {};
        }
        const bool constructs_without_operands = kind == Kind::RecordBuild || kind == Kind::ArrayBuild ||
            kind == Kind::VariantBuild || kind == Kind::OptionalNone || kind == Kind::OptionalWrap || kind == Kind::OptionalUndefined ||
            kind == Kind::ObjectConstruct;
        if (kind != Kind::Literal && kind != Kind::String && kind != Kind::Boundary &&
            ((!constructs_without_operands && operands.empty()) || std::any_of(operands.begin(), operands.end(),
                [&](const auto& operand) { return operand.value >= ranges.size(); }))) {
            error = "execution image operation operand differs from its frame";
            return {};
        }
        const bool boxes_any = kind == Kind::AnyBox;
        if (kind == Kind::AnyMatchesCallable || boxes_any || kind == Kind::AnyDisplay || kind == Kind::AnyUnbox) {
            if (module != any_runtime_module || operands.size() != 1 || result >= ranges.size()) {
                error = "execution image Any operation has an invalid owner or arity"; return {};
            }
            const auto source = ranges[operands[0].value].shape;
            const auto& graph = frame.owner()->graph();
            if (source != aggregate_shape || source >= graph.nodes().size() || result_shape >= graph.nodes().size() ||
                (kind != Kind::AnyUnbox && graph.nodes()[result_shape].kind != (boxes_any ? IR_TYPE_ANY : kind == Kind::AnyMatchesCallable ? IR_TYPE_I1 : IR_TYPE_STRING)) ||
                (!boxes_any && graph.nodes()[source].kind != IR_TYPE_ANY)) {
                error = "execution image Any operation has incompatible checked shapes"; return {};
            }
        }
        if (kind >= Kind::ObjectConstruct && kind <= Kind::ObjectIndexWrite &&
            !validate_object(kind, module, result_shape, operands, frame, error)) return {};
        if (kind == Kind::InterfaceBox || kind == Kind::InterfaceMethod) {
            if (module != interface_runtime_module || operands.empty() || !host_result_type_index ||
                host_result_type_index > frame.owner()->graph().nodes().size()) {
                error = "execution image interface operation has an invalid owner or shape";
                return {};
            }
            const auto& graph = frame.owner()->graph();
            const auto interface_shape = kind == Kind::InterfaceBox ? result_shape : aggregate_shape;
            const auto identity = graph.identity(interface_shape);
            if (!identity || *identity != host_result_type_index ||
                interface_shape >= graph.nodes().size() ||
                !checked_type_node_is_interface_nominal(graph.nodes()[interface_shape])) {
                error = "execution image interface operation differs from its checked interface shape";
                return {};
            }
            if (kind == Kind::InterfaceMethod &&
                (operands.size() != 1 || operation_index == UINT32_MAX ||
                 result_shape >= graph.nodes().size() || graph.nodes()[result_shape].kind != IR_TYPE_FUNCTION)) {
                error = "execution image interface method operation has an invalid method signature";
                return {};
            }
            if (kind == Kind::InterfaceBox &&
                (aggregate_shape >= graph.nodes().size() || graph.nodes()[aggregate_shape].kind != IR_TYPE_STRUCT)) {
                error = "execution image interface box has no concrete record shape";
                return {};
            }
        }
        if (kind == Kind::InterfaceMethod || kind == Kind::AnyMatchesCallable)
            p.payload_.plan.host_function = operation_index;
        p.operands_ = operands;
        return p;
    }
    Kind kind() const noexcept { return kind_; }
    // Allocation is an immutable property of the published operation plan.
    // Every executor must use this fact instead of re-deriving allocation from
    // an opcode or from the destination shape at a later boundary.
    bool requires_allocation() const noexcept {
        switch(kind_){
        case Kind::Literal:return true;
        case Kind::String:return ComponentStringContract::allocates(string_identity());
        case Kind::ArrayBuild:case Kind::ArrayUpdate:case Kind::ArrayAppend:case Kind::ArrayExtend:
        case Kind::AnyBox:case Kind::AnyDisplay:case Kind::AnyUnbox:case Kind::InterfaceBox:
        case Kind::ObjectConstruct:case Kind::ObjectRead:case Kind::ObjectWrite:case Kind::ObjectSpread:case Kind::ObjectEqual:case Kind::ObjectIndex:case Kind::ObjectIndexWrite:return true;
        default:return false;
        }
    }
    bool nonallocating() const noexcept {
        return kind_!=Kind::Boundary && !requires_allocation();
    }
    std::uint32_t function() const noexcept { return function_; }
    std::uint32_t instruction() const noexcept { return instruction_; }
    std::uint32_t result() const noexcept { return result_; }
    std::uint32_t result_shape() const noexcept { return result_shape_; }
    std::uint32_t aggregate_shape() const noexcept {
        return kind_ == Kind::Literal ? 0 : payload_.plan.aggregate_shape;
    }
    std::uint32_t operation_index() const noexcept {
        return (kind_ == Kind::InterfaceMethod || kind_ == Kind::AnyMatchesCallable) ? payload_.plan.host_function : 0;
    }
    std::uint32_t host_result_type_index() const noexcept {
        if ((kind_ != Kind::InterfaceBox && kind_ != Kind::InterfaceMethod) || !frame_) return 0;
        const auto shape = kind_ == Kind::InterfaceBox ? result_shape_ : aggregate_shape();
        return frame_->owner()->graph().identity(shape).value_or(0);
    }
    // Non-literal immediates are represented by their admitted operation kind
    // or remain in the checked body; only literal plans retain the value here.
    std::int64_t literal() const noexcept {
        return kind_ == Kind::Literal ? payload_.literal : 0;
    }
    VJCompilerHostIdentity string_identity() const noexcept {
        return kind_ == Kind::String || kind_ == Kind::Boundary
            ? static_cast<VJCompilerHostIdentity>(payload_.plan.host_function)
            : VJCompilerHostIdentity{};
    }
    std::uint32_t module() const noexcept { return module_; }
    std::uint32_t host_function() const noexcept {
        return kind_ == Kind::Literal ? 0 : payload_.plan.host_function;
    }
    const ComponentFrameLayout* frame() const noexcept { return frame_; }
    auto operands() const noexcept { return operands_; }
};

static_assert(sizeof(ComponentOperationPlan) <= 56);

// A function's operation table is eager for source publication and lazy for
// authenticated artifact hydration. Its vector-compatible surface keeps the
// execution tiers on one ABI while moving unused operation objects out of
// ordinary startup.
class ComponentOperationTable final {
    using Values = std::vector<ComponentOperationPlan,
        ComponentCandidateAllocator<ComponentOperationPlan>>;
    struct LazyState {
        std::atomic<bool> ready{false};
        std::once_flag once;
        ComponentCandidateFunction<void(Values&)> materialize;
        template<class Materializer>
        LazyState(std::shared_ptr<ComponentCandidateMemory> memory, Materializer&& value)
            : materialize(std::move(memory), std::forward<Materializer>(value)) {}
    };
    mutable Values values_;
    std::size_t expected_size_ = 0;
    // The move-only table owns the materializer and its captured operand/frame
    // storage. Its checked-program lease must outlive every reader; mutation,
    // movement and destruction require exclusive ownership.
    std::shared_ptr<LazyState> lazy_;
    void materialize(LazyState& state) const {
        std::call_once(state.once, [this, &state] {
            Values materialized(values_.get_allocator());
            materialized.reserve(expected_size_);
            state.materialize(materialized);
            if (materialized.size() != expected_size_)
                throw std::logic_error("authenticated operation table materialized an unexpected size");
            values_ = std::move(materialized);
            // Publish only the complete vector. Exceptions leave this false so
            // call_once can retry; retain the closure that backs operand spans.
            state.ready.store(true, std::memory_order_release);
        });
    }
    void ensure() const {
        auto* state = lazy_.get();
        if (state && !state->ready.load(std::memory_order_acquire)) materialize(*state);
    }
public:
    using const_iterator = Values::const_iterator;
    using iterator = Values::iterator;
    ComponentOperationTable() = default;
    explicit ComponentOperationTable(std::shared_ptr<ComponentCandidateMemory> memory)
        : values_(ComponentCandidateAllocator<ComponentOperationPlan>{std::move(memory)}) {}
    ComponentOperationTable(ComponentOperationTable&&) noexcept = default;
    ComponentOperationTable& operator=(ComponentOperationTable&&) noexcept = default;
    ComponentOperationTable(const ComponentOperationTable&) = delete;
    ComponentOperationTable& operator=(const ComponentOperationTable&) = delete;
    void reserve(std::size_t count) { values_.reserve(count); expected_size_ = values_.size(); }
    void push_back(ComponentOperationPlan value) {
        lazy_.reset(); values_.push_back(std::move(value)); expected_size_ = values_.size();
    }
    template<class Materializer>
    void set_lazy(std::size_t count, Materializer&& materialize) {
        values_.clear(); expected_size_ = count;
        const auto memory = values_.get_allocator().memory();
        lazy_ = component_candidate_make_shared<LazyState>(memory, memory,
            std::forward<Materializer>(materialize));
    }
    [[nodiscard]] std::size_t size() const noexcept { return expected_size_; }
    [[nodiscard]] bool empty() const noexcept { return expected_size_ == 0; }
    const ComponentOperationPlan& operator[](std::size_t index) const { ensure(); return values_[index]; }
    ComponentOperationPlan& operator[](std::size_t index) { ensure(); return values_[index]; }
    const ComponentOperationPlan* data() const { ensure(); return values_.data(); }
    ComponentOperationPlan* data() { ensure(); return values_.data(); }
    const_iterator begin() const { ensure(); return values_.begin(); }
    const_iterator end() const { ensure(); return values_.end(); }
    iterator begin() { ensure(); return values_.begin(); }
    iterator end() { ensure(); return values_.end(); }
    operator const Values&() const { ensure(); return values_; }
};

} // namespace vj::engine::cpp
