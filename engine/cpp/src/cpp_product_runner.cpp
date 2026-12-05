#include "vj/cpp_product_runner.h"
#include "vj/component_aggregate_executor.hpp"
#include "vj/component_product_session.hpp" // aggregate admission owns active variant boundaries
#include "cpp_product_diagnostics.hpp"
#include "vj/http_worker_supervisor.hpp"

#include <cstdlib>
#include <exception>
#include <new>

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

// Source and artifacts share one canonical component execution owner.
class VjCppProductSession final {
    VjCppStartupTraceEventFn startup_trace_event;
    void* startup_trace_context;
    bool standalone_=false,busy_=false;
    const std::thread::id thread_=std::this_thread::get_id();
    std::unique_ptr<ComponentProductSession> execution_;
    struct Busy { bool& flag; explicit Busy(bool& value):flag(value){flag=true;} ~Busy(){flag=false;} };
public:
    VjCppProductSession(VjCppStartupTraceEventFn trace, void* context)
        :startup_trace_event(trace),startup_trace_context(context){}
    ~VjCppProductSession(){if(thread_!=std::this_thread::get_id() || busy_)std::terminate();}
    VjCppProductSession(const VjCppProductSession&)=delete;
    VjCppProductSession& operator=(const VjCppProductSession&)=delete;
    bool owner(char* buffer,std::size_t size) const {
        if(thread_!=std::this_thread::get_id() || busy_ || !execution_){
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
    int close(char* buffer,std::size_t size){
        if(!owner(buffer,size))return 1;
        Busy guard(busy_);std::string error;const bool closed=execution_->close(error);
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
        const auto serve = VjHostFunctionId{
            vj_http_host_module, static_cast<unsigned>(VJCompilerHostIdentity::HttpServe)};
        const auto listen = VjHostFunctionId{
            vj_http_host_module, static_cast<unsigned>(VJCompilerHostIdentity::HttpListen)};
        const auto listenNodeTargets = VjHostFunctionId{
            vj_http_host_module, static_cast<unsigned>(VJCompilerHostIdentity::HttpListenNodeTargets)};
        const auto listenLiveNodeTargets = VjHostFunctionId{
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
