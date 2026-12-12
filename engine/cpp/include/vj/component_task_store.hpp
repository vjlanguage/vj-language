#pragma once
#include "vj/thread_identity.hpp"

#include "vj/value_construction.hpp"
#include "vj/component_ready_queue.hpp"
#include "vj/value_store.hpp"
#include <deque>
#include <utility>

namespace vj::engine::cpp {

class ComponentCollector;

// Task nodes own canonical results, not registered activation frames. Active
// execution and external completions must be rooted by the scheduler separately.
class ComponentTaskStore final : public std::enable_shared_from_this<ComponentTaskStore> {
    friend class ComponentCollector;
public:
    enum class State { Pending, Fulfilled, Rejected, Cancelled };
    enum class FailureKind { None, Execution, OutOfMemory };
    struct Failure final {
        FailureKind kind = FailureKind::Execution;
        std::string diagnostic;
        std::shared_ptr<ComponentOwnedValue> value;
    };
    // Logical creation provenance only. Physical retirement remains with the
    // producer/native owner; scopes contain no managed values or callbacks.
    class CancellationScope final {
        friend class ComponentTaskStore;
        std::uint32_t owner_=0;
        bool requested_=false;
        std::uint64_t live_request_id_=0;
        const std::thread::id thread_=current_thread_id();
    public:
        void bind_live_request(std::uint64_t id) {
            if (thread_ != current_thread_id() || !id || live_request_id_)
                throw std::logic_error("live request requires a fresh execution scope");
            live_request_id_ = id;
        }
        std::uint64_t live_request_id() const noexcept { return live_request_id_; }
        bool requested() const noexcept {
            if(thread_!=current_thread_id())std::terminate();
            return requested_;
        }
    };
    using Scope=std::shared_ptr<CancellationScope>;
    class ScopeLease final {
        ComponentTaskStore& owner_;
        Scope previous_,installed_;
    public:
        ScopeLease(ComponentTaskStore& owner,Scope scope):owner_(owner),installed_(std::move(scope)){
            if(owner_.thread_!=current_thread_id() || owner_.busy_ || !installed_ ||
                installed_->owner_!=owner_.arena_.id() || installed_->requested())
                throw std::logic_error("execution scope requires its live uncancelled Task owner");
            previous_=std::exchange(owner_.active_scope_,installed_);
        }
        ScopeLease(const ScopeLease&)=delete;
        ~ScopeLease(){
            if(owner_.thread_!=current_thread_id() || owner_.active_scope_!=installed_)std::terminate();
            owner_.active_scope_=std::move(previous_);
        }
    };

    class Resolver final {
        friend class ComponentTaskStore;
        std::weak_ptr<ComponentTaskStore> store_;
        VjValue task_;
        const std::thread::id thread_ = current_thread_id();
        Resolver(std::weak_ptr<ComponentTaskStore> store, VjValue task)
            : store_(std::move(store)), task_(task) {}
        std::shared_ptr<ComponentTaskStore> owner(std::string& error) {
            if (thread_ != current_thread_id()) {
                error = "Task resolver requires its execution thread"; return {};
            }
            auto store = store_.lock();
            if (!store) error = "Task resolver owner has expired";
            return store;
        }
    public:
        Resolver(const Resolver&) = delete;
        Resolver& operator=(const Resolver&) = delete;
        bool belongs_to(const ComponentTaskStore& store,VjValue task) const noexcept {
            return thread_==current_thread_id() && store_.lock().get()==&store &&
                task_.tag==task.tag && task_.auxiliary==task.auxiliary && task_.payload==task.payload;
        }
        bool fulfill(ValueConstruction& value, std::string& error) {
            error.clear(); auto store = owner(error);
            return store && store->settle(task_, &value, State::Fulfilled, {}, error);
        }
        bool reject(std::string_view diagnostic, std::string& error) {
            error.clear(); auto store = owner(error);
            return store && store->settle(task_, nullptr, State::Rejected, diagnostic, error);
        }
        bool reject_owned(std::string diagnostic,std::string& error) {
            error.clear();auto store=owner(error);
            return store && store->settle(task_,nullptr,State::Rejected,{},error,&diagnostic,FailureKind::Execution);
        }
        bool reject_failure(Failure failure, std::string& error) {
            error.clear(); auto store = owner(error);
            return store && store->settle(task_, nullptr, State::Rejected, {}, error,
                &failure.diagnostic, failure.kind, std::move(failure.value));
        }
        bool reject_value(ValueConstruction& value, std::string& error) {
            error.clear(); auto store = owner(error);
            if (!store) return false;
            if (!store->enter(error)) return false;
            auto* entry=store->resolve(task_,error);
            if(!entry)return false;
            if(entry->state!=State::Pending){error="Task is already settled";return false;}
            if(entry->scope && entry->scope->requested()){
                error="Task execution scope is cancelled";return false;
            }
            std::string diagnostic="Task rejected with an external value";
            auto retained = value.seal_shared(error);
            if (!retained) return false;
            Failure failure;
            failure.kind = FailureKind::Execution;
            failure.diagnostic.swap(diagnostic);
            failure.value = std::move(retained);
            return store->settle(task_, nullptr, State::Rejected, {}, error,
                &failure.diagnostic, failure.kind, std::move(failure.value));
        }
        bool reject_out_of_memory(std::string& error) {
            error.clear();auto store=owner(error);
            return store && store->settle(task_,nullptr,State::Rejected,{},error,nullptr,FailureKind::OutOfMemory);
        }
        bool cancel(std::string& error) {
            error.clear(); auto store = owner(error);
            return store && store->settle(task_, nullptr, State::Cancelled, {}, error);
        }
    };
    struct Publication { VjValue task; std::unique_ptr<Resolver> resolver; };
private:
    struct Entry {
        std::uint32_t shape;
        Scope scope;
        State state = State::Pending;
        FailureKind failure = FailureKind::None;
        std::unique_ptr<ComponentOwnedValue> result;
        std::shared_ptr<ComponentOwnedValue> failure_value;
        std::string diagnostic;
        std::vector<std::weak_ptr<ComponentReadyQueue::Token>> waiters;
        Entry(std::uint32_t shape, const Scope& scope) noexcept : shape(shape), scope(scope) {}
    };
    struct Slot { std::uint32_t generation = 1; mutable std::optional<Entry> entry; };
    ArenaIdentity arena_;
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::weak_ptr<const ComponentReferenceOwner> references_;
    bool bound_ = false;
    std::uint32_t max_entries_;
    std::deque<Slot> slots_;
    std::vector<std::uint32_t> free_;
    std::vector<std::uint8_t> collection_task_marked_;
    const std::thread::id thread_ = current_thread_id();
    bool busy_ = false;
    std::uint64_t allocation_debt_ = 0;
    Scope active_scope_;
    std::uint64_t cancellation_epoch_=0;
    struct Busy { bool& flag; explicit Busy(bool& flag) : flag(flag) { flag = true; } ~Busy() { flag = false; } };
    explicit ComponentTaskStore(std::shared_ptr<const CheckedValueLayouts> shapes, std::uint32_t limit)
        : shapes_(std::move(shapes)), max_entries_(limit) {}
    bool enter(std::string& error) const {
        if (thread_ != current_thread_id() || busy_) {
            error = "Task store requires its idle execution thread"; return false;
        }
        return true;
    }
    Entry* resolve(VjValue task, std::string& error) const {
        const auto index = static_cast<std::uint32_t>(task.payload);
        if (thread_ != current_thread_id() || task.tag != VJ_VALUE_TASK_HANDLE ||
            task.auxiliary != arena_.id() || !index || index > slots_.size()) {
            error = "Task reference has a foreign owner or invalid slot"; return nullptr;
        }
        const auto& slot = slots_[index - 1];
        if (!slot.entry || slot.generation != static_cast<std::uint32_t>(task.payload >> 32)) {
            error = "Task reference is stale"; return nullptr;
        }
        return &*slot.entry;
    }
    bool settle(VjValue task, ValueConstruction* value, State state,
        std::string_view diagnostic, std::string& error, std::string* owned_diagnostic=nullptr,
        FailureKind failure=FailureKind::Execution, std::shared_ptr<ComponentOwnedValue> failure_value={}) {
        if (!enter(error)) return false;
        auto authority = references_.lock();
        if (!authority) { error = "Task reference authority has expired"; return false; }
        Busy guard(busy_);
        auto* entry = resolve(task, error); if (!entry) return false;
        if (entry->state != State::Pending) { error = "Task is already settled"; return false; }
        if (failure_value && !failure_value->belongs_to(*shapes_, *authority,
                *failure_value->layouts_->graph().identity(failure_value->shape_))) {
            error = "Task rejection crosses canonical reference owners"; return false;
        }
        if (state == State::Fulfilled) {
            const auto completion = *shapes_->graph().identity(shapes_->graph().nodes()[entry->shape].children[0]);
            if (!value || !value->belongs_to(*shapes_, *authority, completion)) {
                error = "Task completion crosses canonical shape or reference owners"; return false;
            }
        }
        // Builders may cancel their execution while constructing a completion.
        // Decide at the shared terminal boundary, after canonical owner checks
        // and before sealing a result or allocating a rejection diagnostic.
        if (entry->scope && entry->scope->requested()) state = State::Cancelled;
        if (state == State::Fulfilled) {
            auto result = value->seal(error); if (!result) return false;
            entry->result = std::move(result); // Nonthrowing publication before terminal state.
        } else if (state == State::Rejected) {
            if(failure==FailureKind::Execution){
                if (owned_diagnostic && owned_diagnostic->empty())
                    *owned_diagnostic = "execution failure without diagnostic";
                else if (diagnostic.empty())
                    diagnostic = "execution failure without diagnostic";
                if(owned_diagnostic)entry->diagnostic.swap(*owned_diagnostic);
                else{std::string pending(diagnostic);entry->diagnostic.swap(pending);}
            }
            entry->failure=failure;
            entry->failure_value=std::move(failure_value);
        }
        entry->state = state;
        for (auto& waiter : entry->waiters) if (auto token = waiter.lock()) token->notify();
        std::vector<std::weak_ptr<ComponentReadyQueue::Token>>{}.swap(entry->waiters);
        return true;
    }
public:
    ComponentTaskStore(const ComponentTaskStore&) = delete;
    ComponentTaskStore& operator=(const ComponentTaskStore&) = delete;
    ~ComponentTaskStore() { if (thread_ != current_thread_id() || busy_) std::terminate(); }
    static std::shared_ptr<ComponentTaskStore> create(std::shared_ptr<const CheckedValueLayouts> shapes,
        std::uint32_t limit, std::string& error) {
        error.clear();
        if (!shapes || !limit) { error = "Task store requires canonical shapes and a positive entry limit"; return {}; }
        return std::shared_ptr<ComponentTaskStore>(new ComponentTaskStore(std::move(shapes), limit));
    }
    std::uint32_t arena_id() const noexcept { return arena_.id(); }
    Scope execution_scope(std::string& error){
        error.clear();if(!enter(error))return {};
        if(active_scope_){
            if(active_scope_->requested()){error="cannot admit work into a cancelled execution scope";return {};}
            return active_scope_;
        }
        auto scope=std::make_shared<CancellationScope>();scope->owner_=arena_.id();return scope;
    }
    Scope detached_execution_scope(std::string& error){
        error.clear();if(!enter(error))return {};
        auto scope=std::make_shared<CancellationScope>();scope->owner_=arena_.id();return scope;
    }
    bool cancel_execution(const Scope& scope,std::string& error){
        error.clear();if(!enter(error))return false;
        if(!scope || scope->owner_!=arena_.id()){error="execution cancellation has a foreign Task owner";return false;}
        if(scope->requested())return true;
        if(cancellation_epoch_==UINT64_MAX){error="execution cancellation epoch exhausted";return false;}
        scope->requested_=true;++cancellation_epoch_;return true;
    }
    std::optional<bool> cancellation_requested(VjValue task,std::string& error) const{
        error.clear();if(!enter(error))return {};
        const auto* entry=resolve(task,error);if(!entry)return {};
        return entry->scope && entry->scope->requested();
    }
    std::uint64_t cancellation_epoch() const noexcept{
        if(thread_!=current_thread_id() || busy_)std::terminate();return cancellation_epoch_;
    }
    // Host effects use the current logical scope to attach ownership to a
    // native resource whose operation has already completed. The scope itself
    // remains provenance only; the host retains and reconciles resource data.
    Scope current_scope(std::string& error) const {
        error.clear();
        if (!enter(error)) return {};
        return active_scope_;
    }

    bool bind_references(std::shared_ptr<const ComponentReferenceOwner> references, std::string& error) {
        error.clear(); if (!enter(error)) return false;
        if (bound_ || !references || references->task_arena != arena_.id() ||
            !references->value_arena || !references->context || !references->validate) {
            error = "Task authority binding requires its exact unbound owner"; return false;
        }
        references_ = references; bound_ = true; return true;
    }
    bool belongs_to(const CheckedValueLayouts& shapes, const ComponentReferenceOwner& references) const noexcept {
        return thread_ == current_thread_id() && !busy_ && shapes_.get() == &shapes &&
            references_.lock().get() == &references;
    }
    bool watch(VjValue task, const std::shared_ptr<ComponentReadyQueue::Token>& token, std::string& error) {
        error.clear(); if (!enter(error)) return false;
        if (!token || !token->can_bind()) { error = "Task watch requires an unbound execution-local token"; return false; }
        auto authority = references_.lock();
        if (!authority) { error = "Task watch authority has expired"; return false; }
        Busy guard(busy_); auto* entry = resolve(task, error); if (!entry) return false;
        if (entry->state == State::Pending) {
            if (entry->waiters.size() == entry->waiters.capacity())
                std::erase_if(entry->waiters, [](const auto& waiter) {
                    auto token = waiter.lock();
                    return !token || token->phase_ == ComponentReadyQueue::Token::Phase::Cancelled;
                });
            entry->waiters.emplace_back(token);
        }
        token->bound_ = true;
        if (entry->state != State::Pending) token->notify();
        return true;
    }
    bool validate(std::uint32_t shape, VjValue task, std::string& error) const {
        if (shape >= shapes_->layouts().size() || shapes_->graph().nodes()[shape].kind != IR_TYPE_TASK) {
            error = "Task reference requires its admitted Task shape"; return false;
        }
        const auto* entry = resolve(task, error);
        if (!entry) return false;
        // A task published from the same checked shape already carries the
        // exact completion-shape identity. Preserve the structural check for
        // relocated or otherwise equivalent shapes, but avoid walking the
        // graph for this common identity-equal case.
        if (entry->shape == shape) return true;
        if (!shapes_->graph().structurally_equivalent(shape, entry->shape)) {
            error = "Task reference completion shape differs"; return false;
        }
        return true;
    }
    std::optional<Publication> pending(std::uint32_t type_word, std::string& error) {
        error.clear(); if (!enter(error)) return {}; auto authority = references_.lock();
        if (!authority || !type_word || shapes_->graph().identity(type_word - 1) != std::optional(type_word) ||
            shapes_->graph().nodes()[type_word - 1].kind != IR_TYPE_TASK) {
            error = "Task publication requires its live authority and canonical Task shape"; return {};
        }
        if(active_scope_ && active_scope_->requested()){
            error="Task publication belongs to a cancelled execution scope";return {};
        }
        Busy guard(busy_);
        if (free_.empty() && slots_.size() >= max_entries_) { error = "Task entry limit reached"; return {}; }
        const auto index = free_.empty() ? static_cast<std::uint32_t>(slots_.size()) : free_.back();
        const auto generation = free_.empty() ? 1u : slots_[index].generation;
        const VjValue task{VJ_VALUE_TASK_HANDLE, arena_.id(), (std::uint64_t(generation) << 32) | (std::uint64_t(index) + 1)};
        auto resolver = std::unique_ptr<Resolver>(new Resolver(weak_from_this(), task));
        if (free_.empty()) slots_.emplace_back(); else free_.pop_back();
        slots_[index].entry.emplace(type_word - 1, active_scope_);
        if (allocation_debt_ != UINT64_MAX) ++allocation_debt_;
        return Publication{task, std::move(resolver)};
    }
    bool collection_due(std::string& error) const {
        error.clear(); if (!enter(error)) return false;
        return allocation_debt_ >= std::max(std::uint32_t{1}, max_entries_ / 2);
    }
    bool allocation_blocked(std::string& error) const {
        error.clear(); if (!enter(error)) return false;
        return free_.empty() && slots_.size() >= max_entries_;
    }
    std::optional<State> state(VjValue task, std::string& error) const {
        error.clear(); if (!enter(error)) return {}; const auto* entry = resolve(task, error);
        if (!entry) return {}; return entry->state;
    }
    // Close acknowledges a terminal Task; reachability alone owns reclamation.
    // An empty result is an ownership error, distinct from a pending Task.
    std::optional<bool> close(VjValue task, std::string& error) const {
        const auto current = state(task, error);
        if (!current) return {};
        return *current != State::Pending;
    }
    std::optional<bool> is_ready(VjValue task, std::string& error) const {
        const auto current = state(task, error);
        if (!current) return {};
        return *current != State::Pending;
    }
    template<class Reader>
    bool borrow_result(VjValue task, Reader&& reader, std::string& error) {
        return borrow_result_with_shape(task,[&](std::uint32_t,auto words,std::string& detail){
            return reader(words,detail);
        },error);
    }
private:
    friend class ComponentJobFrames;
    friend class ComponentHttpValues;
    template<class Reader>
    bool borrow_result_with_shape(VjValue task, Reader&& reader, std::string& error) {
        error.clear(); if (!enter(error)) return false; Busy guard(busy_);
        auto* entry = resolve(task, error); if (!entry) return false;
        if (entry->state != State::Fulfilled) { error = "Task does not have a fulfilled result"; return false; }
        const auto shape=entry->result->shape_;
        return entry->result->borrow([&](auto words,std::string& detail){
            return reader(shape,words,detail);
        },error);
    }
public:
    std::optional<FailureKind> failure_kind(VjValue task,std::string& error) const {
        error.clear();if(!enter(error))return {};const auto* entry=resolve(task,error);if(!entry)return {};
        return entry->failure;
    }
    std::optional<Failure> rejection(VjValue task, std::string& error) const {
        error.clear(); if (!enter(error)) return {};
        const auto* entry = resolve(task, error); if (!entry) return {};
        if (entry->state != State::Rejected) { error = "Task does not have a rejection"; return {}; }
        return Failure{entry->failure, entry->diagnostic, entry->failure_value};
    }
    std::optional<std::string> diagnostic(VjValue task, std::string& error) const {
        error.clear(); if (!enter(error)) return {}; const auto* entry = resolve(task, error);
        if (!entry) return {};
        if (entry->state != State::Rejected) { error = "Task does not have a rejection diagnostic"; return {}; }
        if(entry->failure==FailureKind::OutOfMemory)return std::string("Task producer ran out of memory");
        return entry->diagnostic;
    }
};

} // namespace vj::engine::cpp
