#pragma once

#include "vj/component_task_store.hpp"
#include "vj/native_completion_inbox.hpp"

namespace vj::engine::cpp {

// The loop owns managed values and resource leases. A native binding may borrow
// native resources until its ticket terminal action, but must never hand these
// registry/root/resolver owners to a worker. Lease destruction must not reenter.
template<class Payload, class Lease>
class ComponentNativeOperations final {
    using Inbox = NativeCompletionInbox<Payload>;
public:
    using Handle = typename Inbox::Handle;
    using Ticket = typename Inbox::Ticket;
    struct Publication { VjValue task; Handle handle; Ticket ticket; };
private:
    struct Operation {
        std::shared_ptr<ConstructionRoots> roots;
        std::unique_ptr<ComponentTaskStore::Resolver> resolver;
        std::unique_ptr<ComponentOwnedValue> captured;
        std::shared_ptr<Lease> lease;
        ConstructionRoots::Node registration;
        VjValue task{};
        Handle handle;
        std::uint32_t completion_word = 0;
        bool settled = false,cancellation_requested=false;
        static bool enumerate(const void* opaque, RootSink sink, void* context, std::string& error) {
            const auto& self = *static_cast<const Operation*>(opaque);
            if (!sink(context, std::span<const VjValue>(&self.task, 1), error)) return false;
            if (!self.captured) return true;
            const auto captured = self.captured->root_source();
            return enumerate_root_sources(&captured, sink, context, error);
        }
        ~Operation() {
            // Failure before worker dispatch also retires a privately created
            // Task. Successful publication is always retired by drain().
            if (resolver && !settled) {
                std::string error;
                if (!resolver->cancel(error)) std::terminate();
            }
            if (roots) roots->detach(registration);
        }
    };
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::shared_ptr<ComponentTaskStore> tasks_;
    Inbox inbox_;
    std::vector<std::unique_ptr<Operation>> operations_;
    std::optional<typename Inbox::Delivery> delivery_;
    std::uint32_t active_ = 0;
    std::uint64_t cancellation_epoch_=0;
    bool closing_ = false, busy_ = false;
    const std::thread::id thread_ = std::this_thread::get_id();
    bool enter(std::string& error) const {
        error.clear();
        if (thread_ != std::this_thread::get_id() || busy_ || !roots_->idle()) {
            error = "native operations require their idle execution/root owner"; return false;
        }
        return true;
    }
    struct Busy { bool& flag; explicit Busy(bool& value) : flag(value) { flag = true; } ~Busy() { flag = false; } };
    ComponentNativeOperations(std::shared_ptr<const CheckedValueLayouts> shapes,
        std::shared_ptr<const ComponentReferenceOwner> references, std::shared_ptr<ConstructionRoots> roots,
        std::shared_ptr<ComponentTaskStore> tasks, std::uint32_t capacity)
        : shapes_(std::move(shapes)), references_(std::move(references)), roots_(std::move(roots)),
          tasks_(std::move(tasks)), inbox_(capacity), operations_(capacity) {}
public:
    ComponentNativeOperations(const ComponentNativeOperations&) = delete;
    ComponentNativeOperations& operator=(const ComponentNativeOperations&) = delete;
    ~ComponentNativeOperations() {
        if (thread_ != std::this_thread::get_id() || busy_ || active_ || delivery_) std::terminate();
    }
    static std::unique_ptr<ComponentNativeOperations> create(
        std::shared_ptr<const CheckedValueLayouts> shapes, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots, std::shared_ptr<ComponentTaskStore> tasks,
        std::uint32_t capacity, std::string& error) {
        error.clear();
        if (!shapes || !references || !roots || !tasks || !capacity || !roots->idle() ||
            roots->references_.get() != references.get() || !tasks->belongs_to(*shapes, *references)) {
            error = "native operations require exact canonical Task/root/reference owners"; return {};
        }
        return std::unique_ptr<ComponentNativeOperations>(new ComponentNativeOperations(
            std::move(shapes), std::move(references), std::move(roots), std::move(tasks), capacity));
    }
    bool set_wakeup(std::shared_ptr<NativeCompletionWake> wake, std::string& error) {
        return enter(error) && inbox_.set_wakeup(std::move(wake), error);
    }
    std::optional<bool> admission_available(std::string& error) const {
        error.clear();
        if (thread_ != std::this_thread::get_id() || busy_ || !roots_->idle()) {
            error = "native admission capacity requires its idle execution/root owner";
            return {};
        }
        return !closing_ && !delivery_ && active_ < operations_.size();
    }
    ComponentTaskStore::Scope current_scope(std::string& error) const {
        error.clear();
        if (thread_ != std::this_thread::get_id() || busy_) {
            error = "native operations require their idle execution owner";
            return {};
        }
        return tasks_->current_scope(error);
    }
    // Captured ownership transfers on invocation, including failure. No
    // collection occurs between incoming transfer and registration/publication.
    std::optional<Publication> issue(std::uint32_t task_word,
        std::unique_ptr<ComponentOwnedValue> captured, std::uint32_t captured_word,
        std::shared_ptr<Lease> lease, std::string& error) {
        if (!enter(error)) return {};
        if (closing_ || delivery_) { error = "native admission requires an open owner without an unpublished delivery"; return {}; }
        if ((captured && !captured->belongs_to(*shapes_, *references_, captured_word)) ||
            (!captured && captured_word)) { error = "native captured value has a foreign canonical owner"; return {}; }
        if (captured && !captured->borrow([](auto, auto&) { return true; }, error)) return {};
        auto reserved = inbox_.reserve(error);
        if (!reserved) return {};
        Busy guard(busy_);
        auto op = std::make_unique<Operation>(); op->roots = roots_;
        op->captured = std::move(captured); op->lease = std::move(lease);
        auto task = tasks_->pending(task_word, error);
        if (!task) { (void)reserved->ticket.discard_reserved(); return {}; }
        op->task = task->task; op->resolver = std::move(task->resolver);
        op->completion_word = *shapes_->graph().identity(shapes_->graph().nodes()[task_word - 1].children[0]);
        op->registration.source = {nullptr, op.get(), Operation::enumerate};
        roots_->attach(op->registration);
        op->handle = reserved->handle;
        const auto slot = op->handle.slot();
        if (slot >= operations_.size() || operations_[slot]) std::terminate();
        const auto published = op->task;
        operations_[slot] = std::move(op); ++active_;
        return Publication{published, reserved->handle, std::move(reserved->ticket)};
    }
    bool cancel(const Handle& handle, std::string& error) {
        if (!enter(error)) return false;
        const auto slot = handle.slot();
        if (slot >= operations_.size() || !operations_[slot] || !(operations_[slot]->handle == handle)) {
            error = "native cancellation lacks an active exact operation"; return false;
        }
        if (delivery_ && delivery_->handle == handle) {
            delivery_->outcome = Inbox::Outcome::Cancelled; delivery_->failure = 0; delivery_->payload.reset(); return true;
        }
        return inbox_.cancel(handle, error);
    }
    bool request_close(std::string& error) {
        if (!enter(error)) return false;
        if (!inbox_.close(error)) return false;
        closing_ = true;
        if (delivery_) { delivery_->outcome = Inbox::Outcome::Cancelled; delivery_->failure = 0; delivery_->payload.reset(); }
        return true;
    }
    // Builder runs on the execution thread and returns registered, complete
    // canonical storage. It may collect but cannot reenter this registry or
    // retain captured spans. Conversion must leave the immutable native source
    // unchanged until settlement. Failures retain data/roots/leases for retry.
    template<class Builder>
    std::optional<std::uint32_t> drain(Builder&& builder, std::string& error) {
        if (!enter(error)) return {};
        if(cancellation_epoch_!=tasks_->cancellation_epoch()){
            for(auto& operation:operations_){
                if(!operation || operation->cancellation_requested)continue;
                const auto requested=tasks_->cancellation_requested(operation->task,error);if(!requested)return {};
                if(!*requested)continue;
                if(!cancel(operation->handle,error))return {};
                operation->cancellation_requested=true;
            }
            cancellation_epoch_=tasks_->cancellation_epoch();
        }
        Busy guard(busy_); std::uint32_t count = 0;
        for (;;) {
            if (!delivery_) {
                auto next = inbox_.pop(error);
                if (next) delivery_.emplace(std::move(*next));
            }
            if (!delivery_) return error.empty() ? std::optional(count) : std::nullopt;
            const auto slot = delivery_->handle.slot();
            if (slot >= operations_.size() || !operations_[slot] || !(operations_[slot]->handle == delivery_->handle)) {
                error = "native completion lacks its retained exact operation"; return {};
            }
            auto& op = *operations_[slot];
            if (delivery_->outcome == Inbox::Outcome::Success) {
                auto value = builder(std::as_const(*delivery_->payload), op.lease.get(),
                                     op.captured.get(), op.completion_word, error);
                if (!value) return {};
                if (!value->belongs_to(*shapes_, *references_, op.completion_word, *roots_)) {
                    error = "native result requires its exact registered canonical completion domain"; return {};
                }
                if (!op.resolver->fulfill(*value, error)) return {};
            } else if (delivery_->outcome == Inbox::Outcome::Cancelled) {
                if (!op.resolver->cancel(error)) return {};
            } else {
                const auto diagnostic = delivery_->outcome == Inbox::Outcome::Abandoned
                    ? std::string("native producer abandoned its operation")
                    : "native operation failed: " + std::to_string(delivery_->failure);
                if (!op.resolver->reject(diagnostic, error)) return {};
            }
            op.settled = true;
            operations_[slot].reset(); --active_; delivery_.reset(); ++count;
        }
    }
    std::optional<bool> quiescent(std::string& error) const {
        if (!enter(error)) return {};
        const auto stats = inbox_.statistics(error);
        if (!stats) return {}; return active_ == 0 && !delivery_ && stats->quiescent();
    }
    template<class Rep, class Period>
    bool wait_for(std::chrono::duration<Rep, Period> timeout, std::string& error) {
        if (!enter(error)) return false;
        return delivery_.has_value() || inbox_.wait_for(timeout, error);
    }
};

} // namespace vj::engine::cpp
