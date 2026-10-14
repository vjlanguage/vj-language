#pragma once
#include "vj/filesystem_worker_queue.hpp"
#include "vj/host_loop.hpp"
#include "vj/value_store.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/component_scalar_cfg_abi.h"
#include <map>
#include <limits>
#include <cstdio>

namespace vj::engine::cpp {
// Native jobs own detached arguments; only this owner publishes source Tasks.
class FilesystemTaskService final {
public:
    FilesystemTaskService(HostLoop& loop, void* scheduler, ValueStore& values,
        std::uint32_t boolean_identity, std::filesystem::path cwd,
        std::function<void()> pump, std::size_t workers = 2, std::size_t capacity = 256,
        std::size_t byte_budget = 128 * 1024 * 1024)
        : loop_(loop), scheduler_(scheduler), values_(values), boolean_identity_(boolean_identity),
          cwd_(std::move(cwd)), pump_(std::move(pump)), capacity_(capacity), byte_budget_(byte_budget),
          queue_(workers,capacity,[](void* loop) noexcept { static_cast<HostLoop*>(loop)->wake(); }, &loop) {
        loop_.watch(this,[this] { drain(true); pump_(); });
    }
    ~FilesystemTaskService() {
        queue_.stop();
        drain(false);
        loop_.unwatch(this);
    }
    FilesystemTaskService(const FilesystemTaskService&) = delete;
    FilesystemTaskService& operator=(const FilesystemTaskService&) = delete;
    const char* failure() const noexcept { return failure_; }
    bool submit(VJCompilerHostIdentity identity, std::uint32_t result_identity,
        std::span<const VjValue> arguments, VjValue& result, std::string& error) {
        loop_.check_owner(); error.clear();
        if(*failure_) { error=failure_;return false; }
        const auto* contract = vj_compiler_host_contract(identity);
        if (!contract || contract->module != vj_fs_async_host_module ||
            result_identity != static_cast<std::uint32_t>(VJCompilerHostType::BoolTask) ||
            arguments.size() != contract->arity) { error="Filesystem Task signature mismatch";return false; }
        using I=VJCompilerHostIdentity; using O=NativeFilesystemOperation;
        O operation;
        switch(identity) {
        case I::FsExistsAsync: operation=O::Exists;break;
        case I::FsIsFileAsync: operation=O::IsFile;break;
        case I::FsIsDirectoryAsync: operation=O::IsDirectory;break;
        case I::FsCreateDirectoryAsync: operation=O::CreateDirectory;break;
        case I::FsWriteBytesAsync: operation=O::WriteBytes;break;
        case I::FsWriteBytesNewAsync: operation=O::WriteBytesNew;break;
        case I::FsRemoveFileAsync: operation=O::RemoveFile;break;
        default: error="Filesystem Task operation is unsupported";return false;
        }
        auto path=values_.string_view(arguments[0],error); if(!path)return false;
        if(path->empty() || path->find('\0')!=std::string_view::npos) {
            error="Filesystem path is empty or contains NUL";return false;
        }
        std::span<const std::uint8_t> bytes;
        if(arguments.size()==2) {
            auto contents=values_.bytes_view(arguments[1],error);if(!contents)return false;bytes=*contents;
        }
        if(jobs_.size()==capacity_ || next_==std::numeric_limits<std::uint64_t>::max() ||
            path->size()>byte_budget_-admitted_bytes_ ||
            bytes.size()>byte_budget_-admitted_bytes_-path->size()) {
            error="Filesystem Task admission capacity exhausted";return false;
        }
        const auto weight=path->size()+bytes.size();
        FilesystemWorkerQueue::Request request{next_,operation,cwd_,std::string(*path),
            std::vector<std::uint8_t>(bytes.begin(),bytes.end())};
        auto [job,inserted]=jobs_.emplace(next_,Job{{},weight});
        if(!inserted) {error="Filesystem Task job identity collision";return false;}
        char message[512]{};
        if(vj_cpp_task_scheduler_create_external_task(scheduler_,VJ_CPP_SCALAR_BOOL,
                boolean_identity_,&job->second.task,message,sizeof(message))!=VJ_STATUS_OK) {
            jobs_.erase(job);error=message;return false;
        }
        try { loop_.retain_work(); }
        catch (...) {
            if(vj_cpp_task_scheduler_reject_external_task(scheduler_,job->second.task,
                "Filesystem Task work retention failed",message,sizeof(message))!=VJ_STATUS_OK)
                record_failure(message);
            jobs_.erase(job);throw;
        }
        std::error_code failure;
        if(!queue_.submit(request,failure)) {
            if(vj_cpp_task_scheduler_reject_external_task(scheduler_,job->second.task,
                "Filesystem Task admission rejected",message,sizeof(message))!=VJ_STATUS_OK)
                record_failure(message);
            jobs_.erase(job);loop_.release_work();error="Filesystem Task admission rejected";return false;
        }
        admitted_bytes_+=weight;result=job->second.task;++next_;return true;
    }
private:
    struct Job { VjValue task; std::size_t bytes; };
    void drain(bool publish) noexcept {
        while(auto completion=queue_.take()) {
            auto job=jobs_.find(completion->id);
            if(job==jobs_.end()) std::terminate();
            char message[512]{};
            if(publish && std::holds_alternative<bool>(completion->result)) {
                const VjValue value{VJ_VALUE_BOOL,0,std::get<bool>(completion->result)?1u:0u};
                const auto status=vj_cpp_task_scheduler_settle_external_task(scheduler_,job->second.task,
                    value,message,sizeof(message));
                if(status!=VJ_STATUS_OK) {
                    record_failure(message);
                    // An unsuccessful publication must not leave an awaiting
                    // source Task with no future result producer.
                    const auto rejected=vj_cpp_task_scheduler_reject_external_task(scheduler_,job->second.task,
                        "Filesystem Task publication failed",message,sizeof(message));
                    if(rejected!=VJ_STATUS_OK) record_failure(message);
                }
            } else {
                const char* reason=publish?"Filesystem native operation failed":"Filesystem service shutdown";
                std::string detail;
                try {
                    if(publish)if(auto* failure=std::get_if<std::error_code>(&completion->result)) {
                        detail=failure->message();reason=detail.c_str();
                    }
                } catch(...) {}
                if(vj_cpp_task_scheduler_reject_external_task(scheduler_,job->second.task,
                    reason,message,sizeof(message))!=VJ_STATUS_OK) record_failure(message);
            }
            admitted_bytes_-=job->second.bytes;jobs_.erase(job);loop_.release_work();
        }
    }
    void record_failure(const char* message) noexcept {
        if(!failure_[0]) std::snprintf(failure_,sizeof(failure_),"%s",
            message && *message ? message : "Filesystem Task settlement failed");
    }
    HostLoop& loop_;void* scheduler_;ValueStore& values_;std::uint32_t boolean_identity_;
    std::filesystem::path cwd_;std::function<void()> pump_;
    std::size_t capacity_,byte_budget_,admitted_bytes_=0;std::uint64_t next_=1;
    std::map<std::uint64_t,Job> jobs_;
    char failure_[512]{};
    FilesystemWorkerQueue queue_;
};
}
