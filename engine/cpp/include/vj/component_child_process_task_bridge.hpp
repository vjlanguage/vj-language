#pragma once

#include "vj/component_child_process_operations.hpp"
#include "vj/component_heap.hpp"
#include "vj/component_service_task.hpp"

#include <array>
#include <map>

namespace vj::engine::cpp {

// Child workers own only native bytes. This bridge owns the canonical Tasks and
// converts completions on the execution thread.
class ComponentChildProcessTaskBridge final {
public:
    using Kind = ComponentChildProcessOperations::Kind;
private:
    struct Pending {
        ComponentChildProcessOperations::Handle handle;
        std::unique_ptr<ComponentServiceTask> task;
        Kind kind;
        std::uint32_t completion_word;
        std::uint64_t child;
    };
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::shared_ptr<ComponentTaskStore> tasks_;
    ComponentChildProcessOperations native_;
    std::map<ComponentTaskStore::Scope, ComponentChildProcessOperations::Scope,
        std::owner_less<ComponentTaskStore::Scope>> scopes_;
    std::array<std::optional<Pending>, 32> pending_{};
    std::optional<ComponentChildProcessOperations::Delivery> delivery_;
    std::uint64_t cancellation_epoch_ = 0;
    const std::thread::id thread_ = std::this_thread::get_id();

    bool owner(std::string& error) const {
        error.clear();
        if (thread_ != std::this_thread::get_id()) {
            error = "child Task bridge requires its execution thread";
            return false;
        }
        return true;
    }
    ComponentChildProcessOperations::Scope scope(std::string& error) {
        auto logical = tasks_->current_scope(error);
        if (!error.empty() || !logical) {
            if (error.empty()) error = "child process requires an execution scope";
            return {};
        }
        const auto found = scopes_.find(logical);
        if (found != scopes_.end()) return found->second;
        auto native = native_.create_scope(error);
        if (!native) return {};
        scopes_.emplace(std::move(logical), native);
        return native;
    }
    ComponentChildProcessTaskBridge(std::shared_ptr<const CheckedValueLayouts> shapes,
        std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots,
        std::shared_ptr<ComponentTaskStore> tasks)
        : shapes_(std::move(shapes)), heap_(std::move(heap)),
          references_(std::move(references)), roots_(std::move(roots)), tasks_(std::move(tasks)) {}

public:
    static std::unique_ptr<ComponentChildProcessTaskBridge> create(
        std::shared_ptr<const CheckedValueLayouts> shapes, std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots, std::shared_ptr<ComponentTaskStore> tasks,
        std::string& error) {
        error.clear();
        if (!shapes || !heap || !references || !roots || !tasks ||
            heap->shapes().get() != shapes.get() || !roots->belongs_to(*references) ||
            !tasks->belongs_to(*shapes, *references)) {
            error = "child process binding requires canonical value and Task owners";
            return {};
        }
        return std::unique_ptr<ComponentChildProcessTaskBridge>(
            new ComponentChildProcessTaskBridge(std::move(shapes), std::move(heap),
                std::move(references), std::move(roots), std::move(tasks)));
    }
    bool set_wakeup(std::shared_ptr<NativeCompletionWake> wake, std::string& error) {
        return owner(error) && native_.set_wakeup(std::move(wake), error);
    }
    std::optional<std::uint64_t> spawn(std::string_view executable,
        std::span<const std::string> arguments, std::string_view cwd, std::string& error) {
        if (!owner(error)) return {};
        auto current = scope(error);
        return current ? native_.launch(current, executable, arguments, cwd, error) : std::nullopt;
    }
    std::optional<VjValue> submit(std::uint64_t child, Kind kind, std::size_t max_bytes,
        std::span<const std::uint8_t> input, std::uint32_t task_word, std::string& error) {
        if (!owner(error)) return {};
        auto current = scope(error);
        if (!current) return {};
        auto task = ComponentServiceTask::create(shapes_, references_, roots_, tasks_, task_word, error);
        if (!task) return {};
        const auto handle = native_.submit(current, child, kind, max_bytes, input, error);
        if (!handle) {
            auto reason = std::move(error);
            if (reason.empty()) reason = "child operation could not start";
            if (!task->reject(reason, error)) return {};
            return task->task();
        }
        const auto slot = handle->slot();
        if (slot >= pending_.size() || pending_[slot]) std::terminate();
        const auto value = task->task();
        const auto& task_type = shapes_->graph().nodes()[task_word - 1];
        if (task_type.kind != IR_TYPE_TASK || task_type.children.size() != 1) std::terminate();
        pending_[slot].emplace(Pending{*handle, std::move(task), kind,
            *shapes_->graph().identity(task_type.children[0]), child});
        return value;
    }
    bool close_child(std::uint64_t child, std::string& error) {
        if (!owner(error)) return false;
        auto current = scope(error);
        if (!current || !native_.close_child(current, child, error)) return false;
        for (auto& slot : pending_) {
            if (!slot || slot->child != child) continue;
            if (delivery_ && delivery_->handle == slot->handle) {
                delivery_->outcome = ComponentChildProcessOperations::Inbox::Outcome::Cancelled;
                delivery_->payload.reset();
            } else if (!native_.cancel(slot->handle, error)) return false;
        }
        return true;
    }
    bool cancel_scope(const ComponentTaskStore::Scope& logical, std::string& error) {
        if (!owner(error)) return false;
        const auto found = scopes_.find(logical);
        return found == scopes_.end() || native_.cancel_scope(found->second, error);
    }
    void retire_scope(const ComponentTaskStore::Scope& logical) noexcept {
        if (thread_ != std::this_thread::get_id()) std::terminate();
        const auto found = scopes_.find(logical);
        if (found == scopes_.end()) return;
        std::string error;
        if (!native_.cancel_scope(found->second, error)) std::terminate();
        scopes_.erase(found);
    }
    bool drain(std::string& error) {
        if (!owner(error)) return false;
        if (cancellation_epoch_ != tasks_->cancellation_epoch()) {
            for (auto& slot : pending_) {
                if (!slot) continue;
                const auto requested = slot->task->cancellation_requested(error);
                if (!requested) return false;
                if (!*requested) continue;
                if (delivery_ && delivery_->handle == slot->handle) {
                    delivery_->outcome = ComponentChildProcessOperations::Inbox::Outcome::Cancelled;
                    delivery_->payload.reset();
                } else if (!native_.cancel(slot->handle, error)) return false;
            }
            cancellation_epoch_ = tasks_->cancellation_epoch();
        }
        for (;;) {
            if (!delivery_) delivery_ = native_.pop(error);
            if (!error.empty()) return false;
            if (!delivery_) return true;
            const auto index = delivery_->handle.slot();
            if (index >= pending_.size() || !pending_[index] ||
                !(pending_[index]->handle == delivery_->handle)) {
                error = "child completion lacks its pending Task";
                return false;
            }
            auto& pending = *pending_[index];
            if (delivery_->outcome == ComponentChildProcessOperations::Inbox::Outcome::Cancelled) {
                pending.task->cancel();
            } else if (delivery_->outcome != ComponentChildProcessOperations::Inbox::Outcome::Success) {
                if (!pending.task->reject("child operation failed", error)) return false;
            } else if (!delivery_->payload->error.empty()) {
                if (!pending.task->reject(delivery_->payload->error, error)) return false;
            } else {
                std::optional<VjValue> bytes;
                if ((pending.kind == Kind::ReadStdout || pending.kind == Kind::ReadStderr) &&
                    !delivery_->payload->eof) {
                    const auto& variant = shapes_->graph().nodes()[pending.completion_word - 1];
                    if (variant.kind != IR_TYPE_STRUCT || !variant.is_variant ||
                        variant.children.size() != 2) {
                        error = "child read completion requires ReadResult";
                        return false;
                    }
                    const auto word = *shapes_->graph().identity(variant.children[0]);
                    bytes = heap_->make_bytes(word, delivery_->payload->bytes, error);
                    if (!bytes) return false;
                }
                auto value = ValueConstruction::create(shapes_, roots_, pending.completion_word, error);
                if (!value) return false;
                if (pending.kind == Kind::ReadStdout || pending.kind == Kind::ReadStderr) {
                    const auto& variant = shapes_->graph().nodes()[value->type_word() - 1];
                    const auto alternative = delivery_->payload->eof ? 1u : 0u;
                    if (variant.kind != IR_TYPE_STRUCT || !variant.is_variant ||
                        variant.children.size() != 2 || !value->select({},
                            std::bit_cast<std::uint64_t>(variant.variant_tags[alternative]), error)) return false;
                    if (alternative == 0) {
                        const std::uint32_t path[]{0};
                        if (!value->write(path, std::array<std::uint64_t, 1>{bytes->payload}, error)) return false;
                    }
                } else if (pending.kind == Kind::Wait) {
                    const std::uint64_t words[]{std::bit_cast<std::uint64_t>(delivery_->payload->number)};
                    if (!value->write({}, words, error)) return false;
                } else if (!value->write({}, std::span<const std::uint64_t>{}, error)) return false;
                if (!pending.task->fulfill(*value, error)) return false;
            }
            pending_[index].reset();
            delivery_.reset();
        }
    }
    std::optional<bool> pending(std::string& error) const {
        if (!owner(error)) return {};
        for (const auto& slot : pending_) if (slot) return true;
        return false;
    }
    bool close(std::string& error) {
        if (!owner(error)) return false;
        if (!native_.close(error)) return false;
        delivery_.reset();
        for (auto& slot : pending_) slot.reset();
        scopes_.clear();
        return true;
    }
};

} // namespace vj::engine::cpp
