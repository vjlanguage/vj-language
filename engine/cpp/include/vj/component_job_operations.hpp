#pragma once
#include "vj/thread_identity.hpp"
#include "vj/component_aggregate_executor.hpp"
#include "vj/component_callable_name.hpp"
#include "vj/component_string.hpp"
#include <unordered_map>
namespace vj::engine::cpp {
// Serialized runtime kernels. No frame registration or activation is constructed.
class ComponentJobOperations final {
    friend class ComponentJobFrames;
    friend class ComponentJobScheduler;
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    ComponentAggregateExecutor aggregate_;
    // Operation plans belong to one immutable CheckedComponentProgram.  Their
    // structural/type proof is therefore a publication concern, not a request
    // concern.  Keep the proof by operation identity for the lifetime of this
    // serialized runtime owner; a fresh runtime gets a fresh admission set.
    std::unordered_map<const ComponentOperationPlan*,std::weak_ptr<const CheckedComponentProgram::FunctionPlan>> admitted_string_plans_;
    const std::thread::id thread_=current_thread_id();
    bool busy_=false;
    struct Busy { bool& flag;explicit Busy(bool& f):flag(f){flag=true;}~Busy(){flag=false;} };
    static std::shared_ptr<const CheckedComponentProgram> validate_program(std::shared_ptr<const CheckedComponentProgram> program,
        const std::shared_ptr<ComponentHeap>& heap,const std::shared_ptr<const ComponentReferenceOwner>& references,const std::shared_ptr<ConstructionRoots>& roots){
        if(!program || !heap || !references || !roots || heap->shapes().get()!=program->shapes().get() || !roots->belongs_to(*references) || !heap->belongs_to(*references))
            throw std::invalid_argument("job kernels require exact program, heap and global root authorities");
        return program;
    }
    bool matches(const CheckedComponentProgram& program,const ComponentReferenceOwner& references)const noexcept{
        return thread_==current_thread_id() && !busy_ && program_.get()==&program && references_.get()==&references && heap_->belongs_to(references);
    }
    static bool allocating_kernel(const ComponentOperationPlan& operation) noexcept {
        return operation.requires_allocation();
    }
    bool admit_string_plan(const ComponentOperationPlan& operation,std::string& error,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> owner={}){
        if(operation.kind()!=ComponentOperationPlan::Kind::String)return true;
        if(!owner)owner=program_->function_plan(operation.function(),error);
        if(!owner)return false;
        const auto found=admitted_string_plans_.find(&operation);
        if(found!=admitted_string_plans_.end() && found->second.lock()==owner)return true;
        if(!ComponentString::validate_plan(*program_,operation,error,owner))return false;
        // Weak ownership prevents the cache from extending generation lifetime;
        // cap stale address entries even under repeated invalidation.
        if(admitted_string_plans_.size()>=4096)admitted_string_plans_.clear();
        admitted_string_plans_[&operation]=owner;
        return true;
    }
    bool compute_string_operation(const ComponentOperationPlan& operation,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::uint32_t result, std::uint64_t& output, std::string& error) {
        if (operation.string_identity() == VJCompilerHostIdentity::StringCallableName) {
            const auto facts = ComponentString::facts(*program_, operation.string_identity(), error);
            if (!facts || facts->parameters[0] == 0 || arguments.size() != 1) {
                if (error.empty()) error = "String callable-name host requires one checked Any value";
                return false;
            }
            return ComponentCallableName::compute(*program_, *heap_, facts->parameters[0],
                arguments[0], result, output, error);
        }
        return ComponentString::compute(*heap_, operation.string_identity(),
            arguments, result, output, error);
    }
    bool execute_string_prefix_leaf(const CheckedComponentProgram::NativeCallPlan& call,
        ComponentValueAccess& frame, std::uint32_t destination, std::string& error) {
        if (!matches(*program_, *frame.references()) || !roots_->belongs_to(*references_) ||
            frame.layout().get() != call.caller_plan->frame.get()) return false;
        const auto& leaf = *call.string_prefix_leaf;
        const auto& operation = call.target_plan->operations[leaf.instruction];
        Busy guard(busy_);
        if (!admit_string_plan(operation, error, call.target_plan)) return false;
        std::array<std::span<const std::uint64_t>, 2> arguments;
        for (std::size_t i = 0; i < arguments.size(); ++i) {
            arguments[i] = frame.read(leaf.sources[i], error);
            if (arguments[i].size() != 1) return false;
        }
        std::uint64_t word = 0;
        const auto result = *program_->shapes()->graph().identity(operation.result_shape());
        if (!compute_string_operation(operation, arguments, result, word, error))
            return false;
        return frame.publish(destination, std::span{&word, 1}, error);
    }
    std::optional<std::size_t> allocation_entries(const ComponentOperationPlan& operation,ComponentValueAccess& frame,std::string& error,
        const CheckedComponentProgram::FunctionPlan* owner=nullptr){
        if(!matches(*program_,*references_) || !roots_->belongs_to(*references_) || !allocating_kernel(operation) || frame.layout().get()!=operation.frame() || frame.references().get()!=references_.get()){
            error="allocation inspection requires its exact idle kernel owner";return {};
        }
        if(operation.kind()==ComponentOperationPlan::Kind::ArrayAppend && owner &&
            operation.instruction()<owner->operations.size() &&
            &owner->operations[operation.instruction()]==&operation &&
            owner->certified_local_array_append(operation.instruction()))
            return 0;
        if(operation.kind()==ComponentOperationPlan::Kind::Literal)
            return aggregate_.literal_allocation_entries(operation,error);
        if(operation.kind()!=ComponentOperationPlan::Kind::String)return 1;
        std::array<std::span<const std::uint64_t>,3> arguments;
        if (operation.operands().size() > arguments.size()) {
            error = "String allocation kernel operand count exceeds its contract";
            return {};
        }
        for(std::size_t i=0;i<operation.operands().size();++i){arguments[i]=frame.read(operation.operands()[i].value,error);if(!error.empty())return {};}
        return ComponentString::allocation_entries(*heap_,operation.string_identity(),std::span(arguments).first(operation.operands().size()),*program_->shapes()->graph().identity(operation.result_shape()),error);
    }
    bool execute(const ComponentOperationPlan& operation,ComponentValueAccess& frame,std::string& error,bool allocating=false,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> pinned_plan={}){
        if(thread_!=current_thread_id() || busy_ || !roots_->belongs_to(*references_) || (!operation.nonallocating() && !(allocating && allocating_kernel(operation))) ||
            frame.layout().get()!=operation.frame() || frame.references().get()!=references_.get()){
            error="job kernel requires its serialized noncollecting value access";return false;
        }
        if(!pinned_plan)pinned_plan=program_->function_plan(operation.function(),error);
        if(operation.function()>=program_->functions().size() || !pinned_plan ||
            operation.instruction()>=pinned_plan->operations.size() ||
            &pinned_plan->operations[operation.instruction()]!=&operation){
            error="job kernel requires its exact checked operation identity";return false;
        }
        Busy guard(busy_);
        if (operation.kind()==ComponentOperationPlan::Kind::RecordCopy ||
            operation.kind()==ComponentOperationPlan::Kind::ArrayCopy) {
            if (operation.operands().size()!=1) {
                error="typed aggregate copy requires exactly one source";
                return false;
            }
            return frame.copy(operation.result(),operation.operands()[0].value,error);
        }
        if(operation.kind()!=ComponentOperationPlan::Kind::String){
            return aggregate_.execute_kernel(operation,frame,allocating,nullptr,error,true,false,pinned_plan);
        }
        if(!admit_string_plan(operation,error,pinned_plan))return false;
        std::array<std::span<const std::uint64_t>,3> arguments;
        if(operation.operands().size()>arguments.size()){error="String kernel operand count exceeds its contract";return false;}
        for(std::size_t i=0;i<operation.operands().size();++i){arguments[i]=frame.read(operation.operands()[i].value,error);if(!error.empty())return false;}
        std::uint64_t word=0;const auto result=*program_->shapes()->graph().identity(operation.result_shape());
        if(!compute_string_operation(operation,std::span(arguments).first(operation.operands().size()),result,word,error))return false;
        const std::uint64_t output[]{word};return frame.publish(operation.result(),output,error);
    }
    bool execute_native_admitted(const ComponentOperationPlan& operation,ComponentValueAccess& frame,std::string& error,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> owner={}){
        // This private entry is called only by ComponentJobFrames after the
        // checked operation table and frame were authenticated. The generic
        // owner and identity checks therefore stay at publication, rather
        // than repeating in every native hot-loop iteration.
        if(!operation.nonallocating()){
            error="admitted native kernel requires its noncollecting contract";return false;
        }
        if(operation.kind()==ComponentOperationPlan::Kind::RecordCopy ||
            operation.kind()==ComponentOperationPlan::Kind::ArrayCopy){
            if(operation.operands().size()!=1){
                error="typed aggregate copy requires exactly one source";
                return false;
            }
            return frame.copy(operation.result(),operation.operands()[0].value,error);
        }
        if(operation.kind()==ComponentOperationPlan::Kind::String){
            if(!admit_string_plan(operation,error,owner))return false;
            std::array<std::span<const std::uint64_t>,3> arguments;
            if(operation.operands().size()>arguments.size()){
                error="admitted string kernel operand count exceeds its contract";return false;
            }
            for(std::size_t i=0;i<operation.operands().size();++i){
                arguments[i]=frame.read(operation.operands()[i].value,error);
                if(!error.empty())return false;
            }
            std::uint64_t word=0;
            const auto result=*program_->shapes()->graph().identity(operation.result_shape());
            if(!compute_string_operation(operation,
                std::span(arguments).first(operation.operands().size()),result,word,error))return false;
            const std::uint64_t output[]{word};
            return frame.publish(operation.result(),output,error);
        }
        static const ComponentAdmittedExecutionKey key;
        return aggregate_.execute_native_admitted(operation,frame,key,error);
    }
    // Execute a nonallocating operation after ComponentJobFrames has
    // authenticated the immutable program, function, operation pointer, and
    // frame owner for the current activation.  This is the managed analogue
    // of execute_native_admitted: it preserves the kernel's semantic checks
    // but removes publication checks that were redundantly repeated for every
    // checked instruction.
    bool execute_admitted(const ComponentOperationPlan& operation,
        ComponentValueAccess& frame,std::string& error,std::shared_ptr<const CheckedComponentProgram::FunctionPlan> owner={}){
        if (!operation.nonallocating()) {
            error="admitted managed kernel requires its noncollecting contract";
            return false;
        }
        if (operation.kind()==ComponentOperationPlan::Kind::RecordCopy ||
            operation.kind()==ComponentOperationPlan::Kind::ArrayCopy) {
            if (operation.operands().size()!=1) {
                error="typed aggregate copy requires exactly one source";
                return false;
            }
            return frame.copy(operation.result(),operation.operands()[0].value,error);
        }
        if (operation.kind()==ComponentOperationPlan::Kind::String) {
            if(!admit_string_plan(operation,error,owner))return false;
            std::array<std::span<const std::uint64_t>,3> arguments;
            if(operation.operands().size()>arguments.size()){
                error="admitted string kernel operand count exceeds its contract";
                return false;
            }
            for(std::size_t i=0;i<operation.operands().size();++i){
                arguments[i]=frame.read(operation.operands()[i].value,error);
                if(!error.empty())return false;
            }
            std::uint64_t word=0;
            const auto result=*program_->shapes()->graph().identity(operation.result_shape());
            if(!compute_string_operation(operation,
                std::span(arguments).first(operation.operands().size()),result,word,error))return false;
            const std::uint64_t output[]{word};
            return frame.publish(operation.result(),output,error);
        }
        static const ComponentAdmittedExecutionKey key;
        return aggregate_.execute_admitted(operation,frame,key,error);
    }
    // Execute a scalar allocating kernel while the native frame is borrowed.
    // The caller must use this admission point instead of crossing the generic
    // host continuation: capacity and collection state are checked immediately
    // before publication, and the operation is retried through the scheduler
    // when the heap cannot safely admit its bounded demand.
    ComponentNativeHelperStatus execute_baseline_safe(const ComponentOperationPlan& operation,
        ComponentValueAccess& frame,std::string& error,std::shared_ptr<const CheckedComponentProgram::FunctionPlan> owner={}){
        if(!matches(*program_,*references_) || operation.nonallocating() ||
            operation.kind()!=ComponentOperationPlan::Kind::String ||
            !ComponentStringContract::baseline_safe(operation.string_identity())){
            error="baseline-safe kernel admission differs from its checked operation";
            return ComponentNativeHelperStatus::Rejected;
        }
        const auto demand=allocation_entries(operation,frame,error);
        if(!demand)return ComponentNativeHelperStatus::Rejected;
        const auto available=heap_->available_entries(error);
        if(!available)return ComponentNativeHelperStatus::Rejected;
        // This kernel has a fixed one-entry demand for scalar formatting. The
        // borrowed native frame keeps its inputs and published values rooted,
        // so a collection-debt threshold is not a safety boundary here. Defer
        // collection to the scheduler's quiescent boundary and stop only when
        // the actual bounded capacity is exhausted.
        if(*demand>*available)return ComponentNativeHelperStatus::Handoff;
        return execute(operation,frame,error,true,std::move(owner)) ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
    }
    // Execute an admitted allocating aggregate or bounded string operation
    // while a native activation is borrowed. The demand check is performed
    // before publication; capacity failure returns a scheduler handoff.
    ComponentNativeHelperStatus execute_bounded_allocation(const ComponentOperationPlan& operation,
        ComponentValueAccess& frame,std::string& error,std::shared_ptr<const CheckedComponentProgram::FunctionPlan> owner={}){
        if(!matches(*program_,*references_) || operation.nonallocating() || !allocating_kernel(operation)){
            error="bounded allocation admission differs from its checked operation";
            return ComponentNativeHelperStatus::Rejected;
        }
        const auto demand=allocation_entries(operation,frame,error,owner.get());
        if(!demand)return ComponentNativeHelperStatus::Rejected;
        const auto available=heap_->available_entries(error);
        if(!available)return ComponentNativeHelperStatus::Rejected;
        if(*demand>*available){error.clear();return ComponentNativeHelperStatus::Handoff;}
        if(operation.kind()==ComponentOperationPlan::Kind::String)
            return execute(operation,frame,error,true,std::move(owner))
                ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
        Busy guard(busy_);
        // The aggregate executor authenticates the operation against the
        // frame and pinned plan before it reads or publishes a value.
        return aggregate_.execute_kernel(operation,frame,true,nullptr,error,true,false,std::move(owner))
            ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
    }
public:
    const ComponentOperationPlan* canonical_operation(std::uint32_t function,
        std::size_t instruction,const CheckedComponentProgram::FunctionPlan& pinned_plan) const noexcept {
        if (function >= program_->functions().size() || instruction >= pinned_plan.operations.size()) return nullptr;
        const auto& operation=pinned_plan.operations[instruction];
        return operation.function()==function && operation.instruction()==instruction ? &operation : nullptr;
    }
    bool result_contains_references(const ComponentOperationPlan& operation) const noexcept {
        const auto shape = operation.result_shape();
        return shape < program_->shapes()->layouts().size() &&
            program_->shapes()->layouts()[shape].contains_references;
    }
    // Describes borrowed kernel capability, not operation/frame authority.
    // A borrowed native frame is still an active checked frame whose slots
    // remain visible to the root enumerator. Allocation is therefore safe
    // when the immutable plan is handled by the capacity-checking helper:
    // exhaustion returns Handoff before publication and the checked cursor
    // remains the retry boundary. Boundary plans retain their scheduler-owned
    // host/effect protocol.
    bool supports_borrowed_kernel(const ComponentOperationPlan& operation) const noexcept {
        if (operation.kind() == ComponentOperationPlan::Kind::Boundary) return false;
        if (operation.requires_allocation()) return true;
        // Nonallocating reference results are safe through the ordinary
        // operation executor: execute() publishes with publish_payload(),
        // which validates every embedded reference against this frame's
        // checked reference owner before marking the destination initialized.
        // Keep boundary effects out of this path; they retain their scheduler
        // contract above. This removes an unnecessary handoff for record,
        // array, variant, optional, and string reads without weakening root
        // validation or deoptimization.
        return operation.nonallocating();
    }
    static bool requires_allocation(const ComponentOperationPlan& operation) noexcept {
        return operation.requires_allocation();
    }
    ComponentJobOperations(std::shared_ptr<const CheckedComponentProgram> program,std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots)
        :program_(validate_program(std::move(program),heap,references,roots)),heap_(std::move(heap)),references_(std::move(references)),roots_(std::move(roots)),aggregate_(program_,heap_,references_,roots_){}

    ComponentJobOperations(const ComponentJobOperations&)=delete;
    ComponentJobOperations& operator=(const ComponentJobOperations&)=delete;
    ~ComponentJobOperations(){if(thread_!=current_thread_id() || busy_)std::terminate();}
    ComponentAggregateExecutor& aggregate() noexcept { return aggregate_; }
    RootSource root_source()const noexcept{return roots_->root_source();}
};
} // namespace vj::engine::cpp
