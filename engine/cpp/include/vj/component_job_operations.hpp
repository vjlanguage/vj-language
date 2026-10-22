#pragma once
#include "vj/component_aggregate_executor.hpp"
#include "vj/component_string.hpp"
#include <unordered_map>
#include <unordered_set>
namespace vj::engine::cpp {
// Serialized runtime kernels. No frame registration or activation is constructed.
class ComponentJobOperations final {
    friend class ComponentJobFrames;
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    ComponentAggregateExecutor aggregate_;
    // Operation plans belong to one immutable CheckedComponentProgram.  Their
    // structural/type proof is therefore a publication concern, not a request
    // concern.  Keep the proof by operation identity for the lifetime of this
    // serialized runtime owner; a fresh runtime gets a fresh admission set.
    std::unordered_set<const ComponentOperationPlan*> admitted_string_plans_;
    const std::thread::id thread_=std::this_thread::get_id();
    bool busy_=false;
    struct Busy { bool& flag;explicit Busy(bool& f):flag(f){flag=true;}~Busy(){flag=false;} };
    static std::shared_ptr<const CheckedComponentProgram> validate_program(std::shared_ptr<const CheckedComponentProgram> program,
        const std::shared_ptr<ComponentHeap>& heap,const std::shared_ptr<const ComponentReferenceOwner>& references,const std::shared_ptr<ConstructionRoots>& roots){
        if(!program || !heap || !references || !roots || heap->shapes().get()!=program->shapes().get() || !roots->belongs_to(*references) || !heap->belongs_to(*references))
            throw std::invalid_argument("job kernels require exact program, heap and global root authorities");
        return program;
    }
    bool matches(const CheckedComponentProgram& program,const ComponentReferenceOwner& references)const noexcept{
        return thread_==std::this_thread::get_id() && !busy_ && program_.get()==&program && references_.get()==&references && heap_->belongs_to(references);
    }
    static bool allocating_kernel(const ComponentOperationPlan& operation) noexcept {
        return operation.requires_allocation();
    }
    bool admit_string_plan(const ComponentOperationPlan& operation,std::string& error){
        if(operation.kind()!=ComponentOperationPlan::Kind::String)return true;
        if(admitted_string_plans_.find(&operation)!=admitted_string_plans_.end())return true;
        if(!ComponentString::validate_plan(*program_,operation,error))return false;
        admitted_string_plans_.insert(&operation);
        return true;
    }
    std::optional<std::size_t> allocation_entries(const ComponentOperationPlan& operation,ComponentValueAccess& frame,std::string& error){
        if(!matches(*program_,*references_) || !roots_->belongs_to(*references_) || !allocating_kernel(operation) || frame.layout().get()!=operation.frame() || frame.references().get()!=references_.get()){
            error="allocation inspection requires its exact idle kernel owner";return {};
        }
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
    bool execute(const ComponentOperationPlan& operation,ComponentValueAccess& frame,std::string& error,bool allocating=false){
        if(thread_!=std::this_thread::get_id() || busy_ || !roots_->belongs_to(*references_) || (!operation.nonallocating() && !(allocating && allocating_kernel(operation))) ||
            frame.layout().get()!=operation.frame() || frame.references().get()!=references_.get()){
            error="job kernel requires its serialized noncollecting value access";return false;
        }
        if(operation.function()>=program_->functions().size() ||
            operation.instruction()>=program_->functions()[operation.function()].executable->operations.size() ||
            &program_->functions()[operation.function()].executable->operations[operation.instruction()]!=&operation){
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
            return aggregate_.execute_kernel(operation,frame,allocating,nullptr,error);
        }
        if(!admit_string_plan(operation,error))return false;
        std::array<std::span<const std::uint64_t>,3> arguments;
        if(operation.operands().size()>arguments.size()){error="String kernel operand count exceeds its contract";return false;}
        for(std::size_t i=0;i<operation.operands().size();++i){arguments[i]=frame.read(operation.operands()[i].value,error);if(!error.empty())return false;}
        std::uint64_t word=0;const auto result=*program_->shapes()->graph().identity(operation.result_shape());
        if(!ComponentString::compute(*heap_,operation.string_identity(),std::span(arguments).first(operation.operands().size()),result,word,error))return false;
        const std::uint64_t output[]{word};return frame.publish(operation.result(),output,error);
    }
    bool execute_native_admitted(const ComponentOperationPlan& operation,ComponentValueAccess& frame,std::string& error){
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
            if(!admit_string_plan(operation,error))return false;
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
            if(!ComponentString::compute(*heap_,operation.string_identity(),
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
        ComponentValueAccess& frame,std::string& error){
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
            if(!admit_string_plan(operation,error))return false;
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
            if(!ComponentString::compute(*heap_,operation.string_identity(),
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
        ComponentValueAccess& frame,std::string& error){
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
        return execute(operation,frame,error,true) ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
    }
    // Execute an admitted allocating aggregate or bounded string operation
    // while a native activation is borrowed. The demand check is performed
    // before publication; capacity failure returns a scheduler handoff.
    ComponentNativeHelperStatus execute_bounded_allocation(const ComponentOperationPlan& operation,
        ComponentValueAccess& frame,std::string& error){
        if(!matches(*program_,*references_) || operation.nonallocating() || !allocating_kernel(operation)){
            error="bounded allocation admission differs from its checked operation";
            return ComponentNativeHelperStatus::Rejected;
        }
        const auto demand=allocation_entries(operation,frame,error);
        if(!demand)return ComponentNativeHelperStatus::Rejected;
        const auto available=heap_->available_entries(error);
        if(!available)return ComponentNativeHelperStatus::Rejected;
        if(*demand>*available){error.clear();return ComponentNativeHelperStatus::Handoff;}
        return execute(operation,frame,error,true) ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
    }
public:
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
    ~ComponentJobOperations(){if(thread_!=std::this_thread::get_id() || busy_)std::terminate();}
    ComponentAggregateExecutor& aggregate() noexcept { return aggregate_; }
    RootSource root_source()const noexcept{return roots_->root_source();}
};
} // namespace vj::engine::cpp
