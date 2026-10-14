#pragma once
#include "vj/component_heap.hpp"
#include "vj/value_construction.hpp"
#include "vj/database_resource.hpp"
#include <unordered_map>

namespace vj::engine::cpp {
// Trusted native adoption; source fields cannot forge issuing-service authority.
class ComponentDatabaseCapabilities final {
    struct Authority{
        const std::thread::id thread=std::this_thread::get_id();
        bool revoked=false;
        std::size_t limit;
        std::unordered_map<const NativeResource*,std::weak_ptr<NativeResource>> issued;
        explicit Authority(std::size_t capacity):limit(capacity){}
        static bool validate(void* opaque,unsigned kind,const std::shared_ptr<NativeResource>& resource,std::string& error){
            const auto& self=*static_cast<const Authority*>(opaque);
            // ComponentHeap currently exposes one native-resource validator
            // for several independently owned resource families. Database
            // capabilities require issuance provenance; compiler-authenticated
            // local resources (for example Ed25519 keys) only need their exact
            // nominal kind here and are never source-constructible.
            if(kind!=static_cast<unsigned>(VJCompilerHostType::DbDatabase) &&
                kind!=static_cast<unsigned>(VJCompilerHostType::DbTransaction))
                return resource && resource->kind()==kind;
            if(self.thread!=std::this_thread::get_id() || self.revoked || !resource || resource->kind()!=kind){
                error="database capability requires its live issuing authority";return false;
            }
            const auto it=self.issued.find(resource.get());
            if(it==self.issued.end() || it->second.lock()!=resource){
                error="database capability was not issued by this owner";return false;
            }
            return true;
        }
    };
    std::shared_ptr<Authority> authority_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    unsigned database_=0,transaction_=0;
    bool busy_=false;
    explicit ComponentDatabaseCapabilities(std::size_t limit):authority_(std::make_shared<Authority>(limit)){}
    bool owner(std::string& error) const{
        error.clear();if(authority_->thread!=std::this_thread::get_id() || authority_->revoked || busy_){
            error="database capability operation requires its live idle execution owner";return false;
        }return true;
    }
    struct Busy{bool& value;explicit Busy(bool& flag):value(flag){value=true;}~Busy(){value=false;}};
    bool destination(unsigned word,ValueConstruction& output,std::string& error) const{
        if(!word || !heap_ || !output.belongs_to(*heap_->shapes(),*references_,word,*roots_)){
            error="database publication requires its exact private capability output";return false;
        }return true;
    }
    bool capacity(std::string& error){
        std::erase_if(authority_->issued,[](const auto& entry){return entry.second.expired();});
        if(authority_->issued.size()>=authority_->limit){error="database capability limit reached";return false;}return true;
    }
    bool publish(unsigned word,std::shared_ptr<NativeResource> resource,ValueConstruction& output,std::string& error){
        auto [entry,inserted]=authority_->issued.emplace(resource.get(),resource);
        if(!inserted){error="database capability identity is already registered";return false;}
        try{
            auto value=heap_->make_resource(word,resource,error);
            if(!value){authority_->issued.erase(entry);return false;}
            const std::uint64_t words[]{value->payload};return output.write({},words,error);
        }catch(...){
            // A heap entry may already own the candidate; retain its weak provenance.
            if(resource.use_count()==1)authority_->issued.erase(entry);
            throw;
        }
    }
public:
    ComponentDatabaseCapabilities(const ComponentDatabaseCapabilities&)=delete;
    ~ComponentDatabaseCapabilities(){if(authority_->thread!=std::this_thread::get_id() || busy_)std::terminate();authority_->revoked=true;}
    static std::unique_ptr<ComponentDatabaseCapabilities> create(std::size_t limit,std::string& error){
        error.clear();if(!limit || limit>65536){error="database capability limit must be in 1..65536";return {};}
        return std::unique_ptr<ComponentDatabaseCapabilities>(new ComponentDatabaseCapabilities(limit));
    }
    ComponentNativePolicy policy() const noexcept{return {authority_,Authority::validate};}
    bool bind(std::shared_ptr<ComponentHeap> heap,std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots,unsigned database,unsigned transaction,std::string& error){
        if(!owner(error))return false;
        if(heap_ || !heap || !references || !roots || !heap->belongs_to(*references) ||
            !roots->belongs_to(*references) || !heap->uses_native_policy(policy())){
            error="database binding requires its exact unbound heap, policy, references and roots";return false;
        }
        const auto& shapes=*heap->shapes();
        const auto shape=[&](unsigned word,VJCompilerHostType kind){
            if (!word || word>shapes.graph().nodes().size() || shapes.graph().identity(word-1)!=std::optional(word)) return false;
            const auto& node=shapes.graph().nodes()[word-1];
            const auto* contract=vj_compiler_host_type_node(kind);
            return shapes.layouts()[word-1].resource_kind==static_cast<unsigned>(kind) ||
                (node.kind==IR_TYPE_STRUCT && !node.is_variant && contract && contract->nominal_name && node.name==contract->nominal_name);
        };
        if(!shape(database,VJCompilerHostType::DbDatabase) || (transaction && !shape(transaction,VJCompilerHostType::DbTransaction))){
            error="database binding requires compiler-selected opaque Database/Transaction shapes";return false;
        }
        heap_=std::move(heap);references_=std::move(references);roots_=std::move(roots);database_=database;transaction_=transaction;return true;
    }
    bool publish_database(std::unique_ptr<SqlitePool> pool,ValueConstruction& output,std::string& error){
        if(!owner(error) || !destination(database_,output,error) || !capacity(error))return false;
        if(!pool){error="database publication requires an owned native pool";return false;}
        Busy guard(busy_);return publish(database_,std::make_shared<DatabaseResource>(std::move(pool)),output,error);
    }
    bool publish_transaction(std::shared_ptr<DatabaseTransactionState> state,ValueConstruction& output,std::string& error){
        if(!owner(error) || !destination(transaction_,output,error) || !capacity(error))return false;
        if(!state || state->status!=DatabaseTransactionState::Status::Active || state->in_flight || !state->lease ||
            !Authority::validate(authority_.get(),static_cast<unsigned>(VJCompilerHostType::DbDatabase),state->database,error) ||
            !state->database->owns_lease(*state->lease) || !state->lease->observed_transaction_active() || state->lease->has_query()){
            if(error.empty())error="transaction publication requires its issued database and idle active lease";return false;
        }
        Busy guard(busy_);return publish(transaction_,std::make_shared<DatabaseTransactionResource>(std::move(state)),output,error);
    }
    std::shared_ptr<DatabaseResource> database(VjValue value,std::string& error){
        if(!owner(error) || !heap_){if(error.empty())error="database authority is unbound";return {};}
        Busy guard(busy_);return std::dynamic_pointer_cast<DatabaseResource>(heap_->resource(value,database_,error));
    }
    std::shared_ptr<DatabaseTransactionState> transaction(VjValue value,std::string& error){
        if(!owner(error) || !heap_ || !transaction_){if(error.empty())error="transaction authority is unbound";return {};}
        Busy guard(busy_);auto resource=std::dynamic_pointer_cast<DatabaseTransactionResource>(heap_->resource(value,transaction_,error));
        return resource?resource->state():nullptr;
    }
    bool revoke(std::string& error){if(!owner(error))return false;authority_->revoked=true;return true;}
};
}
