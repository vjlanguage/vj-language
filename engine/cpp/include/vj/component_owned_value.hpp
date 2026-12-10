#pragma once
#include "vj/thread_identity.hpp"

#include "vj/component_frame.hpp"

namespace vj::engine::cpp {

class ValueConstruction;

// Immutable storage for a traced graph node. It is not an external GC root.
// The node owner must trace this value when reachable and publish it without
// collecting after seal. A weak authority avoids a node-to-runtime owner cycle.
class ComponentOwnedValue final {
    friend class ValueConstruction;
    friend class ComponentTaskStore;
    friend class ComponentJobFrames;
    friend class ComponentHttpValues;
    std::shared_ptr<const CheckedValueLayouts> layouts_;
    std::weak_ptr<const ComponentReferenceOwner> references_;
    std::uint32_t shape_;
    std::vector<std::uint64_t> words_, scratch_;
    const std::thread::id thread_ = current_thread_id();
    bool busy_ = false;

    ComponentOwnedValue(std::shared_ptr<const CheckedValueLayouts> layouts,
        std::shared_ptr<const ComponentReferenceOwner> references,
        std::uint32_t shape, std::span<const std::uint64_t> words)
        : ComponentOwnedValue(std::move(layouts), std::move(references), shape,
              std::vector<std::uint64_t>(words.begin(), words.end())) {}

    ComponentOwnedValue(std::shared_ptr<const CheckedValueLayouts> layouts,
        std::shared_ptr<const ComponentReferenceOwner> references,
        std::uint32_t shape, std::vector<std::uint64_t>&& words)
        : layouts_(std::move(layouts)), references_(references), shape_(shape),
          words_(std::move(words)),
          scratch_(2 * std::size_t(layouts_->layouts()[shape].traversal_depth)) {}

    template<class Visitor>
    bool visit(Visitor&& visitor, std::string& error) {
        error.clear();
        if (thread_ != current_thread_id() || busy_) {
            error = "owned component requires its idle execution thread"; return false;
        }
        auto references = references_.lock();
        if (!references) {
            error = "owned component requires its live idle reference authority"; return false;
        }
        busy_ = true;
        struct Guard { bool& flag; ~Guard() { flag = false; } } guard{busy_};
        return walk_component_value(*layouts_, shape_, words_, {}, true, scratch_,
            [&](std::uint32_t shape, IRTypeKind kind, std::uint64_t payload) {
                const VjValue value = kind == IR_TYPE_TASK
                    ? VjValue{VJ_VALUE_TASK_HANDLE, references->task_arena, payload}
                    : VjValue{kind == IR_TYPE_FUNCTION ? VJ_VALUE_FUNCTION_ID : VJ_VALUE_HEAP_HANDLE,
                        references->value_arena, payload};
                return references->validate(references->context.get(), *layouts_, shape, value, error)
                    && visitor(value);
            }, error);
    }

public:
    ComponentOwnedValue(const ComponentOwnedValue&) = delete;
    ComponentOwnedValue& operator=(const ComponentOwnedValue&) = delete;
    [[nodiscard]] bool belongs_to(const CheckedValueLayouts& layouts,
        const ComponentReferenceOwner& references, std::uint32_t type_word) const noexcept {
        return thread_ == current_thread_id() && !busy_ && layouts_.get() == &layouts &&
            references_.lock().get() == &references &&
            layouts_->graph().identity(shape_) == std::optional<std::uint32_t>(type_word);
    }
    [[nodiscard]] std::uint32_t type_word() const noexcept { return shape_ + 1; }
    // Callback must not collect, reenter, or retain the borrowed word span.
    template<class Reader>
    bool borrow(Reader&& reader, std::string& error) {
        if (thread_ != current_thread_id() || busy_) {
            error = "owned component requires its idle execution thread"; return false;
        }
        auto authority = references_.lock();
        if (!visit([](VjValue) { return true; }, error)) return false;
        busy_ = true;
        struct Guard { bool& flag; ~Guard() { flag = false; } } guard{busy_};
        return reader(std::span<const std::uint64_t>(words_), error);
    }
    [[nodiscard]] RootSource root_source() noexcept { return {nullptr, this, enumerate}; }
    static bool enumerate(const void* context, RootSink sink, void* sink_context, std::string& error) {
        if (!context || !sink) { error = "owned component enumeration requires an owner and sink"; return false; }
        auto& value = *static_cast<ComponentOwnedValue*>(const_cast<void*>(context));
        return value.visit([&](VjValue reference) {
            return sink(sink_context, std::span<const VjValue>(&reference, 1), error);
        }, error);
    }
};

} // namespace vj::engine::cpp
