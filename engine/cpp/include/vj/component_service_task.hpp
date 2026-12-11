#pragma once
#include "vj/thread_identity.hpp"
#include "vj/component_task_store.hpp"

namespace vj::engine::cpp {
// An external service owns its rooted Task and resolver on the execution thread.
class ComponentServiceTask final {
    friend class ComponentTimerService;
    struct Counter {std::uint32_t pending=0;};
    std::shared_ptr<Counter> counter_;
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ComponentTaskStore> tasks_;
    ComponentTaskStore::Publication publication_;
    ConstructionRoots::Node registration_;
    unsigned completion_=0;
    bool pending_=false;
    const std::thread::id thread_=current_thread_id();
    ComponentServiceTask(std::shared_ptr<Counter> counter,std::shared_ptr<const CheckedValueLayouts> shapes,std::shared_ptr<ConstructionRoots> roots,std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ComponentTaskStore> tasks)
        :counter_(std::move(counter)),shapes_(std::move(shapes)),roots_(std::move(roots)),references_(std::move(references)),tasks_(std::move(tasks)){}
    void publish(ComponentTaskStore::Publication publication,unsigned completion){
        publication_=std::move(publication);completion_=completion;pending_=true;
        if(counter_)++counter_->pending;
        registration_.source={nullptr,this,enumerate};roots_->attach(registration_);
    }
    static bool enumerate(const void* opaque,RootSink sink,void* context,std::string& error){
        const auto& self=*static_cast<const ComponentServiceTask*>(opaque);
        return sink(context,std::span<const VjValue>(&self.publication_.task,1),error);
    }
    void settled() noexcept{pending_=false;if(counter_)--counter_->pending;}
    bool pending_owner(std::string& error) const {
        error.clear();
        if(thread_!=current_thread_id() || !pending_ || !roots_->belongs_to(*references_)){
            error="service Task is not pending on its execution owner";return false;
        }
        return true;
    }
    static std::unique_ptr<ComponentServiceTask> create_bound(
        std::shared_ptr<const CheckedValueLayouts> shapes,
        std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots,std::shared_ptr<ComponentTaskStore> tasks,
        unsigned task_word,std::shared_ptr<Counter> counter,std::string& error) {
        error.clear();
        if(!shapes || !references || !roots || !tasks ||
            !roots->belongs_to(*references) || !tasks->belongs_to(*shapes,*references) ||
            !task_word || task_word>shapes->graph().nodes().size() ||
            shapes->graph().identity(task_word-1)!=std::optional(task_word) ||
            (counter && counter->pending==UINT32_MAX)){
            error="service Task requires its exact live owners and canonical Task identity";return {};
        }
        const auto& node=shapes->graph().nodes()[task_word-1];
        if(node.kind!=IR_TYPE_TASK || node.children.size()!=1){
            error="service Task requires a checked completion type";return {};
        }
        auto lease=std::unique_ptr<ComponentServiceTask>(new ComponentServiceTask(std::move(counter),shapes,std::move(roots),std::move(references),tasks));
        auto publication=tasks->pending(task_word,error);if(!publication)return {};
        lease->publish(std::move(*publication),*shapes->graph().identity(node.children[0]));return lease;
    }
public:
    ComponentServiceTask(const ComponentServiceTask&)=delete;
    ~ComponentServiceTask(){
        if(thread_!=current_thread_id())std::terminate();
        if(pending_)cancel();
        if(registration_.attached)roots_->detach(registration_);
    }
    static std::unique_ptr<ComponentServiceTask> create(
        std::shared_ptr<const CheckedValueLayouts> shapes,
        std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots,std::shared_ptr<ComponentTaskStore> tasks,
        unsigned task_word,std::string& error) {
        return create_bound(std::move(shapes),std::move(references),std::move(roots),std::move(tasks),task_word,{},error);
    }
    VjValue task() const noexcept{return publication_.task;}
    bool pending() const noexcept{return pending_;}
    std::optional<bool> cancellation_requested(std::string& error) const{
        return tasks_->cancellation_requested(publication_.task,error);
    }

    bool fulfill(std::string& error){
        if(!pending_owner(error))return false;
        if(shapes_->graph().nodes()[completion_-1].kind!=IR_TYPE_VOID){
            error="service completion requires its typed value";return false;
        }
        auto value=ValueConstruction::create(shapes_,roots_,completion_,error);
        if(!value || !value->write({},std::span<const std::uint64_t>{},error) || !publication_.resolver->fulfill(*value,error))return false;
        settled();return true;
    }
    bool fulfill(ValueConstruction& value,std::string& error){
        if(!pending_owner(error))return false;
        if(!value.belongs_to(*shapes_,*references_,completion_,*roots_)){
            error="service completion crosses its type, authority or construction registry";return false;
        }
        if(!publication_.resolver->fulfill(value,error))return false;
        settled();return true;
    }
    bool reject(std::string_view diagnostic,std::string& error){
        if(!pending_owner(error) || !publication_.resolver->reject(diagnostic,error))return false;
        settled();return true;
    }
    bool reject_value(ValueConstruction& value,std::string& error){
        if(!pending_owner(error) ||
            !value.belongs_to(*shapes_,*references_,value.type_word(),*roots_)){
            if(error.empty())error="service Task rejection value crosses its type, authority or construction registry";
            return false;
        }
        if(!publication_.resolver->reject_value(value,error))return false;
        settled();return true;
    }
    void cancel() noexcept{
        if(thread_!=current_thread_id())std::terminate();
        if(!pending_)return;
        std::string error;if(!publication_.resolver->cancel(error))std::terminate();settled();
    }
};
}
