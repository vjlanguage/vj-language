#pragma once

#include "vj/component_job_runtime.hpp"
#include <string_view>

namespace vj::engine::cpp {

class ComponentProductSession;

// A retained canonical result, with no mutable frame or boxed payload ABI.
class ComponentProductResult final {
    friend class ComponentProductSession;
    std::shared_ptr<ComponentJobRuntime> job_runtime_;
    std::shared_ptr<ConstructionRoots> job_roots_;
    std::vector<std::uint64_t> job_words_;
    mutable std::vector<std::uint64_t> job_traversal_;
    ConstructionRoots::Node job_registration_;
    unsigned type_word_=0;
    bool failed_=false;
    std::thread::id thread_=std::this_thread::get_id();
    explicit ComponentProductResult(unsigned type_word):type_word_(type_word){}
    static bool enumerate_job(const void* context,RootSink sink,void* sink_context,std::string& error){
        if(!context || !sink){error="job result root requires its owner and sink";return false;}
        const auto& owner=*static_cast<const ComponentProductResult*>(context);
        if(!owner.job_runtime_ || owner.job_words_.empty())return true;
        const auto& shapes=*owner.job_runtime_->heap()->shapes();
        return walk_component_value(shapes,owner.type_word_-1,std::span<const std::uint64_t>(owner.job_words_),{},true,
            owner.job_traversal_,
            [&](std::uint32_t,IRTypeKind kind,std::uint64_t payload){
                const auto tag=kind==IR_TYPE_TASK?VJ_VALUE_TASK_HANDLE:kind==IR_TYPE_FUNCTION?VJ_VALUE_FUNCTION_ID:VJ_VALUE_HEAP_HANDLE;
                const auto arena=kind==IR_TYPE_TASK?owner.job_runtime_->references()->task_arena:owner.job_runtime_->references()->value_arena;
                const VjValue value{tag,arena,payload};
                return sink(sink_context,std::span(&value,1),error);
            },error);
    }
    const ComponentHeap* heap_owner() const noexcept{return job_runtime_?job_runtime_->heap().get():nullptr;}
    const CheckedValueLayouts* shapes_owner() const noexcept{return heap_owner()?heap_owner()->shapes().get():nullptr;}
    void detach_job_root() noexcept {
        if(job_registration_.attached && job_roots_) job_roots_->detach(job_registration_);
    }
    bool valid(std::string& error) const {
        error.clear();
        if(thread_!=std::this_thread::get_id()){error="product result access requires its owner thread";return false;}
        if(!type_word_ || !shapes_owner() || type_word_>shapes_owner()->graph().nodes().size()){
            error="product result is empty or moved from";return false;
        }
        return true;
    }
public:
    struct Segment {
        enum class Kind { Field, Alternative, Index };
        Kind kind;
        std::uint64_t index;
    };
    // Borrowed ranges require the result to remain alive on its owner thread.
    struct View { unsigned type_word;std::span<const std::uint64_t> words; };
    struct Scalar {
        enum class Kind { Void, Boolean, Integer, Float };
        Kind kind;
        std::uint64_t bits;
    };
    static std::optional<ComponentProductResult> admit_job(
        std::shared_ptr<ComponentJobRuntime> runtime, unsigned type_word,
        std::span<const std::uint64_t> words, std::string& error) {
        error.clear();
        if(!runtime || !type_word || !runtime->heap() ||
            type_word>runtime->heap()->shapes()->graph().nodes().size()){
            error="job result requires an admitted checked shape";return {};
        }
        const auto& layout=runtime->heap()->shapes()->layouts()[type_word-1];
        const auto is_void = runtime->heap()->shapes()->graph().nodes()[type_word-1].kind == IR_TYPE_VOID;
        if((is_void ? !words.empty() : words.size()!=layout.words)){
            error="job result words do not match its checked shape (type=" +
                std::to_string(type_word) + ", kind=" +
                std::to_string(static_cast<unsigned>(runtime->heap()->shapes()->graph().nodes()[type_word-1].kind)) +
                ", expected=" + std::to_string(is_void ? 0 : layout.words) +
                ", actual=" + std::to_string(words.size()) + ")";
            return {};
        }
        ComponentProductResult owner(type_word);
        owner.job_runtime_=std::move(runtime);
        owner.job_roots_=owner.job_runtime_->roots();
        owner.job_words_.assign(words.begin(),words.end());
        owner.job_traversal_.resize(std::max<std::size_t>(2,2*layout.traversal_depth));
        if(!walk_component_value(*owner.job_runtime_->heap()->shapes(),type_word-1,
            std::span<const std::uint64_t>(owner.job_words_),{},true,owner.job_traversal_,
            [](std::uint32_t,IRTypeKind,std::uint64_t){return true;},error))return {};
        owner.job_registration_.source={nullptr,&owner,enumerate_job};
        try{owner.job_roots_->attach(owner.job_registration_);}
        catch(const std::exception& exception){error=exception.what();return {};}catch(...){error="job result root registration failed";return {};}
        return owner;
    }
    static std::optional<ComponentProductResult> admit_failure(
        std::shared_ptr<ComponentJobRuntime> runtime,
        const std::shared_ptr<ComponentOwnedValue>& failure,std::string& error){
        error.clear();
        if(!runtime || !failure){error="product failure requires its retained language value";return {};}
        const auto type_word=failure->type_word();
        std::vector<std::uint64_t> words;
        if(!failure->borrow([&](std::span<const std::uint64_t> value,std::string&){
            words.assign(value.begin(),value.end());return true;
        },error))return {};
        auto result=admit_job(std::move(runtime),type_word,words,error);
        if(result)result->failed_=true;
        return result;
    }
    ComponentProductResult(const ComponentProductResult&)=delete;
    ComponentProductResult& operator=(const ComponentProductResult&)=delete;
    ComponentProductResult(ComponentProductResult&& other) noexcept
        :job_runtime_(std::move(other.job_runtime_)),job_roots_(other.job_roots_),
         job_words_(std::move(other.job_words_)),job_traversal_(std::move(other.job_traversal_)),
         type_word_(std::exchange(other.type_word_,0)),failed_(std::exchange(other.failed_,false)),thread_(other.thread_){
        if(other.job_registration_.attached){
            other.job_roots_->detach(other.job_registration_);
            job_registration_.source={nullptr,this,enumerate_job};
            job_roots_->attach(job_registration_);
        }
    }
    ComponentProductResult& operator=(ComponentProductResult&& other) noexcept {
        if(this!=&other){
            detach_job_root();
            job_runtime_=std::move(other.job_runtime_);job_roots_=other.job_roots_;
            job_words_=std::move(other.job_words_);job_traversal_=std::move(other.job_traversal_);
            type_word_=std::exchange(other.type_word_,0);failed_=std::exchange(other.failed_,false);thread_=other.thread_;
            if(other.job_registration_.attached){
                other.job_roots_->detach(other.job_registration_);
                job_registration_.source={nullptr,this,enumerate_job};
                job_roots_->attach(job_registration_);
            }
        }
        return *this;
    }
    ~ComponentProductResult(){
        if(thread_!=std::this_thread::get_id()){
            if(job_registration_.attached)std::terminate();
            return;
        }
        detach_job_root();
    }

    unsigned type_word() const noexcept{return job_runtime_?type_word_:0;}
    bool failed() const noexcept{return failed_;}
    const CheckedTypeNode* type() const noexcept {
        const auto* shapes=shapes_owner();
        if(!shapes || !type_word_ || type_word_>shapes->graph().nodes().size())return nullptr;
        return &shapes->graph().nodes()[type_word_-1];
    }
    const CheckedValueLayouts* layouts() const noexcept{return shapes_owner();}
    std::span<const std::uint64_t> words(std::string& error) const {
        if(!valid(error))return {};
        if(job_runtime_){
            if(type()->kind==IR_TYPE_VOID)return {};
            if(job_words_.size()!=layouts()->layouts()[type_word_-1].words){error="job result words do not match its checked shape";return {};}
            return job_words_;
        }
        if(type()->kind==IR_TYPE_VOID)return {};
        if(job_words_.size()!=layouts()->layouts()[type_word_-1].words){error="product result words do not match its checked shape";return {};}
        return job_words_;
    }
    std::shared_ptr<NativeResource> node_value_resource(std::string& error) const {
        const auto value=words(error);
        if(!error.empty())return {};
        if(!job_runtime_ || !type_word_ ||
            layouts()->layouts()[type_word_-1].resource_kind!=static_cast<std::uint32_t>(VJCompilerHostType::NodeValue) ||
            value.size()!=1){
            error="product result is not a std.nodeTypes.Value";return {};
        }
        return job_runtime_->heap()->resource(
            {VJ_VALUE_HEAP_HANDLE,job_runtime_->heap()->arena_id(),value[0]},type_word_,error);
    }
    std::optional<std::string_view> failure_type_name(std::string& error) const {
        if(!valid(error))return {};
        if(!failed_){error="product result is not a language failure";return {};}
        const auto* failure_type=type();
        if(!failure_type || failure_type->name.empty()){
            error="product failure has no named checked type";return {};
        }
        return std::string_view(failure_type->name.data(),failure_type->name.size());
    }
    std::optional<std::string_view> failure_type_defining_module(std::string& error) const {
        if(!valid(error))return {};
        if(!failed_){error="product result is not a language failure";return {};}
        const auto* failure_type=type();
        if(!failure_type || failure_type->kind!=IR_TYPE_STRUCT ||
            !failure_type->nominal_declaration_id || failure_type->defining_module.empty()){
            error="product failure has no nominal record module identity";return {};
        }
        return std::string_view(failure_type->defining_module.data(),failure_type->defining_module.size());
    }
    std::optional<std::string_view> failure_string_field(std::string_view name,std::string& error) const {
        if(!valid(error))return {};
        if(!failed_){error="product result is not a language failure";return {};}
        const auto* failure_type=type();
        const auto shape=type_word_-1;
        if(!failure_type || layouts()->layouts()[shape].kind!=ValueLayoutKind::Record ||
            failure_type->field_names.size()!=failure_type->children.size()){
            error="product failure field access requires an inline record";return {};
        }
        const auto found=std::find_if(failure_type->field_names.begin(),failure_type->field_names.end(),
            [&](const auto& field){return std::string_view(field.data(),field.size())==name;});
        if(found==failure_type->field_names.end()){
            error="product failure has no field named "+std::string(name);return {};
        }
        if(std::find(std::next(found),failure_type->field_names.end(),*found)!=failure_type->field_names.end()){
            error="product failure field name is ambiguous";return {};
        }
        const Segment field{Segment::Kind::Field,
            static_cast<std::uint64_t>(found-failure_type->field_names.begin())};
        const auto selected=view(std::span<const Segment>(&field,1),error);
        if(!selected)return {};
        const auto value=selected->words;
        if(layouts()->graph().nodes()[selected->type_word-1].kind!=IR_TYPE_STRING || value.size()!=1){
            error="product failure field is not a String";return {};
        }
        return heap_owner()->string({VJ_VALUE_HEAP_HANDLE,heap_owner()->arena_id(),value[0]},error);
    }
    std::optional<ComponentTaskStore::State> task_state(std::string& error) const {
        const auto value=words(error);
        if(!error.empty())return {};
        if(!job_runtime_ || type()->kind!=IR_TYPE_TASK || value.size()!=1){
            error="product result is not a retained Task handle";return {};
        }
        return job_runtime_->tasks()->state(
            {VJ_VALUE_TASK_HANDLE,job_runtime_->references()->task_arena,value[0]},error);
    }
    std::optional<ComponentProductResult> settled_task_result(std::string& error) const {
        const auto state=task_state(error);
        if(!state)return {};
        if(*state!=ComponentTaskStore::State::Fulfilled){
            error=*state==ComponentTaskStore::State::Pending
                ? "product Task is still pending" : "product Task did not fulfill";
            return {};
        }
        const auto& node=type()->children;
        if(node.size()!=1){error="product Task has no canonical completion shape";return {};}
        const auto completion=layouts()->graph().identity(node[0]);
        if(!completion){error="product Task completion shape is not canonical";return {};}
        const auto value=words(error);
        if(!error.empty())return {};
        std::vector<std::uint64_t> result_words;
        const VjValue task{VJ_VALUE_TASK_HANDLE,job_runtime_->references()->task_arena,value[0]};
        if(!job_runtime_->tasks()->borrow_result(task,[&](auto words,std::string&){
            result_words.assign(words.begin(),words.end());return true;
        },error))return {};
        return admit_job(job_runtime_,*completion,result_words,error);
    }
    std::optional<ComponentTaskStore::Failure> task_rejection(std::string& error) const {
        const auto state=task_state(error);
        if(!state)return {};
        if(*state!=ComponentTaskStore::State::Rejected){
            error=*state==ComponentTaskStore::State::Pending
                ? "product Task is still pending" : "product Task did not reject";
            return {};
        }
        const auto value=words(error);
        if(!error.empty())return {};
        return job_runtime_->tasks()->rejection(
            {VJ_VALUE_TASK_HANDLE,job_runtime_->references()->task_arena,value[0]},error);
    }
    std::shared_ptr<NativeResource> task_rejection_node_value_resource(std::string& error) const {
        const auto failure=task_rejection(error);
        if(!failure || !error.empty())return {};
        if(!job_runtime_ || !failure->value){
            error="product Task rejection does not retain a std.nodeTypes.Value";
            return {};
        }
        const auto type_word=failure->value->type_word();
        const auto& shapes=*job_runtime_->heap()->shapes();
        if(!type_word || type_word>shapes.layouts().size() ||
            shapes.layouts()[type_word-1].resource_kind!=static_cast<std::uint32_t>(VJCompilerHostType::NodeValue) ||
            shapes.layouts()[type_word-1].words!=1){
            error="product Task rejection value is not a std.nodeTypes.Value";
            return {};
        }
        std::shared_ptr<NativeResource> resource;
        const bool borrowed=failure->value->borrow([&](std::span<const std::uint64_t> words,
            std::string& detail){
            if(words.size()!=1){
                detail="product Task rejection NodeValue has an invalid checked representation";
                return false;
            }
            resource=job_runtime_->heap()->resource(
                {VJ_VALUE_HEAP_HANDLE,job_runtime_->heap()->arena_id(),words[0]},type_word,detail);
            return static_cast<bool>(resource);
        },error);
        if(!borrowed || !resource)return {};
        return resource;
    }
    std::optional<View> view(std::span<const Segment> path,std::string& error) const {
        const auto root=words(error);if(!error.empty())return {};
        const auto& shapes=*shapes_owner();const auto& graph=shapes.graph();
        View value{type_word_,root};
        for(const auto step:path){
            const auto shape=value.type_word-1;const auto& node=graph.nodes()[shape];const auto& layout=shapes.layouts()[shape];
            if(step.kind==Segment::Kind::Index){
                if(node.kind!=IR_TYPE_ARRAY || value.words.size()!=1 || step.index>SIZE_MAX){error="product index requires an Array";return {};}
                const VjValue handle{VJ_VALUE_HEAP_HANDLE,heap_owner()->arena_id(),value.words[0]};
                if(!heap_owner()->validate(shape,handle,error))return {};
                auto element=heap_owner()->array_element(handle,static_cast<std::size_t>(step.index),error);if(!element)return {};
                value={*graph.identity(node.children[0]),*element};continue;
            }
            if(step.kind==Segment::Kind::Field){
                if(layout.kind!=ValueLayoutKind::Record){error="product field requires an inline record";return {};}
            }else if(step.kind==Segment::Kind::Alternative){
                if(layout.kind!=ValueLayoutKind::Variant || value.words.empty()){error="product alternative requires a tagged value";return {};}
                const auto selected=component_alternative(node,value.words[0],error);if(!selected)return {};
                if(*selected==UINT32_MAX || step.index!=*selected){error="product alternative is absent or inactive";return {};}
            }else{error="product path segment is invalid";return {};}
            if(step.index>=node.children.size()){error="product child is outside its checked shape";return {};}
            const auto child=node.children[step.index],offset=layout.child_offsets[step.index],count=shapes.layouts()[child].words;
            if(offset>value.words.size() || count>value.words.size()-offset){error="product child storage differs from its checked layout";return {};}
            value={*graph.identity(child),value.words.subspan(offset,count)};
        }
        return value;
    }
    std::optional<ComponentProductResult> record_field(std::string_view name,std::string& error) const {
        if(!valid(error))return {};
        if(failed_){error="product record field access requires a successful result";return {};}
        const auto* record=type();
        const auto shape=type_word_-1;
        if(!record || layouts()->layouts()[shape].kind!=ValueLayoutKind::Record ||
            record->field_names.size()!=record->children.size()){
            error="product result field access requires an inline record";return {};
        }
        const auto found=std::find_if(record->field_names.begin(),record->field_names.end(),
            [&](const auto& field){return std::string_view(field.data(),field.size())==name;});
        if(found==record->field_names.end()){
            error="product record has no field named "+std::string(name);return {};
        }
        if(std::find(std::next(found),record->field_names.end(),*found)!=record->field_names.end()){
            error="product record field name is ambiguous";return {};
        }
        const Segment field{Segment::Kind::Field,
            static_cast<std::uint64_t>(found-record->field_names.begin())};
        auto selected=view(std::span<const Segment>(&field,1),error);
        if(!selected)return {};
        return admit_job(job_runtime_,selected->type_word,selected->words,error);
    }
    std::optional<Scalar> scalar_at(std::span<const Segment> path,std::string& error) const {
        auto selected=view(path,error);if(!selected)return {};
        const auto value=selected->words;
        switch(layouts()->graph().nodes()[selected->type_word-1].kind){
            case IR_TYPE_VOID:return Scalar{Scalar::Kind::Void,0};
            case IR_TYPE_I1:
                if(value.size()!=1 || value[0]>1){error="product Bool result is not canonical";return {};}
                return Scalar{Scalar::Kind::Boolean,value[0]};
            case IR_TYPE_I64:
                if(value.size()==1)return Scalar{Scalar::Kind::Integer,value[0]};break;
            case IR_TYPE_F64:
                if(value.size()==1)return Scalar{Scalar::Kind::Float,value[0]};break;
            default:error="product result is not a scalar";return {};
        }
        error="product scalar result has invalid component storage";return {};
    }
    std::optional<Scalar> scalar(std::string& error) const{return scalar_at({},error);}
    std::optional<std::string_view> string_at(std::span<const Segment> path,std::string& error) const {
        auto selected=view(path,error);if(!selected)return {};const auto value=selected->words;
        if(layouts()->graph().nodes()[selected->type_word-1].kind!=IR_TYPE_STRING || value.size()!=1){error="product result is not a String";return {};}
        return heap_owner()->string({VJ_VALUE_HEAP_HANDLE,heap_owner()->arena_id(),value[0]},error);
    }
    std::optional<std::string_view> string(std::string& error) const{return string_at({},error);}
    std::optional<std::size_t> array_size(std::span<const Segment> path,std::string& error) const {
        auto selected=view(path,error);if(!selected)return {};
        const auto shape=selected->type_word-1;
        if(layouts()->graph().nodes()[shape].kind!=IR_TYPE_ARRAY || selected->words.size()!=1){error="product result is not an Array";return {};}
        const VjValue handle{VJ_VALUE_HEAP_HANDLE,heap_owner()->arena_id(),selected->words[0]};
        if(!heap_owner()->validate(shape,handle,error))return {};
        return heap_owner()->array_count(handle,error);
    }
    std::optional<ComponentProductResult> array_item(std::size_t index,std::string& error) const {
        if(!valid(error))return {};
        if(failed_){error="product Array indexing requires a successful result";return {};}
        const Segment item{Segment::Kind::Index,static_cast<std::uint64_t>(index)};
        auto selected=view(std::span<const Segment>(&item,1),error);
        if(!selected)return {};
        return admit_job(job_runtime_,selected->type_word,selected->words,error);
    }
    // UINT32_MAX represents a nullable value's absent alternative.
    std::optional<unsigned> alternative(std::span<const Segment> path,std::string& error) const {
        auto selected=view(path,error);if(!selected)return {};const auto shape=selected->type_word-1;
        if(layouts()->layouts()[shape].kind!=ValueLayoutKind::Variant || selected->words.empty()){error="product result is not a tagged value";return {};}
        return component_alternative(layouts()->graph().nodes()[shape],selected->words[0],error);
    }
};
} // namespace vj::engine::cpp
