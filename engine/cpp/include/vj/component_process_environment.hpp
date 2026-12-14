#pragma once
#include "vj/component_heap.hpp"
#include "vj/component_environment_generation.hpp"
#include "vj/value_construction.hpp"
#include "vj/process_environment.hpp"
#include "vj/process_args.hpp"
#include "vj/compiler_host_contract.hpp"
#include <unordered_map>
#include <vector>

namespace vj::engine::cpp {
class ComponentProcessEnvironment final {
    struct Hash {
        using is_transparent=void;
        std::size_t operator()(std::string_view key) const noexcept{return std::hash<std::string_view>{}(key);}
    };
    std::unordered_map<std::string,std::string,Hash,std::equal_to<>> values_;
    ComponentEnvironmentGeneration generation_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    struct UncaughtExceptionRegistration {
        std::unique_ptr<ComponentOwnedValue> owner;
        ConstructionRoots::Node root;
        VjValue callable{};
        std::uint32_t signature = 0;
    };
    std::vector<std::unique_ptr<UncaughtExceptionRegistration>> uncaught_exception_listeners_;
    const std::thread::id thread_=std::this_thread::get_id();
    bool busy_=false;
    ComponentProcessEnvironment(std::shared_ptr<ComponentHeap> heap,std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots)
        :heap_(std::move(heap)),references_(std::move(references)),roots_(std::move(roots)){}
public:
    struct UncaughtExceptionListener { VjValue callable; std::uint32_t signature = 0; };
    ComponentProcessEnvironment(const ComponentProcessEnvironment&)=delete;
    ~ComponentProcessEnvironment(){
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();
        for(auto& listener:uncaught_exception_listeners_)
            if(listener && listener->root.attached)roots_->detach(listener->root);
    }
    static bool supports(VJCompilerHostIdentity identity) noexcept{
        using I=VJCompilerHostIdentity;return identity==I::EnvironmentGet || identity==I::EnvironmentLookup || identity==I::EnvironmentSet || identity==I::EnvironmentRemove || identity==I::EnvironmentGeneration || identity==I::ProcessOnUncaughtException || identity==I::ArgsSnapshot;
    }
    static std::unique_ptr<ComponentProcessEnvironment> create(std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots,
        std::span<const process_environment::Entry> snapshot,std::string& error){
        error.clear();if(!heap || !references || !roots || !heap->belongs_to(*references) || !roots->belongs_to(*references)){
            error="environment requires its exact idle heap/reference/root domain";return {};}
        auto owner=std::unique_ptr<ComponentProcessEnvironment>(new ComponentProcessEnvironment(std::move(heap),std::move(references),std::move(roots)));
        for(const auto& [key,value]:snapshot){
            if(!process_environment::valid_name(key) || !process_environment::valid_value(value)){error="invalid environment snapshot entry";return {};}
            if(!owner->values_.emplace(key,value).second){error="duplicate environment snapshot name";return {};}
        }return owner;
    }
    bool execute(VJCompilerHostIdentity identity,std::span<const std::span<const std::uint64_t>> arguments,
        unsigned result_word,ValueConstruction& output,std::string& error,std::uint32_t callable_word=0){
        error.clear();if(thread_!=std::this_thread::get_id() || busy_ || !supports(identity) ||
            !output.belongs_to(*heap_->shapes(),*references_,result_word,*roots_)){
            error="environment call requires its exact owner and private result";return false;}
        using I=VJCompilerHostIdentity;
        if(identity==I::ArgsSnapshot){
            const auto& graph=heap_->shapes()->graph();
            if(!arguments.empty() || graph.nodes()[result_word-1].kind!=IR_TYPE_ARRAY ||
                graph.nodes()[result_word-1].children.size()!=1 ||
                graph.nodes()[graph.nodes()[result_word-1].children[0]].kind!=IR_TYPE_STRING){
                error="argument snapshot requires a String array result";return false;
            }
            const auto child=*graph.identity(graph.nodes()[result_word-1].children[0]);
            vj_process_args_ensure_os();
            const auto count=vj_process_args_count();
            if(!heap_->array_component_count(result_word,count,error))return false;
            std::vector<std::uint64_t> values;values.reserve(count);
            for(std::size_t i=0;i<count;++i){
                const auto* text=vj_process_args_at(i);
                if(!text){error="argument snapshot changed during capture";return false;}
                const auto value=heap_->make_string(child,text,error);if(!value)return false;
                values.push_back(value->payload);
            }
            const auto array=heap_->make_array(result_word,count,values,error);if(!array)return false;
            const std::uint64_t words[]{array->payload};return output.write({},words,error);
        }
        if(identity==I::ProcessOnUncaughtException){
            if(arguments.size()!=1 || arguments[0].size()!=1 || !callable_word ||
                heap_->shapes()->graph().nodes()[result_word-1].kind!=IR_TYPE_I1){
                error="uncaughtException registration requires one checked listener and Bool result";return false;
            }
            auto references=references_;
            if(!references){error="uncaughtException registration has no live reference owner";return false;}
            const VjValue callable{VJ_VALUE_FUNCTION_ID,references->value_arena,arguments[0][0]};
            if(!references->validate(references->context.get(),*heap_->shapes(),callable_word-1,callable,error))return false;
            auto construction=ValueConstruction::create(heap_->shapes(),roots_,callable_word,error);
            if(!construction || !construction->write({},arguments[0],error))return false;
            auto retained=construction->seal(error);if(!retained)return false;
            const std::uint64_t registered[]{1};
            if(!output.write({},registered,error))return false;
            auto listener=std::make_unique<UncaughtExceptionRegistration>();
            listener->owner=std::move(retained);
            listener->callable=callable;
            listener->signature=callable_word;
            listener->root.source=listener->owner->root_source();
            uncaught_exception_listeners_.push_back(std::move(listener));
            roots_->attach(uncaught_exception_listeners_.back()->root);
            return true;
        }
        const auto count=identity==I::EnvironmentSet?2u:(identity==I::EnvironmentGeneration?0u:1u);
        if(arguments.size()!=count || (count != 0 && arguments[0].size()!=1) || (count==2 && arguments[1].size()!=1)){error="environment arguments differ";return false;}
        busy_=true;struct Guard{bool& flag;~Guard(){flag=false;}} guard{busy_};
        const auto ref=[&](std::uint64_t payload){return VjValue{VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),payload};};
        const auto& graph=heap_->shapes()->graph();const auto kind=graph.nodes()[result_word-1].kind;
        if(identity==I::EnvironmentGeneration){
            if(kind!=IR_TYPE_I64){error="environment Generation requires Int result";return false;}
            const std::uint64_t words[]{static_cast<std::uint64_t>(generation_.value())};
            return output.write({},words,error);
        }
        auto name=heap_->string(ref(arguments[0][0]),error);if(!name)return false;
        if(!process_environment::valid_name(*name)){error="environment name must be UTF-8, nonempty, without '=' or NUL";return false;}
        if(identity==I::EnvironmentSet){
            if(kind!=IR_TYPE_VOID){error="environment Set requires Void result";return false;}
            auto value=heap_->string(ref(arguments[1][0]),error);if(!value)return false;
            if(!process_environment::valid_value(*value)){error="environment value must be UTF-8 without NUL";return false;}
            std::string key(*name),pending(*value);
            if(!output.write({},std::span<const std::uint64_t>{},error))return false;
            values_.insert_or_assign(std::move(key),std::move(pending));
            generation_.advance();
            return true;
        }
        auto found=values_.find(*name);
        if(identity==I::EnvironmentRemove){
            if(kind!=IR_TYPE_I1){error="environment Remove requires Bool result";return false;}
            const std::uint64_t words[]{found!=values_.end()};if(!output.write({},words,error))return false;
            if(found!=values_.end()) { values_.erase(found); generation_.advance(); }
            return true;
        }
        unsigned string_word=result_word;std::optional<ComponentOptionalLayout> optional;
        if(identity==I::EnvironmentLookup){
            optional=component_optional_layout(*heap_->shapes(),result_word-1,error);if(!optional)return false;
            const auto payload=graph.nodes()[result_word-1].children[optional->child];
            if(graph.nodes()[payload].kind!=IR_TYPE_STRING){error="environment Lookup payload requires String";return false;}string_word=*graph.identity(payload);
        }else if(kind!=IR_TYPE_STRING){error="environment Get requires String result";return false;}
        std::vector<std::uint64_t> words(heap_->shapes()->layouts()[result_word-1].words);
        if(optional){words[0]=found==values_.end()?optional->absent:optional->present;if(found==values_.end())return output.write({},words,error);}
        auto value=heap_->make_string(string_word,found==values_.end()?std::string_view{}:std::string_view(found->second),error);if(!value)return false;
        words[optional?optional->payload_offset:0]=value->payload;return output.write({},words,error);
    }
    std::vector<UncaughtExceptionListener> uncaught_exception_listeners() const {
        if(thread_!=std::this_thread::get_id() || busy_)return {};
        std::vector<UncaughtExceptionListener> result;
        result.reserve(uncaught_exception_listeners_.size());
        for(const auto& listener:uncaught_exception_listeners_){
            if(!listener || !listener->owner || !listener->root.attached || !listener->signature)continue;
            result.push_back({listener->callable,listener->signature});
        }
        return result;
    }
};
}
