#pragma once
#include "vj/thread_identity.hpp"

#include "vj/component_literal_pool.hpp"
#include <stdexcept>

#include "vj/component_heap.hpp"
#include "vj/component_json.hpp"
#include "vj/component_dynamic_cast.hpp"
#include "vj/variant_runtime.hpp"
#include "vj/optional_runtime.hpp"
#include "vj/template_float_format.hpp"
#include <optional>
#include <unordered_set>

namespace vj::engine::cpp {

// Noncollecting session boundary owner. Sources remain rooted and immutable
// until one complete result is published; no boxed conversion or user callback.
class ComponentAggregateExecutor final {
    friend class ComponentJobOperations;
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    const std::thread::id thread_ = current_thread_id();
    bool busy_ = false;
    std::unique_ptr<ComponentLiteralPool> literals_;
    std::vector<std::uint64_t> output_;
    std::vector<std::span<const std::uint64_t>> arguments_;
    std::unordered_set<std::uint32_t> aggregate_traced_functions_;
    struct Busy { bool& flag; explicit Busy(bool& value) : flag(value) { flag = true; } ~Busy() { flag = false; } };
    using Kind=ComponentOperationPlan::Kind;
    bool display_any_value(std::uint32_t shape, std::span<const std::uint64_t> words,
        std::string& output, std::string& error) const {
        const auto& shapes = *program_->shapes();
        if (shape >= shapes.graph().nodes().size() ||
            words.size() != shapes.layouts()[shape].words) {
            error = "Any display has invalid or recursive dynamic shape"; return false;
        }
        const auto& node = shapes.graph().nodes()[shape];
        const auto reference = [&](std::uint64_t payload) { return VjValue{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), payload}; };
        switch (node.kind) {
        case IR_TYPE_NULL: case IR_TYPE_VOID: output += "null"; return true;
        case IR_TYPE_I1: output += words[0] ? "true" : "false"; return true;
        case IR_TYPE_I64: output += std::to_string(std::bit_cast<std::int64_t>(words[0])); return true;
        case IR_TYPE_F64: {
            const auto formatted = format_template_float(std::bit_cast<double>(words[0]));
            if (!formatted) { error = "Any float could not be formatted"; return false; }
            output += *formatted; return true;
        }
        case IR_TYPE_STRING: {
            const auto value = heap_->string(reference(words[0]), error); if (!value) return false;
            output.append(value->data(), value->size()); return true;
        }
        case IR_TYPE_BYTES: {
            const auto value = heap_->bytes(reference(words[0]), error); if (!value) return false;
            output += "[bytes "; output += std::to_string(value->size()); output += ']'; return true;
        }
        case IR_TYPE_FUNCTION: output += "[function]"; return true;
        case IR_TYPE_TASK: output += "[task]"; return true;
        case IR_TYPE_STRUCT: output += node.is_variant ? "[enum]" : "[object Object]"; return true;
        case IR_TYPE_ANY: {
            const auto value = heap_->any_view(shape, reference(words[0]), error); if (!value) return false;
            return display_any_value(value->dynamic_type_word - 1, value->words, output, error);
        }
        case IR_TYPE_ARRAY: {
            const auto value = heap_->array_view(shape, reference(words[0]), error); if (!value) return false;
            for (std::size_t i = 0; i < value->size(); ++i) {
                if (i) output += ',';
                const auto item = value->get(i); if (!item || !display_any_value(node.children[0], *item, output, error)) return false;
            }
            return true;
        }
        case IR_TYPE_NULLABLE: case IR_TYPE_UNION: {
            const auto alternative = component_alternative(node, words[0], error); if (!alternative) return false;
            if (*alternative == UINT32_MAX) { output += "null"; return true; }
            const auto child = node.children[*alternative];
            return display_any_value(child, words.subspan(shapes.layouts()[shape].child_offsets[*alternative],
                shapes.layouts()[child].words), output, error);
        }
        default: error = "Any display does not support the dynamic type"; return false;
        }
    }
    void trace_aggregate_function(const ComponentOperationPlan& operation) {
        if (!vj::runtime::startup_trace_process_enabled() ||
            !aggregate_traced_functions_.insert(operation.function()).second) return;
        const auto names = program_->source()->function_names();
        const auto name = operation.function() < names.size() ? names[operation.function()] : std::string_view{"<unknown>"};
        const std::string phase = "cpp.aggregate.function." + std::to_string(operation.function()) + "." + std::string(name);
        vj::runtime::startup_trace_process_event(phase.c_str(), 0.0);
    }
    bool tagged(const ComponentOperationPlan& op, std::uint32_t shape,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::vector<std::uint64_t>& output, std::optional<std::uint32_t>& projection,
        std::span<const std::uint64_t>& projected_words, std::string& error) const {
        const auto& shapes = *program_->shapes();
        const auto& type = shapes.graph().nodes()[shape];
        const auto& layout = shapes.layouts()[shape];
        const auto operation = op.kind();
        if (operation>=Kind::VariantBuild && operation<=Kind::VariantIs) {
            if (!type.is_variant || layout.kind != ValueLayoutKind::Variant) {
                error = "component variant intrinsic requires its checked enum shape"; return false;
            }
            const bool construct = operation == Kind::VariantBuild;
            const auto tag = arguments[0][0];
            const auto active = component_alternative(type, tag, error); if (!active) return false;
            if (construct) {
                output.resize(layout.words); output[0] = tag;
                if (arguments.size() == 2)
                    std::copy(arguments[1].begin(), arguments[1].end(), output.begin() + layout.child_offsets[*active]);
            } else if (operation == Kind::VariantCopy) {
                projection=UINT32_MAX;projected_words=arguments[0];
            }
            else if (operation == Kind::VariantTag) output = {tag};
            else if (operation == Kind::VariantIs) output = {static_cast<std::uint64_t>(tag == arguments[1][0])};
            else if (operation == Kind::VariantPayload) {
                if (tag != arguments[1][0]) { error = "component variant payload requires its active alternative"; return false; }
                const auto count = shapes.layouts()[type.children[*active]].words, offset = layout.child_offsets[*active];
                projection=*active;projected_words=arguments[0].subspan(offset,count);
            } else { error = "component variant operation is unsupported"; return false; }
            return true;
        }
        const bool undefined = operation == Kind::OptionalUndefined;
        const bool none = operation == Kind::OptionalNone || undefined;
        if (none && type.kind == IR_TYPE_NULL) {
            output = {undefined ? component_undefined_words[0] : component_null_words[0]};
            return true;
        }
        if (type.kind == IR_TYPE_ANY) {
            if (layout.words != 1) { error = "component dynamic optional requires its one-word Any handle"; return false; }
            if (none) {
                output.assign(1, 0); return true;
            }
            if (arguments.size() != 1 || arguments.front().size() != 1) {
                error = "component dynamic optional requires one checked Any handle"; return false;
            }
            const auto handle = arguments.front()[0];
            if (operation == Kind::OptionalHas) {
                if (!handle) { output = {0}; return true; }
                const auto value = heap_->any_view(shape,
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), handle}, error);
                if (!value) return false;
                const auto dynamic_shape = value->dynamic_type_word - 1;
                output = {static_cast<std::uint64_t>(shapes.graph().nodes()[dynamic_shape].kind != IR_TYPE_NULL)};
                return true;
            }
            if (operation == Kind::OptionalWrap || operation == Kind::OptionalUnwrap) {
                if (!handle) {
                    error = operation == Kind::OptionalWrap
                        ? "component dynamic optional wrap requires a present value"
                        : "component dynamic optional unwrap requires a present value";
                    return false;
                }
                if (!heap_->any_view(shape, {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), handle}, error)) return false;
                if (operation == Kind::OptionalUnwrap) {
                    projection = UINT32_MAX; projected_words = arguments.front();
                } else output.assign(arguments.front().begin(), arguments.front().end());
                return true;
            }
            error = "component dynamic optional operation is unsupported"; return false;
        }
        const auto optional = component_optional_layout(shapes, shape, error);
        if (!optional) return false;
        const auto [absent, present, child, payload_offset] = *optional;
        if (none || operation == Kind::OptionalWrap) {
            output.resize(layout.words); output[0] = none ? absent : present;
            if (!none) std::copy(arguments[0].begin(), arguments[0].end(), output.begin() + payload_offset);
        } else {
            const auto tag = arguments[0][0];
            if (tag != absent && tag != present) { error = "component optional discriminator differs"; return false; }
            if (operation == Kind::OptionalHas) output = {static_cast<std::uint64_t>(tag == present)};
            else if (operation == Kind::OptionalUnwrap) {
                if (tag == absent) { error = "component optional unwrap requires a present value"; return false; }
                const auto count = shapes.layouts()[type.children[child]].words, offset = payload_offset;
                projection=child;projected_words=arguments[0].subspan(offset,count);
            } else { error = "component optional operation is unsupported"; return false; }
        }
        return true;
    }
public:
    std::optional<std::size_t> literal_allocation_entries(
        const ComponentOperationPlan& operation, std::string& error) const {
        if (!literals_ || operation.kind()!=Kind::Literal) {
            error="literal demand requires an admitted literal operation"; return {};
        }
        return literals_->allocation_entries(operation.frame()->owner()->graph(),operation.function(),
            operation.instruction(),operation.result_shape(),operation.literal(),error);
    }
    ComponentAggregateExecutor(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots)
        : program_(std::move(program)), heap_(std::move(heap)), references_(std::move(references)), roots_(std::move(roots)) {
        // Scratch grows on first use. Artifact startup must not materialize
        // every function's operation table merely to compute a capacity hint.
        output_.reserve(8); arguments_.reserve(4);
        if (program_ && heap_ && references_ && roots_ && heap_->belongs_to(*references_)) {
            std::string error;
            literals_ = ComponentLiteralPool::create(program_, heap_, references_, roots_, error);
            if (!literals_) throw std::runtime_error(error);
        }
    }

    ComponentAggregateExecutor(const ComponentAggregateExecutor&) = delete;
    ComponentAggregateExecutor& operator=(const ComponentAggregateExecutor&) = delete;
    ~ComponentAggregateExecutor() { if (thread_ != current_thread_id() || busy_) std::terminate(); }

    bool execute(const ComponentOperationPlan& operation,ComponentValueAccess& frame,std::string& error,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> owner={}){
        return execute_kernel(operation,frame,false,nullptr,error,true,false,std::move(owner));
    }
    bool execute_admitted(const ComponentOperationPlan& operation,ComponentValueAccess& frame,
        const ComponentAdmittedExecutionKey& key,std::string& error){
        // ComponentJobFrames authenticated the program, operation identity,
        // frame layout, and reference owner at activation admission. Keep
        // this path noncollecting and non-reentrant, so the aggregate kernel
        // does not repeat those checks or construct a Busy guard per opcode.
        return execute_kernel(operation,frame,false,&key,error,false,true);
    }
    bool execute_native_admitted(const ComponentOperationPlan& operation,ComponentValueAccess& frame,
        const ComponentAdmittedExecutionKey& key,std::string& error){
        return execute_kernel(operation,frame,false,&key,error,false,true);
    }
private:
    bool execute_kernel(const ComponentOperationPlan& operation,ComponentValueAccess& frame,bool allocating,
        const ComponentAdmittedExecutionKey* admitted_key,std::string& error,
        bool acquire_busy=true,bool trusted_admitted=false,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> owner={}){
        const bool admitted=admitted_key!=nullptr;
        const auto origin_kind = operation.kind() == Kind::ArrayBuild
            ? ComponentHeap::AllocationOrigin::AggregateBuild
            : (operation.kind() == Kind::ArrayAppend || operation.kind() == Kind::ArrayExtend)
                ? ComponentHeap::AllocationOrigin::AggregateAppend
                : operation.kind() == Kind::ArrayUpdate
                    ? ComponentHeap::AllocationOrigin::AggregateUpdate
                    : ComponentHeap::AllocationOrigin::Aggregate;
        // Nonallocating admitted kernels cannot publish a heap entry, so they
        // do not need to save/restore the thread-local allocation origin on
        // every native instruction. Allocation-bearing operations retain the
        // scope, as do defensive callers whose operation contract is not yet
        // trusted by this owner.
        std::optional<ComponentHeap::AllocationOriginScope> origin;
        if (!trusted_admitted || operation.requires_allocation())
            origin.emplace(*heap_, origin_kind);
        if (vj::runtime::startup_trace_process_enabled() &&
            (origin_kind == ComponentHeap::AllocationOrigin::AggregateBuild ||
             origin_kind == ComponentHeap::AllocationOrigin::AggregateAppend))
            heap_->record_aggregate_function(origin_kind, operation.function());
        if (origin_kind == ComponentHeap::AllocationOrigin::AggregateBuild ||
            origin_kind == ComponentHeap::AllocationOrigin::AggregateAppend)
            trace_aggregate_function(operation);
        error.clear();
        if (!trusted_admitted) {
            // Ordinary callers retain the complete defensive identity proof.
            // The admitted path is reached only through the private operation
            // owner after ComponentJobFrames has authenticated this exact
            // immutable operation, frame layout, and reference owner.
            const bool bad_program = !program_ || operation.function() >= (program_ ? program_->functions().size() : 0);
            if(!bad_program && !owner)owner=program_->function_plan(operation.function(),error);
            const bool bad_plan = !bad_program && (!owner || !owner->frame || owner->frame->owner().get()!=program_->shapes().get());
            const bool bad_instruction = !bad_program && !bad_plan &&
                operation.instruction() >= owner->operations.size();
            const bool bad_operation = !bad_program && !bad_plan && !bad_instruction &&
                &owner->operations[operation.instruction()] != &operation;
            const bool bad_frame = !bad_program && frame.layout().get() != operation.frame();
            const bool bad_references = frame.references().get() != references_.get();
            if (bad_program || bad_plan || bad_instruction || bad_operation || bad_frame || bad_references) {
                error = "agg-owner fn=" + std::to_string(operation.function()) +
                    " ins=" + std::to_string(operation.instruction()) +
                    " mismatch=" + std::string(bad_program ? "program" : bad_plan ? "plan" :
                        bad_instruction ? "instruction" : bad_operation ? "operation" :
                        bad_frame ? "frame" : "references");
                return false;
            }
            if(thread_!=current_thread_id() || busy_ || !program_ || !literals_){
                error="synchronous aggregate execution requires its exact borrowed frame owner";return false;
            }
        }
        const bool allocating_kernel=operation.kind()==Kind::ArrayBuild || operation.kind()==Kind::ArrayUpdate || operation.kind()==Kind::ArrayAppend || operation.kind()==Kind::ArrayExtend || operation.kind()==Kind::Literal || operation.kind()==Kind::AnyBox || operation.kind()==Kind::AnyDisplay || operation.kind()==Kind::AnyUnbox || operation.kind()==Kind::InterfaceBox || (operation.kind() >= Kind::ObjectConstruct && operation.kind() <= Kind::ObjectSpread) || operation.kind()==Kind::ObjectEqual || operation.kind()==Kind::ObjectIndex || operation.kind()==Kind::ObjectIndexWrite;
        if(!trusted_admitted && ((!operation.nonallocating() && !(allocating && allocating_kernel)) || operation.kind()==Kind::String)){
            error = "borrowed aggregate operation is outside its nonallocating contract (function=" +
                std::to_string(operation.function()) + ", instruction=" +
                std::to_string(operation.instruction()) + ", kind=" +
                std::to_string(static_cast<unsigned>(operation.kind())) +
                ", requires=" + std::to_string(operation.requires_allocation()) +
                ", nonalloc=" + std::to_string(operation.nonallocating()) +
                ", allocating=" + std::to_string(allocating) + ")";
            return false;
        }
        std::optional<Busy> guard;
        if(acquire_busy)guard.emplace(busy_);
        if (trusted_admitted && operation.kind() == Kind::ArrayRead) {
            const auto operands = operation.operands();
            const auto& ranges = operation.frame()->ranges().values;
            if (!admitted_key || operands.size() != 2 ||
                operation.aggregate_shape() >= program_->shapes()->layouts().size() ||
                operation.result() >= ranges.size() ||
                operands[0].value >= ranges.size() || operands[1].value >= ranges.size()) {
                error = "admitted array read differs from its checked frame";
                return false;
            }
            const auto array_words = frame.read_admitted(operands[0].value,
                ranges[operands[0].value], *admitted_key, error);
            if (!error.empty()) return false;
            const auto index_words = frame.read_admitted(operands[1].value,
                ranges[operands[1].value], *admitted_key, error);
            if (!error.empty()) return false;
            if (array_words.size() != 1 || index_words.size() != 1) {
                error = "admitted array read operands differ from their checked shapes";
                return false;
            }
            const VjValue array{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), array_words[0]};
            const auto element = heap_->array_element(operation.aggregate_shape(), array,
                index_words[0], error);
            if (!element) return false;
            return frame.publish_admitted(operation.result(), ranges[operation.result()],
                *element, *admitted_key, error);
        }
        if (allocating && !trusted_admitted && operation.kind() == Kind::ArrayAppend &&
            owner && owner->certified_local_array_append(operation.instruction())) {
            const auto operands = operation.operands();
            const auto shape = operation.aggregate_shape();
            const auto word = program_->shapes()->graph().identity(shape);
            if (operands.size() != 2 || !word || shape != operation.result_shape() ||
                owner->frame.get() != frame.layout().get()) {
                error = "certified array append differs from its checked operation";
                return false;
            }
            const auto source = frame.read(operands[0].value, error);
            if (!error.empty()) return false;
            const auto replacement = frame.read(operands[1].value, error);
            if (!error.empty()) return false;
            if (source.size() != 1) {
                error = "certified array append receiver is not a heap handle";
                return false;
            }
            const auto payload = source.front();
            return frame.publish_after_certified_append(operation.result(), shape, payload, [&] {
                return heap_->append_certified_local_array(*word,
                    VjValue{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), payload}, replacement, error).has_value();
            }, error);
        }
        if (operation.kind() == Kind::RecordBuild) {
            return frame.publish_record_build(operation.result(), operation.operands(), error);
        }
        if (operation.kind() == Kind::RecordUpdate) {
            if (operation.operands().size() != 3) {
                error="canonical record update requires source, index and replacement operands";return false;
            }
            std::uint64_t index=0;
            if (!frame.scalar(operation.operands()[1].value,index,error))
                return false;
            if (index>UINT32_MAX) {
                error="canonical record update field index exceeds the supported range";
                return false;
            }
            return frame.publish_record_update(operation.result(), operation.operands()[0].value,
                static_cast<std::uint32_t>(index), operation.operands()[2].value, error);
        }
            return compute(operation,frame,admitted,admitted_key,[&](auto output,auto& detail){
                if (operation.kind() == Kind::InterfaceMethod) {
                    const auto& graph = program_->shapes()->graph();
                    if (output.size() != 1 || output.front() > UINT32_MAX ||
                        operation.result_shape() >= graph.nodes().size() ||
                        graph.nodes()[operation.result_shape()].kind != IR_TYPE_FUNCTION) {
                        detail = "interface method result is not a checked function value";
                        return false;
                    }
                    const auto target = static_cast<std::uint32_t>(output.front());
                    if (target >= program_->functions().size()) {
                        detail = "interface method result names an absent executable function";
                        return false;
                    }
                    const auto signature = program_->functions()[target].signature;
                    if (!signature || signature - 1 >= graph.nodes().size() ||
                        graph.nodes()[signature - 1].kind != IR_TYPE_FUNCTION)
                        return false;
                    return frame.publish_interface_method_reference(
                        operation.result(), signature - 1, target, detail);
                }
                if(admitted)return frame.publish_admitted(operation.result(),
                    operation.frame()->ranges().values[operation.result()],output,*admitted_key,detail);
                return frame.publish(operation.result(),output,detail);
            },
            [&](std::uint32_t source,std::uint32_t child,auto words,auto& detail){
                // The checked aggregate plan has already selected the exact
                // projection span.  On the capability-gated admitted path,
                // publish that span directly instead of rebuilding a public
                // CanonicalValue and repeating range, initialization, shape,
                // and active-variant checks.  The defensive path below stays
                // unchanged for ordinary callers.
                if(admitted){
                    const auto& graph=program_->shapes()->graph();
                    const auto& aggregate=graph.nodes()[operation.aggregate_shape()];
                    const auto expected=child==UINT32_MAX ? operation.aggregate_shape() :
                        (child<aggregate.children.size() ? aggregate.children[child] : UINT32_MAX);
                    if(expected==UINT32_MAX || !graph.equivalent(expected,operation.result_shape())){
                        // A native projection may be more specific than the
                        // aggregate operation's public result shape.  That is
                        // a valid deoptimization boundary: preserve the
                        // checked projection path instead of turning a
                        // semantically valid request into an internal error.
                        return frame.with_value(source,[&](const auto& input){
                            if(child==UINT32_MAX)return frame.publish(operation.result(),input,detail);
                            return frame.with_child(input,child,[&](const auto& projected){
                                return frame.publish(operation.result(),projected,detail);
                            },detail);
                        },detail);
                    }
                    return frame.publish_admitted(operation.result(),
                        operation.frame()->ranges().values[operation.result()],words,*admitted_key,detail);
                }
                return frame.with_value(source,[&](const auto& input){
                    if(child==UINT32_MAX){
                        return frame.publish(operation.result(),input,detail);
                    }
                    return frame.with_child(input,child,[&](const auto& projected){
                        return frame.publish(operation.result(),projected,detail);
                    },detail);
                },detail);
            },error);
    }
private:
    template<class Frame,class Publish,class Project>
    bool compute(const ComponentOperationPlan& operation,const Frame& frame,bool admitted,
        const ComponentAdmittedExecutionKey* admitted_key,Publish publish,Project project,std::string& error){
        const auto kind=operation.kind();
        const auto& shapes = *program_->shapes();
        const auto result_shape = operation.result_shape();
        output_.clear(); arguments_.clear();
        // Borrowed operand spans and unrooted scratch words end with this call.
        struct ScratchScope {
            std::vector<std::uint64_t>& output;
            std::vector<std::span<const std::uint64_t>>& arguments;
            ~ScratchScope(){arguments.clear();output.clear();}
        } scratch{output_,arguments_};
        auto& output = output_;
        if (kind == Kind::Literal) {
            const auto word = literals_->load(operation.frame()->owner()->graph(),operation.function(),
                operation.instruction(),result_shape,operation.literal(),error);
            if (!word) return false;
            output = {*word};
        } else {
            auto& arguments = arguments_;
            for (const auto operand:operation.operands()) {
                const auto id = operand.value;
                arguments.push_back(admitted ? frame.read_admitted(id,
                    operation.frame()->ranges().values[id],*admitted_key,error) : frame.read(id, error));
                if (!error.empty()) return false;
            }
            if (kind >= Kind::ObjectConstruct && kind <= Kind::ObjectIndexWrite) {
                const auto& graph = shapes.graph();
                const auto reference = [&](std::uint64_t payload) {
                    return VjValue{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), payload};
                };
                if (kind == Kind::ObjectEqual &&
                    graph.nodes()[operation.frame()->ranges().values[operation.operands()[0].value].shape].kind == IR_TYPE_FUNCTION) {
                    // Function words identify a named target or a particular closure environment.
                    output = {arguments[0][0] == arguments[1][0] ? 1u : 0u};
                    return publish(output, error);
                }
                const auto any_word = graph.identity(kind == Kind::ObjectEqual ? operation.aggregate_shape() : result_shape);
                if (!any_word) { error = "object operation lacks its Any shape"; return false; }
                if (kind == Kind::ObjectEqual) {
                    bool equal = false;
                    if (!ComponentJson::equal_dynamic(heap_, *any_word, reference(arguments[0][0]),
                            reference(arguments[1][0]), equal, error)) return false;
                    output = {equal ? 1u : 0u}; return publish(output, error);
                }
                if (kind == Kind::ObjectConstruct) {
                    const auto node = std::find_if(graph.nodes().begin(), graph.nodes().end(),
                        [](const auto& item) { return item.kind == IR_TYPE_DYNAMIC_OBJECT; });
                    if (node == graph.nodes().end()) { error = "object constructor lacks its dynamic shape"; return false; }
                    const auto object_word = graph.identity(static_cast<std::uint32_t>(node - graph.nodes().begin()));
                    const auto object = object_word ? heap_->make_dynamic_object(*object_word, error) : std::nullopt;
                    if (!object) return false;
                    const std::array<std::uint64_t, 1> words{object->payload};
                    const auto result = heap_->make_any(*any_word, *object_word, words, error);
                    if (!result) return false;
                    output = {result->payload};
                    return publish(output, error);
                }
                const auto receiver = heap_->any_view(operation.aggregate_shape(), reference(arguments[0][0]), error);
                const auto receiver_shape = receiver ? receiver->dynamic_type_word - 1 : UINT32_MAX;
                if (kind == Kind::ObjectIndex || kind == Kind::ObjectIndexWrite) {
                    if (!receiver) return false;
                    const auto position = std::bit_cast<std::int64_t>(arguments[1][0]);
                    if (graph.nodes()[receiver_shape].kind == IR_TYPE_ARRAY) {
                        const auto array = heap_->array_view(receiver_shape, reference(receiver->words[0]), error);
                        if (!array) return false;
                        if (position >= 0 && static_cast<std::uint64_t>(position) < array->size()) {
                            if (kind == Kind::ObjectIndexWrite) {
                                const auto element_shape = graph.nodes()[receiver_shape].children[0];
                                std::vector<std::uint64_t> replacement;
                                if (!cast_dynamic_value(*heap_, operation.aggregate_shape(), arguments[2],
                                        element_shape, replacement, error)) return false;
                                const auto updated = heap_->make_array_update(receiver->dynamic_type_word,
                                    reference(receiver->words[0]), static_cast<std::size_t>(position), replacement, false, error);
                                if (!updated) return false;
                                const std::array<std::uint64_t, 1> words{updated->payload};
                                const auto boxed = heap_->make_any(*any_word, receiver->dynamic_type_word, words, error);
                                if (!boxed) return false;
                                output = {boxed->payload}; return publish(output, error);
                            }
                            const auto element = array->get(static_cast<std::size_t>(position));
                            if (!element) { error = "dynamic array index is missing"; return false; }
                            const auto element_shape = graph.nodes()[receiver_shape].children[0];
                            if (graph.nodes()[element_shape].kind == IR_TYPE_ANY) return publish(*element, error);
                            const auto boxed = heap_->make_any(*any_word, *graph.identity(element_shape), *element, error);
                            if (!boxed) return false;
                            output = {boxed->payload}; return publish(output, error);
                        }
                    }
                    if (kind == Kind::ObjectIndexWrite) return publish(arguments[0], error);
                    const auto null_type = std::find_if(graph.nodes().begin(), graph.nodes().end(),
                        [](const auto& item) { return item.kind == IR_TYPE_NULL; });
                    if (null_type == graph.nodes().end()) { error = "dynamic array index lacks its null shape"; return false; }
                    const auto null_word = graph.identity(static_cast<std::uint32_t>(null_type - graph.nodes().begin()));
                    const auto result = null_word ? heap_->make_any(*any_word, *null_word, component_null_words, error) : std::nullopt;
                    if (!result) return false;
                    output = {result->payload}; return publish(output, error);
                }
                const bool dynamic_object = receiver && graph.nodes()[receiver_shape].kind == IR_TYPE_DYNAMIC_OBJECT;
                const bool json_object = receiver && shapes.layouts()[receiver_shape].resource_kind ==
                    static_cast<std::uint32_t>(VJCompilerHostType::JsonObject);
                if (!receiver || (!dynamic_object && !json_object)) {
                    if (error.empty()) error = "object operation requires an object receiver";
                    return false;
                }
                if (kind == Kind::ObjectNarrow) return publish(arguments[0], error);
                const auto object = reference(receiver->words[0]);
                if (kind == Kind::ObjectRead || kind == Kind::ObjectWrite) {
                    const auto name = heap_->string(reference(arguments[1][0]), error);
                    if (!name) return false;
                    if (kind == Kind::ObjectWrite) {
                        const auto value = reference(arguments[2][0]);
                        if (dynamic_object ? !heap_->set_dynamic_object_field(object, *name, value, error)
                            : !ComponentJson::write_object_field(heap_, *any_word, receiver->dynamic_type_word,
                                object, *name, value, error)) return false;
                        return publish(arguments[0], error);
                    }
                    const auto field = dynamic_object ? heap_->dynamic_object_field(object, *name, error)
                        : ComponentJson::read_object_field(heap_, *any_word, receiver->dynamic_type_word, object, *name, error);
                    if (!error.empty()) return false;
                    if (field) { output = {field->payload}; return publish(output, error); }
                    const auto null_type = std::find_if(graph.nodes().begin(), graph.nodes().end(),
                        [](const auto& item) { return item.kind == IR_TYPE_NULL; });
                    if (null_type == graph.nodes().end()) { error = "object lookup lacks its null shape"; return false; }
                    const auto null_word = graph.identity(static_cast<std::uint32_t>(null_type - graph.nodes().begin()));
                    const auto result = null_word ? heap_->make_any(*any_word, *null_word, component_null_words, error) : std::nullopt;
                    if (!result) return false;
                    output = {result->payload}; return publish(output, error);
                }
                const auto merged = ComponentJson::merge_object_snapshots(heap_, *any_word,
                    reference(arguments[0][0]), reference(arguments[1][0]), error);
                if (!merged) return false;
                output = {merged->payload}; return publish(output, error);
            }
            if (kind == Kind::AnyBox) {
                const auto result_word = shapes.graph().identity(result_shape);
                const auto dynamic_word = shapes.graph().identity(operation.aggregate_shape());
                if (!result_word || !dynamic_word || arguments.size() != 1) { error = "Any box lacks checked shapes"; return false; }
                const auto value = heap_->make_any(*result_word, *dynamic_word, arguments[0], error);
                if (!value) return false;
                output = {value->payload};
                return publish(std::span<const std::uint64_t>(output), error);
            }
            if (kind == Kind::AnyDisplay) {
                if (arguments.size() != 1) { error = "Any display lacks its operand"; return false; }
                std::string text;
                if (!display_any_value(operation.aggregate_shape(), arguments[0], text, error)) return false;
                const auto result_word = shapes.graph().identity(result_shape);
                if (!result_word) { error = "Any display lacks its String shape"; return false; }
                const auto value = heap_->make_string_owned(*result_word, std::move(text), error);
                if (!value) return false;
                output = {value->payload};
                return publish(std::span<const std::uint64_t>(output), error);
            }
            if (kind == Kind::AnyUnbox || kind == Kind::AnyMatchesCallable) {
                if (arguments.size() != 1 || arguments[0].size() != 1) {
                    error = "Any cast lacks its operand"; return false;
                }
                const auto value = heap_->any_view(operation.aggregate_shape(),
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), arguments[0][0]}, error);
                if (!value) return false;
                if (kind == Kind::AnyMatchesCallable) {
                    output = {static_cast<std::uint64_t>(value->dynamic_type_word == operation.operation_index())};
                    return publish(output, error);
                }
                if (!cast_dynamic_value(*heap_, value->dynamic_type_word - 1, value->words,
                        result_shape, output, error)) return false;
                return publish(output, error);
            }
            if (kind == Kind::InterfaceBox) {
                const auto interface_word = shapes.graph().identity(result_shape);
                const auto concrete_word = shapes.graph().identity(operation.aggregate_shape());
                if (!interface_word || !concrete_word || arguments.empty() ||
                    arguments.size() - 1 > UINT32_MAX) {
                    error = "interface box lacks checked shapes, a concrete value, or method entries";
                    return false;
                }
                std::vector<std::uint32_t> methods;
                methods.reserve(arguments.size() - 1);
                for (std::size_t index = 1; index < arguments.size(); ++index) {
                    if (arguments[index].size() != 1 || arguments[index][0] > UINT32_MAX) {
                        error = "interface box method entry is not an admitted function identity";
                        return false;
                    }
                    methods.push_back(static_cast<std::uint32_t>(arguments[index][0]));
                }
                const auto value = heap_->make_interface(*interface_word, *concrete_word,
                    arguments.front(), methods, error);
                if (!value) return false;
                output = {value->payload};
                return publish(std::span<const std::uint64_t>(output), error);
            }
            if (kind == Kind::InterfaceMethod) {
                if (arguments.size() != 1 || arguments.front().size() != 1 ||
                    operation.operation_index() == UINT32_MAX) {
                    error = "interface method lookup lacks its receiver or method index";
                    return false;
                }
                const auto interface_word = operation.host_result_type_index();
                if (!interface_word || interface_word > shapes.graph().nodes().size()) {
                    error = "interface method lookup lacks its checked interface identity";
                    return false;
                }
                const auto view = heap_->interface_view(interface_word - 1,
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), arguments.front()[0]}, error);
                if (!view) return false;
                if (operation.operation_index() >= view->methods.size()) {
                    error = "interface method index is outside the boxed method table";
                    return false;
                }
                output = {view->methods[operation.operation_index()]};
                return publish(std::span<const std::uint64_t>(output), error);
            }
            if ((kind >= Kind::VariantBuild && kind <= Kind::OptionalUnwrap) || kind == Kind::OptionalUndefined) {
                std::optional<std::uint32_t> projection;std::span<const std::uint64_t> projected_words;
                if(!tagged(operation,operation.aggregate_shape(),arguments,output,projection,projected_words,error))return false;
                if(projection)return project(operation.operands()[0].value,*projection,projected_words,error);
                return publish(std::span<const std::uint64_t>(output),error);
            }
            const auto aggregate_shape=operation.aggregate_shape();
            const auto& type=shapes.graph().nodes()[aggregate_shape];
            const auto& layout=shapes.layouts()[aggregate_shape];
            const bool array=kind==Kind::ArrayBuild || kind==Kind::ArrayRead || kind==Kind::ArrayUpdate ||
                kind==Kind::ArrayCopy || kind==Kind::ArrayLength || kind==Kind::ArrayAppend || kind==Kind::ArrayExtend;
            if((array && type.kind!=IR_TYPE_ARRAY) || (!array && layout.kind!=ValueLayoutKind::Record)){
                error="component aggregate instruction has a nonaggregate storage shape";return false;
            }
            if (!array) {
                if (kind == Kind::RecordBuild) {
                    output.resize(layout.words);
                    for (std::size_t field = 0; field < arguments.size(); ++field)
                        std::copy(arguments[field].begin(), arguments[field].end(), output.begin() + layout.child_offsets[field]);
                } else if (kind == Kind::RecordCopy) { error="value copy belongs to canonical frame transfer"; return false; }
                else {
                    const auto index = arguments[1][0];
                    if (index >= type.children.size()) { error = "component record index is out of bounds"; return false; }
                    const auto offset = layout.child_offsets[index], count = shapes.layouts()[type.children[index]].words;
                    if (kind == Kind::RecordRead)
                        return project(operation.operands()[0].value,
                            static_cast<std::uint32_t>(index),arguments[0].subspan(offset,count),error);
                    else if (kind == Kind::RecordUpdate) {
                        output.assign(arguments[0].begin(), arguments[0].end());
                        std::copy(arguments[2].begin(), arguments[2].end(), output.begin() + offset);
                    } else { error = "component record operation is unsupported"; return false; }
                }
            } else {
                const auto aggregate_word = *shapes.graph().identity(aggregate_shape);
                const auto reference = [&](std::uint64_t payload) { return VjValue{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), payload}; };
                if (kind == Kind::ArrayBuild) {
                    const auto components = heap_->array_component_count(aggregate_word, arguments.size(), error);
                    if (!components) return false;
                    std::vector<std::uint64_t> elements; elements.reserve(*components);
                    for (const auto arg : arguments) elements.insert(elements.end(), arg.begin(), arg.end());
                    const auto value = heap_->make_array_owned(aggregate_word, arguments.size(), std::move(elements), error);
                    if (!value) return false;
                    output = {value->payload};
                } else if (kind == Kind::ArrayRead) {
                    const auto element = heap_->array_element(
                        aggregate_shape, reference(arguments[0][0]), arguments[1][0], error);
                    if (!element) return false;
                    output.assign(element->begin(), element->end());
                } else {
                    const auto source = reference(arguments[0][0]);
                    if (!heap_->validate(aggregate_shape, source, error)) return false;
                    const auto count = heap_->array_count(source, error); if (!count) return false;
                    if (kind == Kind::ArrayCopy) { error="value copy belongs to canonical frame transfer"; return false; }
                    else if (kind == Kind::ArrayLength) {
                        if (*count > INT64_MAX) { error = "component array length exceeds language integer range"; return false; }
                        output = {static_cast<std::uint64_t>(*count)};
                    } else {
                        const bool append = kind == Kind::ArrayAppend;
                        if (kind == Kind::ArrayExtend) {
                            if (arguments.size() != 2) { error = "array extend requires source and extension"; return false; }
                            const auto extension = reference(arguments[1][0]);
                            if (!heap_->validate(aggregate_shape, extension, error)) return false;
                            const auto value = heap_->make_array_extend(aggregate_word, source, extension, error);
                            if (!value) return false;
                            output = {value->payload};
                            return publish(std::span<const std::uint64_t>(output), error);
                        }
                        const auto index = append ? *count : arguments[1][0];
                        if (!append && (index > INT64_MAX || index >= *count)) {
                            error = "component array index requires a nonnegative in-bounds integer"; return false;
                        }
                        if (kind == Kind::ArrayUpdate || append) {
                            if (append && *count == SIZE_MAX) { error = "component array length overflow"; return false; }
                            const auto replacement = arguments[append ? 1 : 2];
                            const auto value = heap_->make_array_update(aggregate_word, source, index, replacement, append, error);
                            if (!value) return false;
                            output = {value->payload};
                        } else { error = "component array operation is unsupported"; return false; }
                    }
                }
            }
        }
        return publish(std::span<const std::uint64_t>(output), error);
    }

};

} // namespace vj::engine::cpp
