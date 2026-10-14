#pragma once
#include "vj/checked_component_program.hpp"
#include "vj/component_value_access.hpp"
#include "vj/root_source.hpp"
#include <algorithm>
#include <thread>
namespace vj::engine::cpp {
// Persistent typed module storage; no activation or registered frame wrapper.
class ComponentModuleState final {
    friend class ComponentJobFrames;
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<const ComponentFrameLayout> layout_;
    std::vector<std::uint64_t> words_,staging_,traversal_;
    std::vector<std::uint8_t> initialized_,destinations_;
    const std::thread::id thread_=std::this_thread::get_id();
    bool busy_=false,collecting_=false;
    struct Busy {bool& flag;explicit Busy(bool& f):flag(f){flag=true;}~Busy(){flag=false;}};
    bool idle(std::string& error)const {
        if(thread_!=std::this_thread::get_id() || busy_ || collecting_){error="module state requires its idle owner thread";return false;}return true;
    }
    bool matches(const CheckedComponentProgram& program,const ComponentReferenceOwner& references)const noexcept {
        return thread_==std::this_thread::get_id() && !busy_ && !collecting_ && program_.get()==&program && references_.get()==&references;
    }
    ComponentModuleState(std::shared_ptr<const CheckedComponentProgram> program,std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<const ComponentFrameLayout> layout)
        :program_(std::move(program)),references_(std::move(references)),layout_(std::move(layout)),
         words_(layout_->storage().component_words),staging_(words_.size()),traversal_(layout_->storage().traversal_words),
         initialized_(layout_->storage().values),destinations_(initialized_.size()){}
    bool execute(const VjCppScalarCfgInstruction& op,ComponentValueAccess& frame,std::string& error){
        error.clear();if(!idle(error))return false;Busy guard(busy_);
        if(frame.layout()->owner().get()!=program_->shapes().get() || frame.references().get()!=references_.get() ||
            op.local_slot>=layout_->ranges().values.size() || (op.opcode!=VJ_CPP_OPCODE_LOAD_GLOBAL && op.opcode!=VJ_CPP_OPCODE_STORE_GLOBAL)){
            error="module transfer differs from its admitted storage owner";return false;
        }
        const auto value=op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL?op.left:op.result;
        const auto& ranges=frame.layout()->ranges().values;
        if(value>=ranges.size() || ranges[value].shape==UINT32_MAX ||
            !program_->shapes()->graph().structurally_equivalent(ranges[value].shape,layout_->ranges().values[op.local_slot].shape)){
            error="module transfer canonical shape differs";return false;
        }
        ComponentValueAccess globals(layout_,references_,words_,staging_,initialized_,destinations_,traversal_);
        if(op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL){const auto input=frame.read(value,error);return error.empty() && globals.publish(op.local_slot,input,error);}
        const auto input=globals.read(op.local_slot,error);return error.empty() && frame.publish(value,input,error);
    }
    static bool enumerate(const void* context,RootSink sink,void* sink_context,std::string& error){
        if(!context || !sink){error="module roots require an owner and sink";return false;}
        auto& state=*static_cast<ComponentModuleState*>(const_cast<void*>(context));
        if(state.thread_!=std::this_thread::get_id() || state.busy_ || !state.collecting_){error="module roots require their frozen owner";return false;}
        Busy guard(state.busy_);const auto& shapes=*state.program_->shapes();
        for(std::size_t i=0;i<state.initialized_.size();++i){if(!state.initialized_[i])continue;const auto at=state.layout_->ranges().values[i];
            if(!walk_component_value(shapes,at.shape,std::span<const std::uint64_t>(state.words_).subspan(at.offset,shapes.layouts()[at.shape].words),{},true,state.traversal_,
                [&](std::uint32_t,IRTypeKind kind,std::uint64_t payload){const VjValue value{kind==IR_TYPE_TASK?VJ_VALUE_TASK_HANDLE:kind==IR_TYPE_FUNCTION?VJ_VALUE_FUNCTION_ID:VJ_VALUE_HEAP_HANDLE,kind==IR_TYPE_TASK?state.references_->task_arena:state.references_->value_arena,payload};return sink(sink_context,std::span(&value,1),error);},error))return false;
        }return true;
    }
public:
    static std::shared_ptr<ComponentModuleState> create(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const ComponentReferenceOwner> references,std::uint32_t max_words,std::string& error){
        error.clear();if(!program || !references || !references->value_arena || !references->task_arena || !references->context || !references->validate){error="module state requires its admitted program and references";return {};}
        const auto& globals=program->source()->owned_tables().globals_;
        if(std::any_of(globals.begin(),globals.end(),[](const auto& global){return global.initialized || global.initial_value.tag || global.initial_value.auxiliary || global.initial_value.payload;})){
            error="module state requires typed initializer publication";return {};
        }
        const auto global_types = program->source()->global_types_snapshot();
        auto layout=ComponentFrameLayout::freeze(program->shapes(),global_types,max_words,error);if(!layout)return {};
        return std::shared_ptr<ComponentModuleState>(new ComponentModuleState(std::move(program),std::move(references),std::move(layout)));
    }
    ComponentModuleState(const ComponentModuleState&)=delete;
    ComponentModuleState& operator=(const ComponentModuleState&)=delete;
    bool belongs_to(const CheckedComponentProgram& program,const ComponentReferenceOwner& references) const noexcept {
        return matches(program,references);
    }
    ~ComponentModuleState(){if(thread_!=std::this_thread::get_id() || busy_ || collecting_)std::terminate();}
    class CollectionLease final {
        ComponentModuleState& owner_;
    public:
        explicit CollectionLease(ComponentModuleState& owner):owner_(owner){std::string error;if(!owner.idle(error))throw std::logic_error(error);owner.collecting_=true;}
        CollectionLease(const CollectionLease&)=delete;
        ~CollectionLease(){if(owner_.thread_!=std::this_thread::get_id() || owner_.busy_ || !owner_.collecting_)std::terminate();owner_.collecting_=false;}
    };
    RootSource root_source(const RootSource* parent=nullptr)const noexcept{return {parent,this,enumerate};}
};
} // namespace vj::engine::cpp
