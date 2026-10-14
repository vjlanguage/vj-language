#pragma once
#include "vj/native_worker_queue.hpp"
#include "vj/host_loop.hpp"
#include "vj/value_store.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/component_scalar_cfg_abi.h"
#include <bcrypt.h>
#include <sodium.h>
#include <array>
#include <algorithm>
#include <memory>
#include <atomic>
#include <cstring>
#include <map>
#include <limits>
#include <cstdio>

namespace vj::engine::cpp {
struct BcryptRequest final {
    std::uint64_t id=0;
    std::array<char,73> password{};
    std::array<char,BCRYPT_HASHSIZE> hash{};
    const std::atomic<bool>* closing=nullptr;
    bool valid=false;
    BcryptRequest() noexcept=default;
    BcryptRequest(const BcryptRequest&)=delete;
    BcryptRequest& operator=(const BcryptRequest&)=delete;
    BcryptRequest(BcryptRequest&& other) noexcept { *this=std::move(other); }
    BcryptRequest& operator=(BcryptRequest&& other) noexcept {
        if(this!=&other) {
            sodium_memzero(password.data(),password.size());
            id=other.id;password=other.password;hash=other.hash;closing=other.closing;valid=other.valid;
            sodium_memzero(other.password.data(),other.password.size());
        }
        return *this;
    }
    ~BcryptRequest(){sodium_memzero(password.data(),password.size());}
};
struct BcryptCompletion {std::uint64_t id=0;bool matches=false;bool failed=false;};
struct BcryptPerform {
    BcryptCompletion operator()(BcryptRequest&& request) const noexcept {
        if(request.closing->load(std::memory_order_acquire))return {request.id,false,true};
        if(!request.valid)return {request.id,false,false};
        std::array<char,BCRYPT_HASHSIZE> actual{};
        const auto status=bcrypt_hashpw(request.password.data(),request.hash.data(),actual.data());
        const bool matches=status==0 && sodium_memcmp(actual.data(),request.hash.data(),60)==0;
        sodium_memzero(actual.data(),actual.size());
        return {request.id,matches,status!=0};
    }
};
// Expensive native work never borrows source values or settles source Tasks.
class BcryptTaskService final {
    using Queue=NativeWorkerQueue<BcryptRequest,BcryptCompletion,BcryptPerform>;
public:
    BcryptTaskService(HostLoop& loop,void* scheduler,ValueStore& values,
        std::uint32_t boolean_identity,std::function<void()> pump,
        std::size_t workers=2,std::size_t capacity=256)
        :loop_(loop),scheduler_(scheduler),values_(values),boolean_identity_(boolean_identity),
         pump_(std::move(pump)),workers_(workers),capacity_(capacity) {
        if(!workers || workers>64 || !capacity || capacity>65536)
            throw std::invalid_argument("Invalid bcrypt worker count or capacity");
        loop_.watch(this,[this]{drain(true);pump_();});
    }
    ~BcryptTaskService() {
        closing_.store(true,std::memory_order_release);
        if(queue_) {queue_->stop();drain(false);}
        loop_.unwatch(this);
    }
    BcryptTaskService(const BcryptTaskService&)=delete;
    BcryptTaskService& operator=(const BcryptTaskService&)=delete;
    const char* failure() const noexcept {return failure_;}
    std::uint32_t completion_identity() const noexcept {return boolean_identity_;}
    bool submit(std::uint32_t result_identity,std::span<const VjValue> arguments,
        VjValue& result,std::string& error) {
        loop_.check_owner();error.clear();
        if(*failure_) {error=failure_;return false;}
        if(result_identity!=static_cast<std::uint32_t>(VJCompilerHostType::BoolTask) || arguments.size()!=2) {
            error="Bcrypt Task signature mismatch";return false;
        }
        auto password=values_.string_view(arguments[0],error);if(!password)return false;
        auto hash=values_.string_view(arguments[1],error);if(!hash)return false;
        if(password->find('\0')!=std::string_view::npos) {error="Bcrypt passwords cannot contain NUL";return false;}
        if(jobs_.size()==capacity_ || next_==std::numeric_limits<std::uint64_t>::max()) {
            error="Bcrypt Task admission capacity exhausted";return false;
        }
        bool valid=hash->size()==60 && (*hash)[0]=='$' && (*hash)[1]=='2' &&
            ((*hash)[2]=='a' || (*hash)[2]=='b' || (*hash)[2]=='y') && (*hash)[3]=='$' &&
            (*hash)[4]>='0' && (*hash)[4]<='9' && (*hash)[5]>='0' && (*hash)[5]<='9' && (*hash)[6]=='$';
        unsigned cost=0;
        if(valid) {
            cost=unsigned((*hash)[4]-'0')*10+unsigned((*hash)[5]-'0');
            valid=cost>=4 && cost<=31;
            for(std::size_t i=7;i<hash->size();++i) {
                const auto c=(*hash)[i];
                valid=valid && ((c>='A' && c<='Z') || (c>='a' && c<='z') ||
                    (c>='0' && c<='9') || c=='.' || c=='/');
            }
        }
        if(valid && cost>16) {error="Bcrypt work factor exceeds host resource limit 16";return false;}
        static const int initialized=sodium_init();
        if(initialized<0) {error="libsodium initialization failed";return false;}
        BcryptRequest request;request.id=next_;request.valid=valid;request.closing=&closing_;
        const auto length=std::min(password->size(),request.password.size()-1);
        if(length)std::memcpy(request.password.data(),password->data(),length);
        if(valid)std::memcpy(request.hash.data(),hash->data(),hash->size());
        if(!queue_)queue_=std::make_unique<Queue>(workers_,capacity_,
            [](void* loop) noexcept {static_cast<HostLoop*>(loop)->wake();},&loop_);
        auto [job,inserted]=jobs_.emplace(next_,VjValue{});
        if(!inserted) {error="Bcrypt Task job identity collision";return false;}
        char message[512]{};
        if(vj_cpp_task_scheduler_create_external_task(scheduler_,VJ_CPP_SCALAR_BOOL,
            boolean_identity_,&job->second,message,sizeof(message))!=VJ_STATUS_OK) {
            jobs_.erase(job);error=message;return false;
        }
        try {loop_.retain_work();}
        catch(...) {reject(job->second,"Bcrypt work retention failed");jobs_.erase(job);throw;}
        bool admitted=false;
        try {admitted=queue_->submit(request);}
        catch(...) {
            reject(job->second,"Bcrypt admission failed");jobs_.erase(job);loop_.release_work();throw;
        }
        if(!admitted) {
            reject(job->second,"Bcrypt admission rejected");jobs_.erase(job);loop_.release_work();
            error="Bcrypt Task admission rejected";return false;
        }
        result=job->second;++next_;return true;
    }
private:
    void record_failure(const char* message) noexcept {
        if(!failure_[0])std::snprintf(failure_,sizeof(failure_),"%s",
            message && *message?message:"Bcrypt Task settlement failed");
    }
    void reject(VjValue task,const char* reason) noexcept {
        char message[512]{};
        if(vj_cpp_task_scheduler_reject_external_task(scheduler_,task,reason,message,sizeof(message))!=VJ_STATUS_OK)
            record_failure(message);
    }
    void drain(bool publish) noexcept {
        if(!queue_)return;
        while(auto completion=queue_->take()) {
            auto job=jobs_.find(completion->id);if(job==jobs_.end())std::terminate();
            if(publish && !completion->failed) {
                char message[512]{};const VjValue value{VJ_VALUE_BOOL,0,completion->matches?1u:0u};
                if(vj_cpp_task_scheduler_settle_external_task(scheduler_,job->second,value,message,sizeof(message))!=VJ_STATUS_OK) {
                    record_failure(message);reject(job->second,"Bcrypt publication failed");
                }
            } else reject(job->second,publish?"Bcrypt native provider failed":"Bcrypt service shutdown");
            jobs_.erase(job);loop_.release_work();
        }
    }
    HostLoop& loop_;void* scheduler_;ValueStore& values_;std::uint32_t boolean_identity_;
    std::function<void()> pump_;std::size_t workers_,capacity_;std::uint64_t next_=1;
    std::map<std::uint64_t,VjValue> jobs_;char failure_[512]{};
    std::atomic<bool> closing_{false};
    std::unique_ptr<Queue> queue_;
};
}
