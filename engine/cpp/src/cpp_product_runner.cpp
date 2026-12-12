#include "vj/cpp_product_runner.h"
#include "vj/component_aggregate_executor.hpp"
#include "vj/component_native_callable.hpp"
#include "vj/component_product_session.hpp"
#include "vj/compiler_host_contract.hpp"
#include "cpp_product_diagnostics.hpp"
#include "vj/http_worker_supervisor.hpp"

#include <cstdlib>
#include <exception>
#include <map>
#include <new>
#include <thread>
#include <vector>

using vj::engine::cpp::product_detail::set_error;
using vj::engine::cpp::product_detail::StartupPhaseTimer;
using vj::engine::cpp::ComponentProductSession;
using vj::engine::cpp::ComponentProductResult;
using vj::engine::cpp::CheckedComponentProgram;
using vj::engine::cpp::CheckedSourceProgram;

// Match the standard-library SQLite owner.  A 100 ms product-only timeout
// turns ordinary concurrent write contention into a spurious HTTP 500, while
// the shared database contract already uses a 5 s cancellable busy budget.
static constexpr int kProductSqliteBusyTimeoutMs = vj::engine::cpp::SqliteStorageConfig::default_busy_timeout_milliseconds;
// Product requests may materialize large, validated JSON aggregates before
// their host effects run. Keep one named heap/task/environment budget for
// source, checked-program, and AOT lanes; database capability issuance keeps
// its separate safety cap in ComponentDatabaseCapabilities.
static constexpr std::uint32_t kProductComponentEntryCapacity = 262144;

// Allocate the opaque publication slot before effects; sealing is a noexcept move.
class VjCppProductResult final {
public:
    std::optional<ComponentProductResult> value;
    const std::thread::id thread=std::this_thread::get_id();
};

class VjCppProductArgument final {
public:
    const std::thread::id thread=std::this_thread::get_id();
    std::shared_ptr<vj::engine::cpp::ComponentJobRuntime> runtime;
    std::unique_ptr<vj::engine::cpp::ValueConstruction> value;
    std::uint32_t type_word=0;
};

struct VjCppProductSessionLifecycle final {
    bool closed=false;
};

class VjCppProductExternalTask final {
public:
    const std::thread::id thread=std::this_thread::get_id();
    std::shared_ptr<vj::engine::cpp::ComponentJobRuntime> runtime;
    std::unique_ptr<vj::engine::cpp::ComponentTaskStore::Resolver> resolver;
    std::unique_ptr<vj::engine::cpp::ValueConstruction> task_value;
    std::shared_ptr<VjCppProductSessionLifecycle> session_lifecycle;
    std::uint32_t completion_type_word=0;
    bool settled=false;

    VjCppProductExternalTask(std::shared_ptr<vj::engine::cpp::ComponentJobRuntime> owner,
        std::unique_ptr<vj::engine::cpp::ComponentTaskStore::Resolver> task_resolver,
        std::unique_ptr<vj::engine::cpp::ValueConstruction> value,
        std::shared_ptr<VjCppProductSessionLifecycle> lifecycle, std::uint32_t completion_type)
        :runtime(std::move(owner)),resolver(std::move(task_resolver)),task_value(std::move(value)),
         session_lifecycle(std::move(lifecycle)),completion_type_word(completion_type){}
    ~VjCppProductExternalTask(){
        if(thread!=std::this_thread::get_id())std::terminate();
        if(!settled && resolver){std::string ignored;(void)resolver->cancel(ignored);}
    }
};

void VjCppProductExternalTaskDeleter::operator()(VjCppProductExternalTask* task) const noexcept {
    delete task;
}
void VjCppProductArgumentDeleter::operator()(VjCppProductArgument* argument) const noexcept {
    if(argument && argument->thread!=std::this_thread::get_id())std::terminate();
    delete argument;
}
vj::engine::cpp::ValueConstruction* vj_cpp_product_argument_value(VjCppProductArgument* argument) noexcept {
    return argument && argument->thread==std::this_thread::get_id() ? argument->value.get() : nullptr;
}
bool vj_cpp_product_argument_string(const VjCppProductArgument* argument,std::string* output,
    char* buffer,std::size_t size){
    if(!argument || argument->thread!=std::this_thread::get_id() || !argument->runtime ||
        !argument->value || !output || !argument->type_word){
        set_error(buffer,size,"String extraction requires its live argument owner thread");return false;
    }
    const auto& nodes=argument->runtime->program()->shapes()->graph().nodes();
    if(argument->type_word>nodes.size() || nodes[argument->type_word-1].kind!=IR_TYPE_STRING){
        set_error(buffer,size,"product argument is not a String");return false;
    }
    std::string error;
    const bool success=argument->value->borrow([&](std::span<const std::uint64_t> words,std::string& detail){
        if(words.size()!=1){detail="String product argument must contain one handle";return false;}
        const auto text=argument->runtime->heap()->string(
            {VJ_VALUE_HEAP_HANDLE,argument->runtime->heap()->arena_id(),words[0]},detail);
        if(!text)return false;
        output->assign(*text);
        return true;
    },error);
    set_error(buffer,size,error);
    return success;
}
std::uint32_t vj_cpp_product_argument_type_word(const VjCppProductArgument* argument) noexcept {
    return argument && argument->thread==std::this_thread::get_id() ? argument->type_word : 0;
}

// Source and artifacts share one canonical component execution owner.
class VjCppProductSession final {
    VjCppStartupTraceEventFn startup_trace_event;
    void* startup_trace_context;
    bool standalone_=false,busy_=false;
    const std::thread::id thread_=std::this_thread::get_id();
    std::shared_ptr<VjCppProductSessionLifecycle> lifecycle_=std::make_shared<VjCppProductSessionLifecycle>();
    std::unique_ptr<ComponentProductSession> execution_;
    struct PendingExternalEffect final {
        VjCppProductExternalEffectInfo info{};
        vj::engine::cpp::ComponentJobScheduler::Id id{};
        vj::engine::cpp::ComponentJobFrames::Boundary boundary{};
        std::vector<VjCppProductArgumentOwner> arguments;
    };
    std::map<std::uint64_t,PendingExternalEffect> pending_external_effects_;
    std::uint64_t next_external_effect_ticket_=1;
    struct Busy { bool& flag; explicit Busy(bool& value):flag(value){flag=true;} ~Busy(){flag=false;} };
    VjCppProductArgumentOwner copy_argument(std::uint32_t type_word,
        std::span<const std::uint64_t> words,std::string& error){
        auto result=VjCppProductArgumentOwner(new VjCppProductArgument);
        result->runtime=execution_->runtime();
        result->type_word=type_word;
        result->value=vj::engine::cpp::ValueConstruction::create(
            result->runtime->program()->shapes(),result->runtime->roots(),type_word,error);
        if(!result->value || !result->value->write({},words,error))return {};
        return result;
    }
    vj::engine::cpp::ComponentJobPump::InlineExternalEffect synchronous_external_effect(
        VjCppProductSynchronousExternalEffectHandler handler,void* context){
        if(!handler)return {};
        return [this,handler,context](auto,const auto& boundary,const auto& instruction,
            const auto& body,auto& access,auto& output,std::string& detail){
            using namespace vj::engine::cpp;
            std::uint32_t host_module=UINT32_MAX;
            std::uint32_t ordinal=UINT32_MAX;
            if(instruction.opcode==VJ_CPP_OPCODE_CALL_HOST){
                host_module=instruction.host_module_index;
                ordinal=instruction.host_function_ordinal;
            }else if(instruction.opcode==VJ_CPP_OPCODE_CALL_INDIRECT){
                if(instruction.left==UINT32_MAX){
                    detail="synchronous indirect call has no admitted callable operand";return false;
                }
                std::uint64_t payload=0;
                if(!access.with_value(instruction.left,[&](const auto& borrowed){
                    const auto words=borrowed.words();
                    if(words.size()!=1){detail="synchronous indirect call has no scalar callable value";return false;}
                    payload=words.front();return true;
                },detail))return false;
                if(!ComponentNativeCallable::is_native(payload))return true;
                const auto identity=ComponentNativeCallable::lookup(*execution_->runtime()->program(),payload,detail);
                if(!identity)return false;
                host_module=identity->function.module_index;
                ordinal=identity->function.function_ordinal;
            }else return true;
            if(host_module!=vj_node_types_host_module)return true;
            const auto count=instruction.call_argument_count;
            const bool get_property=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueGetProperty)&&count==2;
            const bool call_method=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallMethod)&&count==3;
            const bool call_function=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallFunction)&&count==2;
            const bool to_string=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueToString)&&count==1;
            const bool from_json=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueFromJson)&&count==1;
            const bool set_property=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueSetProperty)&&count==3;
            const bool create_dictionary=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCreateDictionary)&&count==0;
            const bool is_object=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueIsObject)&&count==1;
            const bool copy_properties=ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCopyProperties)&&count==2;
            if(!get_property&&!call_method&&!call_function&&!to_string&&!from_json&&!set_property&&!create_dictionary&&!is_object&&!copy_properties){
                detail="synchronous Node host received an unknown std.nodeTypes operation";return false;
            }
            VjCppProductExternalEffectInfo info{};
            info.function_index=boundary.function;
            info.instruction_index=boundary.instruction;
            info.host_module_index=host_module;
            info.host_function_ordinal=ordinal;
            info.argument_count=count;
            auto runtime=execution_->runtime();
            if(instruction.result!=UINT32_MAX){
                const auto& ranges=access.layout()->ranges().values;
                if(instruction.result>=ranges.size() || ranges[instruction.result].shape==UINT32_MAX){
                    detail="synchronous Node host result has no admitted frame shape";return false;
                }
                const auto result_type=runtime->program()->shapes()->graph().identity(ranges[instruction.result].shape);
                if(!result_type){detail="synchronous Node host result shape is not canonical";return false;}
                info.result_type_word=*result_type;
            }
            if(instruction.first_call_argument>body.call_arguments.size() ||
                count>body.call_arguments.size()-instruction.first_call_argument){
                detail="synchronous Node host arguments exceed the admitted call table";return false;
            }
            std::vector<VjCppProductArgumentOwner> owned_arguments;
            owned_arguments.reserve(count);
            for(std::uint32_t index=0;index<count;++index){
                const auto value=body.call_arguments[instruction.first_call_argument+index].value;
                const auto& ranges=access.layout()->ranges().values;
                if(value>=ranges.size() || ranges[value].shape==UINT32_MAX){
                    detail="synchronous Node host argument has no admitted frame shape";return false;
                }
                const auto type_word=runtime->program()->shapes()->graph().identity(ranges[value].shape);
                if(!type_word){detail="synchronous Node host argument shape is not canonical";return false;}
                std::vector<std::uint64_t> words;
                if(!access.with_value(value,[&](const auto& borrowed){
                    const auto source=borrowed.words();words.assign(source.begin(),source.end());return true;
                },detail))return false;
                auto argument=copy_argument(*type_word,words,detail);
                if(!argument)return false;
                owned_arguments.push_back(std::move(argument));
            }
            std::vector<VjCppProductArgument*> arguments;
            arguments.reserve(owned_arguments.size());
            for(auto& argument:owned_arguments)arguments.push_back(argument.get());
            std::shared_ptr<NativeResource> node_value;
            std::string string_value;
            std::array<char,1024> callback_error{};
            VjCppProductSynchronousExternalEffectDecision decision;
            try{
                decision=handler(&info,arguments.data(),&node_value,&string_value,context,
                    callback_error.data(),callback_error.size());
            }catch(const std::exception& exception){detail=exception.what();return false;}
            catch(...){detail="synchronous Node host effect handler threw";return false;}
            callback_error.back()='\0';
            if(decision==VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_DEFAULT)return true;
            if(decision!=VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_NODE_VALUE &&
                decision!=VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_STRING &&
                decision!=VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_THROW_NODE_VALUE){
                detail=callback_error[0]?callback_error.data():"synchronous Node host effect handler returned an invalid decision";
                return false;
            }
            const auto result_type=info.result_type_word;
            if(!result_type || result_type>runtime->heap()->shapes()->layouts().size()){
                detail="synchronous Node host effect result has no checked type";return false;
            }
            auto construction=ValueConstruction::create(runtime->heap()->shapes(),runtime->roots(),result_type,detail);
            if(!construction)return false;
            if(decision==VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_STRING){
                if(!to_string || runtime->program()->shapes()->graph().nodes()[result_type-1].kind!=IR_TYPE_STRING){
                    detail="synchronous Node string conversion returned a non-String result";return false;
                }
                const auto value=runtime->heap()->make_string(result_type,string_value,detail);
                if(!value)return false;
                const std::uint64_t words[]{value->payload};
                if(!construction->write({},words,detail))return false;
            }else{
                if(!node_value || runtime->heap()->shapes()->layouts()[result_type-1].resource_kind!=
                    static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)){
                    detail="synchronous Node host returned a non-NodeValue resource";return false;
                }
                const auto value=runtime->heap()->make_resource(result_type,std::move(node_value),detail);
                if(!value)return false;
                const std::uint64_t words[]{value->payload};
                if(!construction->write({},words,detail))return false;
            }
            output.value=construction->seal_shared(detail);
            if(!output.value)return false;
            output.action=decision==VJ_CPP_PRODUCT_SYNC_EXTERNAL_EFFECT_THROW_NODE_VALUE
                ?ComponentJobPump::InlineExternalEffectResult::Action::Throw
                :ComponentJobPump::InlineExternalEffectResult::Action::Publish;
            output.diagnostic="synchronous Node host effect threw a JavaScript value";
            return true;
        };
    }
public:
    VjCppProductSession(VjCppStartupTraceEventFn trace, void* context)
        :startup_trace_event(trace),startup_trace_context(context){}
    ~VjCppProductSession(){
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();
        lifecycle_->closed=true;
    }
    VjCppProductSession(const VjCppProductSession&)=delete;
    VjCppProductSession& operator=(const VjCppProductSession&)=delete;
    bool owner(char* buffer,std::size_t size) const {
        if(thread_!=std::this_thread::get_id() || busy_ || !execution_ || lifecycle_->closed){
            set_error(buffer,size,"C++ product operation requires its idle live owner thread");return false;
        }
        return true;
    }
#ifndef VJ_CHECKED_ARTIFACT_RUNNER
    bool initialize(std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> source,
        const char* path,char* buffer,std::size_t size,bool standalone,VjCppSqliteProfile storage,std::FILE* output,bool aot_package){
        if(!source || !path || !*path || !output || !vj::engine::cpp::sqlite_storage_policy(storage)){
            set_error(buffer,size,"C++ product requires admitted code, source identity, output and SQLite profile");return false;
        }
        Busy guard(busy_);standalone_=standalone;
        StartupPhaseTimer phase(startup_trace_event,startup_trace_context,"cpp.component-session-admission");
        std::string error;
        const CheckedSourceProgram::LoweringProfile profile{startup_trace_event,startup_trace_context};
        auto program=CheckedComponentProgram::freeze(std::move(source),16*1024*1024,error,&profile);
        if(program)execution_=ComponentProductSession::create(std::move(program),kProductComponentEntryCapacity,16*1024*1024,error,
            {storage,kProductSqliteBusyTimeoutMs},output,path,startup_trace_event,startup_trace_context,aot_package);
        set_error(buffer,size,error);return static_cast<bool>(execution_);
    }
#endif
    bool initialize_component(std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> program,
        const char* path,char* buffer,std::size_t size,bool standalone,VjCppSqliteProfile storage,
        std::FILE* output,bool aot_package,
        std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image){
        if(!program || !path || !*path || !output || !vj::engine::cpp::sqlite_storage_policy(storage)){
            set_error(buffer,size,"C++ product requires an authenticated component image, source identity, output and SQLite profile");return false;
        }
        Busy guard(busy_);standalone_=standalone;
        std::string error;
        execution_=ComponentProductSession::create(std::move(program),kProductComponentEntryCapacity,16*1024*1024,error,
            {storage,kProductSqliteBusyTimeoutMs},output,path,startup_trace_event,startup_trace_context,aot_package,std::move(native_image));
        set_error(buffer,size,error);return static_cast<bool>(execution_);
    }
    VjCppProductResultOwner drive(std::optional<unsigned> function,char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        Busy guard(busy_);
        VjCppProductResultOwner result(new VjCppProductResult);
        // A standalone server keeps this call alive for its entire event-loop
        // lifetime. Recording that lifetime as a startup phase would fold
        // request waiting and shutdown into startup evidence. Short-lived
        // products still get the execution phase timer.
        std::optional<StartupPhaseTimer> phase;
        if(!standalone_)
            phase.emplace(startup_trace_event,startup_trace_context,"cpp.component-scheduler-drive");
        bool listen_on_owner = false;
#ifndef _WIN32
        if (const char* workers = standalone_ ? std::getenv("VJ_HTTP_EXECUTION_WORKERS") : nullptr)
            listen_on_owner = std::string_view(workers) == "1";
#endif
        std::string error;
        auto completed = function ? execution_->submit(*function,error,standalone_)
                                  : execution_->execute(error,standalone_,listen_on_owner);
        if(!completed){set_error(buffer,size,error);return {};}
        result->value.emplace(std::move(*completed));set_error(buffer,size,{});return result;
    }
    VjCppProductArgumentOwner argument(unsigned type,std::span<const std::uint64_t> words,char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        Busy guard(busy_);std::string error;
        VjCppProductArgumentOwner result(new VjCppProductArgument);
        result->runtime=execution_->runtime();
        result->type_word=type;
        result->value=vj::engine::cpp::ValueConstruction::create(result->runtime->program()->shapes(),result->runtime->roots(),type,error);
        if(!result->value || !result->value->write({},words,error)){set_error(buffer,size,error);return {};}
        set_error(buffer,size,{});return result;
    }
    VjCppProductArgumentOwner result_argument(const VjCppProductResult* source,
        char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        if(!source || source->thread!=std::this_thread::get_id() || !source->value){
            set_error(buffer,size,"product result argument requires a live owner-thread result");return {};
        }
        Busy guard(busy_);std::string error;
        auto value=execution_->argument_from_result(*source->value,error);
        if(!value){set_error(buffer,size,error);return {};}
        VjCppProductArgumentOwner result(new VjCppProductArgument);
        result->runtime=execution_->runtime();
        result->type_word=source->value->type_word();
        result->value=std::move(value);
        set_error(buffer,size,{});return result;
    }
    VjCppProductArgumentOwner node_value_argument(std::shared_ptr<vj::engine::cpp::NativeResource> resource,
        char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        Busy guard(busy_);std::string error;
        if(!resource || resource->kind()!=static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)){
            set_error(buffer,size,"Node value argument requires an issued std.nodeTypes.Value resource");return {};
        }
        auto runtime=execution_->runtime();
        const auto& layouts=runtime->heap()->shapes()->layouts();
        unsigned type=0;
        for(std::size_t index=0;index<layouts.size();++index)
            if(layouts[index].resource_kind==static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)){
                type=static_cast<unsigned>(index+1);break;
            }
        if(!type){set_error(buffer,size,"checked program has no std.nodeTypes.Value shape");return {};}
        const auto handle=runtime->heap()->make_resource(type,std::move(resource),error);
        if(!handle){set_error(buffer,size,error);return {};}
        VjCppProductArgumentOwner argument(new VjCppProductArgument);
        argument->runtime=std::move(runtime);
        argument->type_word=type;
        argument->value=vj::engine::cpp::ValueConstruction::create(
            argument->runtime->heap()->shapes(),argument->runtime->roots(),type,error);
        const std::array<std::uint64_t,1> words{handle->payload};
        if(!argument->value || !argument->value->write({},words,error)){
            set_error(buffer,size,error);return {};
        }
        set_error(buffer,size,{});return argument;
    }
    VjCppProductExternalTaskOwner create_external_task(unsigned task_type_word,
        char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        Busy guard(busy_);std::string error;
        auto runtime=execution_->runtime();
        const auto& graph=runtime->heap()->shapes()->graph();
        if(!task_type_word || task_type_word>graph.nodes().size() ||
            graph.nodes()[task_type_word-1].kind!=IR_TYPE_TASK ||
            graph.nodes()[task_type_word-1].children.size()!=1){
            set_error(buffer,size,"external Task requires a canonical Task<T> shape");return {};
        }
        const auto completion=graph.identity(graph.nodes()[task_type_word-1].children[0]);
        if(!completion){set_error(buffer,size,"external Task completion shape is not canonical");return {};}
        auto publication=runtime->tasks()->pending(task_type_word,error);
        if(!publication){set_error(buffer,size,error);return {};}
        struct PendingTaskGuard final {
            vj::engine::cpp::ComponentTaskStore::Resolver* resolver;
            bool active=true;
            ~PendingTaskGuard(){
                if(!active || !resolver)return;
                std::string ignored;(void)resolver->cancel(ignored);
            }
        } pending_guard{publication->resolver.get()};
        auto task_value=vj::engine::cpp::ValueConstruction::create(
            runtime->heap()->shapes(),runtime->roots(),task_type_word,error);
        const std::array<std::uint64_t,1> words{publication->task.payload};
        if(!task_value || !task_value->write({},words,error)){
            set_error(buffer,size,error);return {};
        }
        VjCppProductExternalTaskOwner result(new VjCppProductExternalTask(
            std::move(runtime),std::move(publication->resolver),std::move(task_value),lifecycle_,*completion));
        pending_guard.active=false;
        set_error(buffer,size,{});return result;
    }
    VjCppProductResultOwner submit_values(unsigned function,
        std::span<vj::engine::cpp::ValueConstruction* const> arguments,char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        Busy guard(busy_);
        VjCppProductResultOwner result(new VjCppProductResult);
        std::string error;
        auto completed=execution_->submit(function,arguments,error);
        if(!completed){set_error(buffer,size,error);return {};}
        result->value.emplace(std::move(*completed));set_error(buffer,size,{});return result;
    }
    VjCppProductResultOwner submit_with_synchronous_external_effect(unsigned function,
        std::span<vj::engine::cpp::ValueConstruction* const> arguments,
        VjCppProductSynchronousExternalEffectHandler handler,void* context,char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        Busy guard(busy_);
        VjCppProductResultOwner result(new VjCppProductResult);
        std::string error;
        auto completed=execution_->submit(function,arguments,error,synchronous_external_effect(handler,context));
        if(!completed){set_error(buffer,size,error);return {};}
        result->value.emplace(std::move(*completed));set_error(buffer,size,{});return result;
    }
    int function_is_async(unsigned function,char* buffer,std::size_t size){
        if(!owner(buffer,size))return -1;
        Busy guard(busy_);std::string error;
        const auto asynchronous=execution_->function_is_async(function,error);
        if(!asynchronous){set_error(buffer,size,error);return -1;}
        set_error(buffer,size,{});return *asynchronous?1:0;
    }
    bool prepare_embedded(char* buffer,std::size_t size){
        if(!owner(buffer,size))return false;
        Busy guard(busy_);std::string error;
        const bool prepared=execution_->prepare_embedded(error);
        set_error(buffer,size,error);return prepared;
    }
    bool set_external_live_wakeup(VjCppProductExternalLiveWakeup wakeup,void* context,
        char* buffer,std::size_t size){
        if(!owner(buffer,size))return false;
        Busy guard(busy_);std::string error;
        const bool registered=execution_->set_external_live_wakeup(wakeup,context,error);
        set_error(buffer,size,error);return registered;
    }
    bool prepare_embedded_http(const VjCppProductResult* handler,char* buffer,std::size_t size){
        if(!owner(buffer,size))return false;
        if(!handler || handler->thread!=std::this_thread::get_id() || !handler->value){
            set_error(buffer,size,"embedded HTTP preparation requires a live owner-thread handler result");return false;
        }
        Busy guard(busy_);std::string error;
        const bool prepared=execution_->prepare_embedded_http(*handler->value,error);
        set_error(buffer,size,error);return prepared;
    }
    std::optional<std::uint64_t> admit_external_live_request(
        vj::engine::cpp::HttpRequestValueInput input,
        std::shared_ptr<vj::engine::cpp::HttpTransportRequestBodyStream> body_stream,
        std::shared_ptr<vj::engine::cpp::ComponentHttpLiveResponseExchange> response,
        char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        Busy guard(busy_);std::string error;
        auto request=execution_->admit_external_live_request(std::move(input),
            std::move(body_stream),std::move(response),error);
        set_error(buffer,size,error);return request;
    }
    std::optional<std::uint64_t> admit_external_live_request_with_handler(
        vj::engine::cpp::HttpRequestValueInput input,
        std::shared_ptr<vj::engine::cpp::HttpTransportRequestBodyStream> body_stream,
        std::shared_ptr<vj::engine::cpp::ComponentHttpLiveResponseExchange> response,
        const VjCppProductResult* handler,char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        if(!handler || handler->thread!=std::this_thread::get_id() || !handler->value){
            set_error(buffer,size,"selected external live handler requires a live owner-thread result");
            return {};
        }
        Busy guard(busy_);std::string error;
        auto request=execution_->admit_external_live_request(std::move(input),
            std::move(body_stream),std::move(response),&*handler->value,error);
        set_error(buffer,size,error);return request;
    }
    VjCppProductResultOwner begin_async_values(unsigned function,
        std::span<vj::engine::cpp::ValueConstruction* const> arguments,char* buffer,std::size_t size){
        if(!owner(buffer,size))return {};
        Busy guard(busy_);std::string error;
        VjCppProductResultOwner owner(new VjCppProductResult);
        auto result=execution_->begin_async(function,arguments,error);
        if(!result){set_error(buffer,size,error);return {};}
        owner->value.emplace(std::move(*result));set_error(buffer,size,{});return owner;
    }
    int pump_async(std::uint64_t quantum,char* buffer,std::size_t size){
        return pump_async(quantum,nullptr,nullptr,buffer,size);
    }
    int pump_async(std::uint64_t quantum,VjCppProductExternalEffectHandler handler,void* context,
        char* buffer,std::size_t size){
        return pump_async(quantum,handler,context,buffer,size,false,nullptr);
    }
    int pump_live_requests_async(std::uint64_t quantum,
        VjCppProductExternalEffectHandler handler,void* context,
        VjCppProductResultOwner* callback_failure,char* buffer,std::size_t size){
        if(!callback_failure){set_error(buffer,size,"live request pump requires a callback failure owner");return -1;}
        callback_failure->reset();
        return pump_async(quantum,handler,context,buffer,size,true,callback_failure);
    }
private:
    int pump_async(std::uint64_t quantum,VjCppProductExternalEffectHandler handler,void* context,
        char* buffer,std::size_t size,bool propagate_external_callback_failure,
        VjCppProductResultOwner* callback_failure_output){
        if(!owner(buffer,size))return -1;
        Busy guard(busy_);std::string error;
        std::uint64_t candidate_ticket=0;
        vj::engine::cpp::ComponentJobPump::ExternalEffect external_effect;
        if(handler){
            external_effect=[&](auto id,const auto& boundary,const auto& instruction,
                const auto& body,auto& access,auto& ticket,std::string& detail){
                if(instruction.opcode!=VJ_CPP_OPCODE_CALL_HOST &&
                    instruction.opcode!=VJ_CPP_OPCODE_CALL_INDIRECT)return true;
                auto host_module=instruction.host_module_index;
                auto host_function=instruction.host_function_ordinal;
                auto& runtime=*execution_->runtime();
                if(instruction.opcode==VJ_CPP_OPCODE_CALL_INDIRECT){
                    if(instruction.left==UINT32_MAX){
                        detail="external native call has no admitted callable operand";return false;
                    }
                    std::uint64_t payload=0;
                    if(!access.with_value(instruction.left,[&](const auto& borrowed){
                        const auto words=borrowed.words();
                        if(words.size()!=1){detail="external native call has no scalar callable value";return false;}
                        payload=words.front();return true;
                    },detail))return false;
                    if(!vj::engine::cpp::ComponentNativeCallable::is_native(payload))return true;
                    const auto identity=vj::engine::cpp::ComponentNativeCallable::lookup(
                        *runtime.program(),payload,detail);
                    if(!identity)return false;
                    host_module=identity->function.module_index;
                    host_function=identity->function.function_ordinal;
                    if(host_module!=vj_node_types_host_module)return true;
                }
                if(!next_external_effect_ticket_){
                    detail="external effect ticket space is exhausted";return false;
                }
                PendingExternalEffect pending;
                pending.info.ticket=next_external_effect_ticket_++;
                pending.info.live_request_id=runtime.scheduler().live_request_id(id);
                pending.info.function_index=boundary.function;
                pending.info.instruction_index=boundary.instruction;
                pending.info.host_module_index=host_module;
                pending.info.host_function_ordinal=host_function;
                pending.info.argument_count=instruction.call_argument_count;
                pending.id=id;
                pending.boundary=boundary;
                if(instruction.result!=UINT32_MAX){
                    const auto& ranges=access.layout()->ranges().values;
                    if(instruction.result>=ranges.size() || ranges[instruction.result].shape==UINT32_MAX){
                        detail="external effect result has no admitted frame shape";return false;
                    }
                    const auto result_type=runtime.program()->shapes()->graph().identity(ranges[instruction.result].shape);
                    if(!result_type){detail="external effect result shape is not canonical";return false;}
                    pending.info.result_type_word=*result_type;
                }
                if(instruction.first_call_argument>body.call_arguments.size() ||
                    instruction.call_argument_count>body.call_arguments.size()-instruction.first_call_argument){
                    detail="external effect arguments exceed the admitted call table";return false;
                }
                pending.arguments.reserve(instruction.call_argument_count);
                for(std::uint32_t index=0;index<instruction.call_argument_count;++index){
                    const auto value=body.call_arguments[instruction.first_call_argument+index].value;
                    const auto& ranges=access.layout()->ranges().values;
                    if(value>=ranges.size() || ranges[value].shape==UINT32_MAX){
                        detail="external effect argument has no admitted frame shape";return false;
                    }
                    const auto type_word=runtime.program()->shapes()->graph().identity(ranges[value].shape);
                    if(!type_word){detail="external effect argument shape is not canonical";return false;}
                    std::vector<std::uint64_t> words;
                    if(!access.with_value(value,[&](const auto& borrowed){
                        const auto source=borrowed.words();
                        words.assign(source.begin(),source.end());return true;
                    },detail))return false;
                    auto argument=copy_argument(*type_word,words,detail);
                    if(!argument)return false;
                    pending.arguments.push_back(std::move(argument));
                }
                std::vector<VjCppProductArgument*> arguments;
                arguments.reserve(pending.arguments.size());
                for(auto& argument:pending.arguments)arguments.push_back(argument.get());
                const auto ticket_id=pending.info.ticket;
                auto [position,inserted]=pending_external_effects_.emplace(ticket_id,std::move(pending));
                if(!inserted){detail="external effect ticket was reused";return false;}
                std::array<char,1024> callback_error{};
                VjCppProductExternalEffectDecision decision;
                try{
                    decision=handler(&position->second.info,arguments.data(),context,
                        callback_error.data(),callback_error.size());
                }catch(const std::exception& exception){
                    pending_external_effects_.erase(position);
                    detail=exception.what()[0]?exception.what():"external effect handler threw an exception";
                    return false;
                }catch(...){
                    pending_external_effects_.erase(position);
                    detail="external effect handler threw a non-standard exception";
                    return false;
                }
                callback_error.back()='\0';
                if(decision==VJ_CPP_PRODUCT_EXTERNAL_EFFECT_DEFAULT){
                    pending_external_effects_.erase(position);
                    return true;
                }
                if(decision==VJ_CPP_PRODUCT_EXTERNAL_EFFECT_REJECT){
                    pending_external_effects_.erase(position);
                    detail=callback_error[0]?callback_error.data():"external effect rejected by host adapter";
                    return false;
                }
                if(decision!=VJ_CPP_PRODUCT_EXTERNAL_EFFECT_PARK){
                    pending_external_effects_.erase(position);
                    detail="external effect handler returned an invalid decision";
                    return false;
                }
                candidate_ticket=ticket_id;
                ticket=ticket_id;
                return true;
            };
        }
        std::optional<vj::engine::cpp::ComponentJobPump::Turn> turn;
        vj::engine::cpp::ComponentJobPump::ExternalCallbackFailure external_callback_failure;
        const auto erase_unparked_candidate=[&]{
            if(!candidate_ticket)return;
            const auto pending=pending_external_effects_.find(candidate_ticket);
            if(pending!=pending_external_effects_.end() &&
                !execution_->runtime()->scheduler().parked_effect_matches(
                    pending->second.id,candidate_ticket))
                pending_external_effects_.erase(pending);
        };
        try{
            turn=execution_->pump_async(quantum,error,std::move(external_effect),
                propagate_external_callback_failure,
                propagate_external_callback_failure ? &external_callback_failure : nullptr);
        }catch(const std::exception& exception){
            erase_unparked_candidate();
            set_error(buffer,size,exception.what());return -1;
        }catch(...){
            erase_unparked_candidate();
            set_error(buffer,size,"external effect pump threw a non-standard exception");return -1;
        }
        if(candidate_ticket){
            const auto pending=pending_external_effects_.find(candidate_ticket);
            if(pending==pending_external_effects_.end() || !turn ||
                !execution_->runtime()->scheduler().parked_effect_matches(
                    pending->second.id,candidate_ticket))
                pending_external_effects_.erase(candidate_ticket);
        }
        if(!turn){set_error(buffer,size,error);return -1;}
        if(propagate_external_callback_failure && external_callback_failure.thrown_value){
            if(!callback_failure_output){
                set_error(buffer,size,"external callback pump has no thrown-value output owner");return -1;
            }
            auto retained=vj::engine::cpp::ComponentProductResult::admit_failure(
                execution_->runtime(),external_callback_failure.thrown_value,error);
            if(!retained){set_error(buffer,size,error);return -1;}
            VjCppProductResultOwner result(new VjCppProductResult);
            result->value.emplace(std::move(*retained));
            *callback_failure_output=std::move(result);
        }
        if(*turn==vj::engine::cpp::ComponentJobPump::Turn::ExternalCallbackThrew &&
            (!callback_failure_output || !*callback_failure_output)){
            set_error(buffer,size,"external callback pump lost its thrown value");return -1;
        }
        set_error(buffer,size,{});
        if(*turn==vj::engine::cpp::ComponentJobPump::Turn::Yielded)return 1;
        if(*turn==vj::engine::cpp::ComponentJobPump::Turn::Waiting)return 2;
        if(*turn==vj::engine::cpp::ComponentJobPump::Turn::ExternalCallbackListenersComplete)return 4;
        return 0;
    }
public:
    bool external_effect_info(std::uint64_t ticket,VjCppProductExternalEffectInfo* info,
        char* buffer,std::size_t size) const {
        if(!owner(buffer,size) || !info){
            if(!info)set_error(buffer,size,"external effect info output is null");
            return false;
        }
        const auto found=pending_external_effects_.find(ticket);
        if(!ticket || found==pending_external_effects_.end()){
            set_error(buffer,size,"external effect ticket is not pending");return false;
        }
        *info=found->second.info;set_error(buffer,size,{});return true;
    }
    const VjCppProductArgument* external_effect_argument(std::uint64_t ticket,
        std::uint32_t index,char* buffer,std::size_t size) const {
        if(!owner(buffer,size))return nullptr;
        const auto found=pending_external_effects_.find(ticket);
        if(!ticket || found==pending_external_effects_.end() || index>=found->second.arguments.size()){
            set_error(buffer,size,"external effect argument is not pending");return nullptr;
        }
        set_error(buffer,size,{});return found->second.arguments[index].get();
    }
    bool resume_external_effect(std::uint64_t ticket,
        vj::engine::cpp::ValueConstruction* result,char* buffer,std::size_t size){
        if(!owner(buffer,size))return false;
        Busy guard(busy_);std::string error;
        const auto found=pending_external_effects_.find(ticket);
        if(!ticket || found==pending_external_effects_.end()){
            set_error(buffer,size,"external effect ticket is not pending");return false;
        }
        const auto pending=found->second.info;
        auto runtime=execution_->runtime();
        if(!pending.result_type_word){
            if(result){set_error(buffer,size,"void external effect cannot accept a result value");return false;}
        }else if(!result || !result->belongs_to(*runtime->heap()->shapes(),*runtime->references(),
            pending.result_type_word,*runtime->roots())){
            set_error(buffer,size,"external effect result has a foreign owner or checked shape");return false;
        }
        vj::engine::cpp::ComponentTaskStore::FailureKind settled_failure=
            vj::engine::cpp::ComponentTaskStore::FailureKind::None;
        const bool resumed=runtime->scheduler().resume_parked_effect(found->second.id,ticket,
            [&](const auto& instruction,const auto&,auto& access,std::string& detail){
                std::uint32_t host_module=UINT32_MAX;
                std::uint32_t host_function=UINT32_MAX;
                if(instruction.opcode==VJ_CPP_OPCODE_CALL_HOST){
                    host_module=instruction.host_module_index;
                    host_function=instruction.host_function_ordinal;
                }else if(instruction.opcode==VJ_CPP_OPCODE_CALL_INDIRECT){
                    if(instruction.left==UINT32_MAX){
                        detail="resumed indirect call has no admitted callable operand";return false;
                    }
                    std::uint64_t payload=0;
                    if(!access.with_value(instruction.left,[&](const auto& borrowed){
                        const auto words=borrowed.words();
                        if(words.size()!=1){detail="resumed indirect call has no scalar callable value";return false;}
                        payload=words.front();return true;
                    },detail))return false;
                    if(!vj::engine::cpp::ComponentNativeCallable::is_native(payload)){
                        detail="resumed indirect call is no longer a native host operation";return false;
                    }
                    const auto identity=vj::engine::cpp::ComponentNativeCallable::lookup(
                        *runtime->program(),payload,detail);
                    if(!identity)return false;
                    host_module=identity->function.module_index;
                    host_function=identity->function.function_ordinal;
                }
                if((instruction.opcode!=VJ_CPP_OPCODE_CALL_HOST &&
                    instruction.opcode!=VJ_CPP_OPCODE_CALL_INDIRECT) ||
                    host_module!=pending.host_module_index ||
                    host_function!=pending.host_function_ordinal ||
                    (instruction.result==UINT32_MAX)!=(pending.result_type_word==0)){
                    detail="external effect resume differs from its checked host operation";return false;
                }
                if(!result)return true;
                return result->borrow([&](auto words,std::string& borrow_error){
                    return access.publish(instruction.result,words,borrow_error);
                },detail);
            },error,&settled_failure);
        if(!resumed){
            if(settled_failure!=vj::engine::cpp::ComponentTaskStore::FailureKind::None)
                pending_external_effects_.erase(found);
            set_error(buffer,size,error);return false;
        }
        pending_external_effects_.erase(found);set_error(buffer,size,{});return true;
    }
    bool resume_external_effect_string(std::uint64_t ticket, std::string_view value,
        char* buffer, std::size_t size) {
        if (!owner(buffer, size)) return false;
        const auto found = pending_external_effects_.find(ticket);
        if (!ticket || found == pending_external_effects_.end()) {
            set_error(buffer, size, "external effect ticket is not pending"); return false;
        }
        const auto result_type = found->second.info.result_type_word;
        auto runtime = execution_->runtime();
        if (!result_type || result_type > runtime->heap()->shapes()->graph().nodes().size() ||
            runtime->heap()->shapes()->graph().nodes()[result_type - 1].kind != IR_TYPE_STRING) {
            set_error(buffer, size, "external effect result is not a checked String"); return false;
        }
        std::string error;
        const auto string = runtime->heap()->make_string(result_type, value, error);
        if (!string) { set_error(buffer, size, error); return false; }
        auto construction = vj::engine::cpp::ValueConstruction::create(
            runtime->heap()->shapes(), runtime->roots(), result_type, error);
        const std::array<std::uint64_t, 1> words{string->payload};
        if (!construction || !construction->write({}, words, error)) {
            set_error(buffer, size, error); return false;
        }
        return resume_external_effect(ticket, construction.get(), buffer, size);
    }
    bool reject_external_effect_node_value(std::uint64_t ticket,
        vj::engine::cpp::ValueConstruction* thrown_value,char* buffer,std::size_t size){
        if(!owner(buffer,size))return false;
        Busy guard(busy_);std::string error;
        const auto found=pending_external_effects_.find(ticket);
        if(!ticket || found==pending_external_effects_.end()){
            set_error(buffer,size,"external effect ticket is not pending");return false;
        }
        auto runtime=execution_->runtime();
        const auto node_value_type=thrown_value?thrown_value->type_word():0;
        const auto& layouts=runtime->heap()->shapes()->layouts();
        if(!node_value_type || node_value_type>layouts.size() ||
            layouts[node_value_type-1].resource_kind!=static_cast<std::uint32_t>(VJCompilerHostType::NodeValue) ||
            !thrown_value->belongs_to(*runtime->heap()->shapes(),*runtime->references(),
                node_value_type,*runtime->roots())){
            set_error(buffer,size,"external effect rejection requires a session-owned NodeValue");return false;
        }
        auto retained=thrown_value->seal_shared(error);
        if(!retained){set_error(buffer,size,error);return false;}
        vj::engine::cpp::ComponentTaskStore::Failure failure;
        failure.kind=vj::engine::cpp::ComponentTaskStore::FailureKind::Execution;
        failure.diagnostic="external effect threw a NodeValue";
        failure.value=std::move(retained);
        const bool resumed=runtime->scheduler().resume_parked_effect_with_failure(
            found->second.id,ticket,std::move(failure),error);
        if(!resumed){set_error(buffer,size,error);return false;}
        pending_external_effects_.erase(found);set_error(buffer,size,{});return true;
    }
    int close(char* buffer,std::size_t size){
        if(thread_!=std::this_thread::get_id() || busy_ || !execution_){
            set_error(buffer,size,"C++ product close requires its idle owner thread");return 1;
        }
        if(lifecycle_->closed){set_error(buffer,size,{});return 0;}
        Busy guard(busy_);std::string error;const bool closed=execution_->close(error);
        if(closed)lifecycle_->closed=true;
        if(closed)pending_external_effects_.clear();
        set_error(buffer,size,error);return closed?0:1;
    }
};

void VjCppProductSessionDeleter::operator()(VjCppProductSession* session) const noexcept {delete session;}
void VjCppProductResultDeleter::operator()(VjCppProductResult* result) const noexcept {
    if(result && result->value && result->thread!=std::this_thread::get_id())std::terminate();
    delete result;
}
const ComponentProductResult* vj_cpp_product_result_value(const VjCppProductResult* result,char* buffer,std::size_t size){
    if(!result || result->thread!=std::this_thread::get_id() || !result->value){
        set_error(buffer,size,"C++ result access requires its retained owner thread");return nullptr;
    }
    set_error(buffer,size,{});return &*result->value;
}
bool vj_cpp_product_result_task_state(const VjCppProductResult* result,int* state,char* buffer,std::size_t size){
    if(!result || result->thread!=std::this_thread::get_id() || !result->value || !state){
        set_error(buffer,size,"C++ Task result access requires its retained owner thread and state output");return false;
    }
    try{
        std::string error;const auto value=result->value->task_state(error);
        if(!value){set_error(buffer,size,error);return false;}
        switch(*value){
            case vj::engine::cpp::ComponentTaskStore::State::Pending:*state=VJ_CPP_PRODUCT_TASK_PENDING;break;
            case vj::engine::cpp::ComponentTaskStore::State::Fulfilled:*state=VJ_CPP_PRODUCT_TASK_FULFILLED;break;
            case vj::engine::cpp::ComponentTaskStore::State::Rejected:*state=VJ_CPP_PRODUCT_TASK_REJECTED;break;
            case vj::engine::cpp::ComponentTaskStore::State::Cancelled:*state=VJ_CPP_PRODUCT_TASK_CANCELLED;break;
        }
        set_error(buffer,size,{});return true;
    }catch(const std::bad_alloc&){set_error(buffer,size,"C++ Task state allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ Task state access exception");}
    return false;
}
bool vj_cpp_product_result_failed(const VjCppProductResult* result,bool* failed,char* buffer,std::size_t size){
    if(!result || result->thread!=std::this_thread::get_id() || !result->value || !failed){
        set_error(buffer,size,"C++ product result failure inspection requires its retained owner thread");return false;
    }
    *failed=result->value->failed();set_error(buffer,size,{});return true;
}
std::shared_ptr<vj::engine::cpp::NativeResource>
vj_cpp_product_result_failure_node_value_resource(const VjCppProductResult* result,char* buffer,std::size_t size){
    if(!result || result->thread!=std::this_thread::get_id() || !result->value || !result->value->failed()){
        set_error(buffer,size,"C++ product result has no synchronous failure value");return {};
    }
    try{
        std::string error;auto resource=result->value->node_value_resource(error);
        if(!resource){set_error(buffer,size,error);return {};}
        set_error(buffer,size,{});return resource;
    }catch(const std::bad_alloc&){set_error(buffer,size,"C++ product failure Node value allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ product failure Node value exception");}
    return {};
}
bool vj_cpp_product_result_failure_type_name(const VjCppProductResult* result,
    std::string* output,char* buffer,std::size_t size) try {
    if(!result || result->thread!=std::this_thread::get_id() || !result->value || !output){
        set_error(buffer,size,"product failure type access requires its retained owner and output");return false;
    }
    std::string error;
    const auto type_name=result->value->failure_type_name(error);
    if(!type_name){set_error(buffer,size,error);return false;}
    output->assign(*type_name);
    set_error(buffer,size,{});return true;
}catch(const std::bad_alloc&){set_error(buffer,size,"product failure type allocation failed");return false;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return false;}
catch(...){set_error(buffer,size,"unexpected product failure type access exception");return false;}
bool vj_cpp_product_result_failure_type_defining_module(const VjCppProductResult* result,
    std::string* output,char* buffer,std::size_t size) try {
    if(!result || result->thread!=std::this_thread::get_id() || !result->value || !output){
        set_error(buffer,size,"product failure module access requires its retained owner and output");return false;
    }
    std::string error;
    const auto module=result->value->failure_type_defining_module(error);
    if(!module){set_error(buffer,size,error);return false;}
    output->assign(*module);
    set_error(buffer,size,{});return true;
}catch(const std::bad_alloc&){set_error(buffer,size,"product failure module allocation failed");return false;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return false;}
catch(...){set_error(buffer,size,"unexpected product failure module access exception");return false;}
bool vj_cpp_product_result_failure_string_field(const VjCppProductResult* result,
    const char* field_name,std::size_t field_name_size,std::string* output,
    char* buffer,std::size_t size) try {
    if(!result || result->thread!=std::this_thread::get_id() || !result->value ||
        !field_name || !field_name_size || !output){
        set_error(buffer,size,"product failure field access requires its retained owner, field, and output");return false;
    }
    std::string error;
    const auto field=result->value->failure_string_field(std::string_view(field_name,field_name_size),error);
    if(!field){set_error(buffer,size,error);return false;}
    output->assign(*field);
    set_error(buffer,size,{});return true;
}catch(const std::bad_alloc&){set_error(buffer,size,"product failure field allocation failed");return false;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return false;}
catch(...){set_error(buffer,size,"unexpected product failure field access exception");return false;}
std::shared_ptr<vj::engine::cpp::NativeResource> vj_cpp_product_result_node_value_resource(
    const VjCppProductResult* result,char* buffer,std::size_t size){
    if(!result || result->thread!=std::this_thread::get_id() || !result->value){
        set_error(buffer,size,"C++ Node value result access requires its retained owner thread");return {};
    }
    try{
        std::string error;auto resource=result->value->node_value_resource(error);
        if(!resource){set_error(buffer,size,error);return {};}
        set_error(buffer,size,{});return resource;
    }catch(const std::bad_alloc&){set_error(buffer,size,"C++ Node value result allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ Node value result exception");}
    return {};
}
bool vj_cpp_product_result_task_rejection(const VjCppProductResult* result,int* kind,
    char* diagnostic_buffer,std::size_t diagnostic_size,std::size_t* diagnostic_required_size,char* buffer,std::size_t size){
    if(!result || result->thread!=std::this_thread::get_id() || !result->value || !kind ||
        !diagnostic_required_size || (!diagnostic_buffer && diagnostic_size)){
        set_error(buffer,size,"C++ Task rejection access requires its retained owner thread and valid outputs");return false;
    }
    try{
        std::string error;const auto failure=result->value->task_rejection(error);
        if(!failure){set_error(buffer,size,error);return false;}
        switch(failure->kind){
            case vj::engine::cpp::ComponentTaskStore::FailureKind::None:*kind=VJ_CPP_PRODUCT_TASK_FAILURE_NONE;break;
            case vj::engine::cpp::ComponentTaskStore::FailureKind::Execution:*kind=VJ_CPP_PRODUCT_TASK_FAILURE_EXECUTION;break;
            case vj::engine::cpp::ComponentTaskStore::FailureKind::OutOfMemory:*kind=VJ_CPP_PRODUCT_TASK_FAILURE_OUT_OF_MEMORY;break;
        }
        *diagnostic_required_size=failure->diagnostic.size()+1;
        if(diagnostic_size<*diagnostic_required_size){
            set_error(buffer,size,"C++ Task rejection diagnostic buffer is too small");return false;
        }
        set_error(diagnostic_buffer,diagnostic_size,failure->diagnostic);
        set_error(buffer,size,{});return true;
    }catch(const std::bad_alloc&){set_error(buffer,size,"C++ Task rejection allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ Task rejection access exception");}
    return false;
}
std::shared_ptr<vj::engine::cpp::NativeResource>
vj_cpp_product_result_task_rejection_node_value_resource(const VjCppProductResult* result,
    char* buffer,std::size_t size){
    if(!result || result->thread!=std::this_thread::get_id() || !result->value){
        set_error(buffer,size,"C++ Task rejection Node value access requires its retained owner thread");return {};
    }
    try{
        std::string error;auto resource=result->value->task_rejection_node_value_resource(error);
        if(!resource){set_error(buffer,size,error);return {};}
        set_error(buffer,size,{});return resource;
    }catch(const std::bad_alloc&){set_error(buffer,size,"C++ Task rejection Node value allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ Task rejection Node value access exception");}
    return {};
}
VjCppProductResultOwner vj_cpp_product_result_settled_task_result(const VjCppProductResult* result,char* buffer,std::size_t size){
    if(!result || result->thread!=std::this_thread::get_id() || !result->value){
        set_error(buffer,size,"C++ Task result access requires its retained owner thread");return {};
    }
    try{
        std::string error;
        auto value=result->value->settled_task_result(error);
        if(!value){set_error(buffer,size,error);return {};}
        VjCppProductResultOwner owner(new VjCppProductResult);
        owner->value.emplace(std::move(*value));set_error(buffer,size,{});return owner;
    }catch(const std::bad_alloc&){set_error(buffer,size,"C++ result allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ Task result access exception");}
    return {};
}
VjCppProductResultOwner vj_cpp_product_result_record_field(const VjCppProductResult* result,
    const char* field_name,std::size_t field_name_size,char* buffer,std::size_t size) try {
    if(!result || result->thread!=std::this_thread::get_id() || !result->value ||
        !field_name || !field_name_size){
        set_error(buffer,size,"C++ record field access requires its retained owner and a field name");return {};
    }
    std::string error;
    auto field=result->value->record_field(std::string_view(field_name,field_name_size),error);
    if(!field){set_error(buffer,size,error);return {};}
    VjCppProductResultOwner owner(new VjCppProductResult);
    owner->value.emplace(std::move(*field));
    set_error(buffer,size,{});return owner;
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ record field result allocation failed");return {};}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected C++ record field access exception");return {};}

VjCppProductResultOwner vj_cpp_product_result_array_item(const VjCppProductResult* result,
    std::size_t index,char* buffer,std::size_t size) try {
    if(!result || result->thread!=std::this_thread::get_id() || !result->value){
        set_error(buffer,size,"C++ Array indexing requires its retained result owner");return {};
    }
    std::string error;
    auto item=result->value->array_item(index,error);
    if(!item){set_error(buffer,size,error);return {};}
    VjCppProductResultOwner owner(new VjCppProductResult);
    owner->value.emplace(std::move(*item));
    set_error(buffer,size,{});return owner;
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ Array item result allocation failed");return {};}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected C++ Array item access exception");return {};}

#ifndef VJ_CHECKED_ARTIFACT_RUNNER
VjCppProductSessionOwner vj_cpp_product_session_create(
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> checked_program,
    const char* entry_source_path,char* buffer,std::size_t size,
    VjCppStartupTraceEventFn trace,void* context,bool standalone,VjCppSqliteProfile storage,std::FILE* output,bool aot_package) try {
    VjCppProductSessionOwner session(new VjCppProductSession(trace,context));
    if(!session->initialize(std::move(checked_program),entry_source_path,buffer,size,standalone,storage,output,aot_package))return {};
    return session;
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");return {};}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected C++ session creation exception");return {};}
#endif

VjCppProductSessionOwner vj_cpp_product_session_create_component(
    std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> checked_program,
    const char* entry_source_path,char* buffer,std::size_t size,
    VjCppStartupTraceEventFn trace,void* context,bool standalone,VjCppSqliteProfile storage,
    std::FILE* output,bool aot_package,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image) try {
    VjCppProductSessionOwner session(new VjCppProductSession(trace,context));
    if(!session->initialize_component(std::move(checked_program),entry_source_path,buffer,size,
        standalone,storage,output,aot_package,std::move(native_image)))return {};
    return session;
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");return {};}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected C++ component session creation exception");return {};}

namespace {
template<class Operation>
VjCppProductResultOwner result_operation(VjCppProductSession* session,char* buffer,std::size_t size,Operation&& operation) noexcept {
    if(!session){set_error(buffer,size,"C++ session owner is null");return {};}
    try{return operation(*session);}
    catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ session operation exception");}
    return {};
}
}
VjCppProductResultOwner vj_cpp_product_session_execute(VjCppProductSession* session,char* buffer,std::size_t size){
    return result_operation(session,buffer,size,[&](auto& owner){return owner.drive({},buffer,size);});
}
VjCppProductResultOwner vj_cpp_product_session_submit(VjCppProductSession* session,unsigned function,char* buffer,std::size_t size){
    return result_operation(session,buffer,size,[&](auto& owner){return owner.drive(function,buffer,size);});
}
VjCppProductResultOwner vj_cpp_product_session_submit_values(VjCppProductSession* session,
    unsigned function,std::span<vj::engine::cpp::ValueConstruction* const> arguments,char* buffer,std::size_t size){
    return result_operation(session,buffer,size,[&](auto& owner){return owner.submit_values(function,arguments,buffer,size);});
}
VjCppProductResultOwner vj_cpp_product_session_submit_with_synchronous_external_effect(
    VjCppProductSession* session,unsigned function,std::span<vj::engine::cpp::ValueConstruction* const> arguments,
    VjCppProductSynchronousExternalEffectHandler handler,
    void* context,char* buffer,std::size_t size){
    return result_operation(session,buffer,size,[&](auto& owner){
        return owner.submit_with_synchronous_external_effect(function,arguments,handler,context,buffer,size);
    });
}
int vj_cpp_product_session_function_is_async(VjCppProductSession* session,unsigned function,char* buffer,std::size_t size){
    if(!session){set_error(buffer,size,"C++ session owner is null");return -1;}
    try{return session->function_is_async(function,buffer,size);}
    catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ function inspection exception");}
    return -1;
}
bool vj_cpp_product_session_prepare_embedded(VjCppProductSession* session,char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return false;}
    return session->prepare_embedded(buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");return false;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return false;}
catch(...){set_error(buffer,size,"unexpected C++ embedded preparation exception");return false;}
bool vj_cpp_product_session_set_external_live_wakeup(VjCppProductSession* session,
    VjCppProductExternalLiveWakeup wakeup,void* context,char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return false;}
    return session->set_external_live_wakeup(wakeup,context,buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");return false;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return false;}
catch(...){set_error(buffer,size,"unexpected C++ external live wakeup registration exception");return false;}
bool vj_cpp_product_session_prepare_embedded_http(VjCppProductSession* session,
    const VjCppProductResult* handler,char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return false;}
    return session->prepare_embedded_http(handler,buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");return false;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return false;}
catch(...){set_error(buffer,size,"unexpected C++ embedded HTTP preparation exception");return false;}
std::optional<std::uint64_t> vj_cpp_product_session_admit_external_live_request(
    VjCppProductSession* session,vj::engine::cpp::HttpRequestValueInput input,
    std::shared_ptr<vj::engine::cpp::HttpTransportRequestBodyStream> body_stream,
    std::shared_ptr<vj::engine::cpp::ComponentHttpLiveResponseExchange> response,
    char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return {};}
    return session->admit_external_live_request(std::move(input),std::move(body_stream),
        std::move(response),buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");return {};}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected C++ live request admission exception");return {};}
std::optional<std::uint64_t> vj_cpp_product_session_admit_external_live_request_with_handler(
    VjCppProductSession* session,vj::engine::cpp::HttpRequestValueInput input,
    std::shared_ptr<vj::engine::cpp::HttpTransportRequestBodyStream> body_stream,
    std::shared_ptr<vj::engine::cpp::ComponentHttpLiveResponseExchange> response,
    const VjCppProductResult* handler,char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return {};}
    return session->admit_external_live_request_with_handler(std::move(input),
        std::move(body_stream),std::move(response),handler,buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");return {};}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected C++ selected live request admission exception");return {};}
VjCppProductResultOwner vj_cpp_product_session_begin_async_values(VjCppProductSession* session,
    unsigned function,std::span<vj::engine::cpp::ValueConstruction* const> arguments,char* buffer,std::size_t size){
    return result_operation(session,buffer,size,[&](auto& owner){return owner.begin_async_values(function,arguments,buffer,size);});
}
int vj_cpp_product_session_pump_async(VjCppProductSession* session,std::uint64_t quantum,char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return -1;}
    return session->pump_async(quantum,buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ session allocation failed");return -1;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return -1;}
catch(...){set_error(buffer,size,"unexpected C++ async pump exception");return -1;}
int vj_cpp_product_session_pump_async_with_external_effect(VjCppProductSession* session,
    std::uint64_t quantum,VjCppProductExternalEffectHandler handler,void* context,
    char* buffer,std::size_t size) try {
    if(!session || !handler){set_error(buffer,size,"external effect pump requires a live session and handler");return -1;}
    return session->pump_async(quantum,handler,context,buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ external effect pump allocation failed");return -1;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return -1;}
catch(...){set_error(buffer,size,"unexpected C++ external effect pump exception");return -1;}
int vj_cpp_product_session_pump_live_requests_with_external_effect(VjCppProductSession* session,
    std::uint64_t quantum,VjCppProductExternalEffectHandler handler,void* context,
    VjCppProductResultOwner* callback_failure,char* buffer,std::size_t size) try {
    if(!session || !handler || !callback_failure){set_error(buffer,size,"live request pump requires a session, handler, and callback failure owner");return -1;}
    return session->pump_live_requests_async(quantum,handler,context,callback_failure,buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ live request pump allocation failed");return -1;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return -1;}
catch(...){set_error(buffer,size,"unexpected C++ live request pump exception");return -1;}
bool vj_cpp_product_session_external_effect_info(const VjCppProductSession* session,
    std::uint64_t ticket,VjCppProductExternalEffectInfo* info,char* buffer,std::size_t size){
    if(!session){set_error(buffer,size,"C++ session owner is null");return false;}
    try{return session->external_effect_info(ticket,info,buffer,size);}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ external effect info exception");}
    return false;
}
const VjCppProductArgument* vj_cpp_product_session_external_effect_argument(
    const VjCppProductSession* session,std::uint64_t ticket,std::uint32_t index,
    char* buffer,std::size_t size){
    if(!session){set_error(buffer,size,"C++ session owner is null");return nullptr;}
    try{return session->external_effect_argument(ticket,index,buffer,size);}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ external effect argument exception");}
    return nullptr;
}
bool vj_cpp_product_session_resume_external_effect(VjCppProductSession* session,
    std::uint64_t ticket,vj::engine::cpp::ValueConstruction* result,char* buffer,std::size_t size){
    if(!session){set_error(buffer,size,"C++ session owner is null");return false;}
    try{return session->resume_external_effect(ticket,result,buffer,size);}
    catch(const std::bad_alloc&){set_error(buffer,size,"C++ external effect completion allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ external effect completion exception");}
    return false;
}
bool vj_cpp_product_session_resume_external_effect_string(VjCppProductSession* session,
    std::uint64_t ticket, const char* value, std::size_t value_size, char* buffer, std::size_t size) try {
    if (!session || (!value && value_size)) { set_error(buffer, size, "String external effect completion requires a session and value"); return false; }
    return session->resume_external_effect_string(ticket, std::string_view(value ? value : "", value_size), buffer, size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ String external effect allocation failed");return false;}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return false;}
catch(...){set_error(buffer,size,"unexpected C++ String external effect exception");return false;}
bool vj_cpp_product_session_reject_external_effect_node_value(VjCppProductSession* session,
    std::uint64_t ticket,vj::engine::cpp::ValueConstruction* value,char* buffer,std::size_t size){
    if(!session){set_error(buffer,size,"C++ session owner is null");return false;}
    try{return session->reject_external_effect_node_value(ticket,value,buffer,size);}
    catch(const std::bad_alloc&){set_error(buffer,size,"C++ external effect rejection allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ external effect rejection exception");}
    return false;
}
VjCppProductArgumentOwner vj_cpp_product_argument_create(VjCppProductSession* session,unsigned type,
    std::span<const std::uint64_t> words,char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return {};}
    return session->argument(type,words,buffer,size);
}catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected C++ argument operation exception");return {};}
VjCppProductArgumentOwner vj_cpp_product_result_argument_create(VjCppProductSession* session,
    const VjCppProductResult* source,char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return {};}
    return session->result_argument(source,buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ product result argument allocation failed");return {};}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected C++ product result argument exception");return {};}
VjCppProductArgumentOwner vj_cpp_product_node_value_argument_create(VjCppProductSession* session,
    std::shared_ptr<vj::engine::cpp::NativeResource> resource,char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return {};}
    return session->node_value_argument(std::move(resource),buffer,size);
}catch(const std::bad_alloc&){set_error(buffer,size,"C++ Node value argument allocation failed");return {};}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected C++ Node value argument exception");return {};}
std::shared_ptr<vj::engine::cpp::NativeResource> vj_cpp_product_argument_node_value_resource(
    const VjCppProductArgument* argument,char* buffer,std::size_t size) try {
    if(!argument || argument->thread!=std::this_thread::get_id() || !argument->runtime || !argument->value){
        set_error(buffer,size,"Node value extraction requires its live argument owner thread");return {};
    }
    const auto& layouts=argument->runtime->heap()->shapes()->layouts();
    if(!argument->type_word || argument->type_word>layouts.size() ||
        layouts[argument->type_word-1].resource_kind!=static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)){
        set_error(buffer,size,"product argument is not a std.nodeTypes.Value");return {};
    }
    std::shared_ptr<vj::engine::cpp::NativeResource> resource;
    std::string error;
    if(!argument->value->borrow([&](auto words,std::string& detail){
        if(words.size()!=1){detail="std.nodeTypes.Value must contain one resource handle";return false;}
        resource=argument->runtime->heap()->resource(
            {VJ_VALUE_HEAP_HANDLE,argument->runtime->heap()->arena_id(),words[0]},argument->type_word,detail);
        return static_cast<bool>(resource);
    },error)){
        set_error(buffer,size,error);return {};
    }
    set_error(buffer,size,{});return resource;
}catch(const std::bad_alloc&){set_error(buffer,size,"Node value extraction allocation failed");return {};}
catch(const std::exception& exception){set_error(buffer,size,exception.what());return {};}
catch(...){set_error(buffer,size,"unexpected Node value extraction exception");return {};}
VjCppProductExternalTaskOwner vj_cpp_product_session_create_external_task(
    VjCppProductSession* session,std::uint32_t task_type_word,char* buffer,std::size_t size){
    if(!session){set_error(buffer,size,"C++ session owner is null");return {};}
    try{return session->create_external_task(task_type_word,buffer,size);}
    catch(const std::bad_alloc&){set_error(buffer,size,"C++ external Task allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected C++ external Task creation exception");}
    return {};
}
vj::engine::cpp::ValueConstruction* vj_cpp_product_external_task_value(
    VjCppProductExternalTask* task) noexcept {
    return task && task->thread==std::this_thread::get_id() && task->session_lifecycle &&
        !task->session_lifecycle->closed ? task->task_value.get() : nullptr;
}
bool vj_cpp_product_external_task_fulfill(VjCppProductExternalTask* task,
    vj::engine::cpp::ValueConstruction* value,char* buffer,std::size_t size){
    if(!task || task->thread!=std::this_thread::get_id()){
        set_error(buffer,size,"external Task fulfillment requires its live unsettled owner and value");return false;
    }
    if(!task->session_lifecycle){
        set_error(buffer,size,"external Task fulfillment requires its live unsettled owner and value");return false;
    }
    if(task->session_lifecycle->closed){
        set_error(buffer,size,"external Task owner session is closed");return false;
    }
    if(!task->runtime || !task->resolver || task->settled || !value){
        set_error(buffer,size,"external Task fulfillment requires its live unsettled owner and value");return false;
    }
    try{
        auto runtime=task->runtime;
        if(!value->belongs_to(*runtime->heap()->shapes(),*runtime->references(),
            task->completion_type_word,*runtime->roots())){
            set_error(buffer,size,"external Task fulfillment value has a foreign owner or completion shape");return false;
        }
        std::string error;
        if(!task->resolver->fulfill(*value,error)){set_error(buffer,size,error);return false;}
        task->settled=true;set_error(buffer,size,{});return true;
    }catch(const std::bad_alloc&){set_error(buffer,size,"external Task fulfillment allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected external Task fulfillment exception");}
    return false;
}
bool vj_cpp_product_external_task_reject_value(VjCppProductExternalTask* task,
    vj::engine::cpp::ValueConstruction* value,char* buffer,std::size_t size){
    if(!task || task->thread!=std::this_thread::get_id()){
        set_error(buffer,size,"external Task rejection requires its live unsettled owner and value");return false;
    }
    if(!task->session_lifecycle){
        set_error(buffer,size,"external Task rejection requires its live unsettled owner and value");return false;
    }
    if(task->session_lifecycle->closed){
        set_error(buffer,size,"external Task owner session is closed");return false;
    }
    if(!task->runtime || !task->resolver || task->settled || !value){
        set_error(buffer,size,"external Task rejection requires its live unsettled owner and value");return false;
    }
    try{
        auto runtime=task->runtime;
        const auto& layouts=runtime->heap()->shapes()->layouts();
        std::uint32_t node_value_type=0;
        for(std::size_t index=0;index<layouts.size();++index)
            if(layouts[index].resource_kind==static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)){
                node_value_type=static_cast<std::uint32_t>(index+1);break;
            }
        if(!node_value_type || !value->belongs_to(*runtime->heap()->shapes(),
            *runtime->references(),node_value_type,*runtime->roots())){
            set_error(buffer,size,"external Task rejection requires a session-owned NodeValue");return false;
        }
        std::string error;
        if(!task->resolver->reject_value(*value,error)){set_error(buffer,size,error);return false;}
        task->settled=true;set_error(buffer,size,{});return true;
    }catch(const std::bad_alloc&){set_error(buffer,size,"external Task rejection allocation failed");}
    catch(const std::exception& exception){set_error(buffer,size,exception.what());}
    catch(...){set_error(buffer,size,"unexpected external Task rejection exception");}
    return false;
}
int vj_cpp_product_session_close(VjCppProductSession* session,char* buffer,std::size_t size) try {
    if(!session){set_error(buffer,size,"C++ session owner is null");return 1;}
    return session->close(buffer,size);
}catch(const std::exception& exception){set_error(buffer,size,exception.what());return 1;}
catch(...){set_error(buffer,size,"unexpected C++ session close exception");return 1;}

#ifndef VJ_CHECKED_ARTIFACT_RUNNER
VjCppProductResultOwner vj_cpp_product_run(
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> program,const char* path,
    char* buffer,std::size_t size,VjCppStartupTraceEventFn trace,void* context,bool standalone,VjCppSqliteProfile storage,bool aot_package){
    auto session=vj_cpp_product_session_create(std::move(program),path,buffer,size,trace,context,standalone,storage,stdout,aot_package);
    if(!session)return {};
    if(trace)trace(context,"vm.execute.begin",0.0);
    auto result=vj_cpp_product_session_execute(session.get(),buffer,size);
    char shutdown_error[512]{};const int status=vj_cpp_product_session_close(session.get(),shutdown_error,sizeof(shutdown_error));
    if(trace)trace(context,"vm.execute.end",0.0);
    if(!result){
        if(status && buffer && size){const std::string primary(buffer);set_error(buffer,size,primary+"; close: "+shutdown_error);}
        return {};
    }
    if(status){set_error(buffer,size,shutdown_error);return {};}
    return result;
}
#endif

VjCppProductResultOwner vj_cpp_product_run_component(
    std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> program,const char* path,
    char* buffer,std::size_t size,VjCppStartupTraceEventFn trace,void* context,bool standalone,
    VjCppSqliteProfile storage,bool aot_package,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image){
    auto session=vj_cpp_product_session_create_component(std::move(program),path,buffer,size,trace,context,
        standalone,storage,stdout,aot_package,std::move(native_image));
    if(!session)return {};
    if(trace)trace(context,"vm.execute.begin",0.0);
    auto result=vj_cpp_product_session_execute(session.get(),buffer,size);
    char shutdown_error[512]{};const int status=vj_cpp_product_session_close(session.get(),shutdown_error,sizeof(shutdown_error));
    if(trace)trace(context,"vm.execute.end",0.0);
    if(!result){
        if(status && buffer && size){const std::string primary(buffer);set_error(buffer,size,primary+"; close: "+shutdown_error);}
        return {};
    }
    if(status){set_error(buffer,size,shutdown_error);return {};} return result;
}

std::optional<int> vj_cpp_product_run_process(
    std::shared_ptr<const CheckedComponentProgram> program,const char* path,
    char* buffer,std::size_t size,VjCppStartupTraceEventFn trace,void* context,bool standalone,
    VjCppSqliteProfile storage,bool aot_package,
    std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image,
    [[maybe_unused]] bool source_launch) {
    if(!program || !program->source()){
        set_error(buffer,size,"process entry requires an authenticated component program");return {};
    }
    const auto& source=*program->source();
    const auto completions=source.function_result_type_indices();
    const auto entry=source.entry_function();
    const auto node=entry<completions.size()?source.checked_types().canonical_node(completions[entry]):std::nullopt;
    if(!node){set_error(buffer,size,"process entry has invalid checked completion metadata");return {};}
    const auto kind=source.checked_types().nodes()[*node].kind;
    if(kind!=IR_TYPE_VOID && kind!=IR_TYPE_I64){
        set_error(buffer,size,"process entry must complete with void or int");return {};
    }
#ifndef _WIN32
    if (const char* workers = standalone ? std::getenv("VJ_HTTP_EXECUTION_WORKERS") : nullptr;
        workers && *workers) {
        if (workers[0] < '1' || workers[0] > '4' || workers[1] != '\0' || !path || !*path) {
            set_error(buffer, size, "VJ_HTTP_EXECUTION_WORKERS requires a count from 1 to 4 and an admitted source path");
            return {};
        }
        const auto worker_count = static_cast<std::size_t>(workers[0] - '0');
        constexpr VjHostFunctionId serve{
            vj_http_host_module, static_cast<unsigned>(VJCompilerHostIdentity::HttpServe)};
        constexpr VjHostFunctionId listen{
            vj_http_host_module, static_cast<unsigned>(VJCompilerHostIdentity::HttpListen)};
        constexpr VjHostFunctionId listenNodeTargets{
            vj_http_host_module, static_cast<unsigned>(VJCompilerHostIdentity::HttpListenNodeTargets)};
        constexpr VjHostFunctionId listenLiveNodeTargets{
            vj_http_host_module, static_cast<unsigned>(VJCompilerHostIdentity::HttpListenLiveNodeTargets)};
        // Entries without an admitted listener capability execute once.
        if (worker_count > 1 && (source.host_signature(serve) || source.host_signature(listen) ||
                                 source.host_signature(listenNodeTargets) || source.host_signature(listenLiveNodeTargets))) {
            std::string error;
            constexpr std::size_t connection_queue_capacity = 256;
            const VjCppStartupTraceEventFn worker_trace = vj::runtime::startup_trace_process_enabled()
                ? +[](void*, const char* phase, double duration_ms) {
                    vj::runtime::startup_trace_process_event(phase, duration_ms);
                }
                : nullptr;
            std::shared_ptr<const vj::engine::cpp::ComponentBaselineCode> shared_aot_base;
            if (source_launch && aot_package) {
                try {
                    StartupPhaseTimer phase(worker_trace, nullptr, "cpp.component-runtime.aot-shared-catalog");
                    if (native_image) {
                        shared_aot_base = vj::engine::cpp::ComponentBaselineCode::load_image(
                            program, native_image, error, worker_trace, nullptr);
                        if (!shared_aot_base && worker_trace)
                            worker_trace(nullptr, "cpp.component-native-image.fallback", 0.0);
                    }
                    if (!shared_aot_base)
                        shared_aot_base = vj::engine::cpp::ComponentBaselineCode::compile(
                            program, error, worker_trace, nullptr, true);
                } catch (const std::exception& exception) {
                    set_error(buffer,size,exception.what());
                    return {};
                }
                if (!shared_aot_base) {
                    set_error(buffer,size,error);
                    return {};
                }
                native_image.reset();
            }
            const bool served = vj::engine::cpp::run_http_workers(
                worker_count, connection_queue_capacity,
                [&](std::shared_ptr<vj::engine::cpp::SharedHttpRateLimits> rate_limits,
                    std::shared_ptr<vj::engine::cpp::SqliteWorkerQueue::ExecutionPool> sqlite_executor, std::string& detail) {
                    return ComponentProductSession::create(program, kProductComponentEntryCapacity,
                        16 * 1024 * 1024, detail, {storage, kProductSqliteBusyTimeoutMs}, stdout,
                        path, worker_trace, nullptr, aot_package, native_image, std::move(rate_limits),
                        std::move(sqlite_executor), shared_aot_base);
                }, {}, error);
            set_error(buffer, size, error);
            return served ? std::optional<int>(0) : std::nullopt;
        }
    }
#endif
    auto result=vj_cpp_product_run_component(std::move(program),path,buffer,size,trace,context,
        standalone,storage,aot_package,std::move(native_image));
    if(!result)return {};
    const auto* value=vj_cpp_product_result_value(result.get(),buffer,size);
    if(!value)return {};
    std::string error;
    const auto scalar=value->scalar(error);
    if(!scalar){set_error(buffer,size,error);return {};}
    if(kind==IR_TYPE_VOID && scalar->kind==ComponentProductResult::Scalar::Kind::Void)return 0;
    if(kind==IR_TYPE_I64 && scalar->kind==ComponentProductResult::Scalar::Kind::Integer){
        // Canonical signed integers use their two's-complement word. This
        // unsigned bound also rejects every negative value without narrowing.
        if(scalar->bits<=255)return static_cast<int>(scalar->bits);
        set_error(buffer,size,"process entry integer status must be in [0, 255]");return {};
    }
    set_error(buffer,size,"process result differs from its checked completion type");return {};
}
