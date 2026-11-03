#pragma once

#include "vj/checked_component_program.hpp"
#include "vj/component_heap.hpp"
#include "vj/value_construction.hpp"
#include <unordered_map>

namespace vj::engine::cpp {

// Program constants retain canonical heap identity through one runtime root.
class ComponentLiteralPool final {
    struct LiteralKey final {
        std::uint32_t shape = 0;
        std::int64_t literal = 0;
        friend bool operator==(const LiteralKey&, const LiteralKey&) = default;
    };
    struct LiteralKeyHash final {
        std::size_t operator()(const LiteralKey& key) const noexcept {
            std::size_t value = key.shape;
            value = (value * 1315423911u) ^ static_cast<std::uint64_t>(key.literal);
            return value;
        }
    };
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    ConstructionRoots::Node registration_;
    mutable std::unordered_map<LiteralKey, std::uint64_t, LiteralKeyHash> words_;
    bool ready_ = false;
    mutable bool busy_ = false;
    ComponentLiteralPool(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots)
        : program_(std::move(program)), heap_(std::move(heap)), references_(std::move(references)), roots_(std::move(roots)) {
        registration_.source = {nullptr, this, enumerate};
        roots_->attach(registration_);
    }
    std::optional<LiteralKey> key(std::uint32_t function, std::uint32_t shape,
        std::int64_t literal, std::string& error) const {
        if (function >= program_->functions().size() ||
            shape >= program_->shapes()->layouts().size() ||
            program_->shapes()->graph().nodes()[shape].kind != IR_TYPE_STRING ||
            literal < 0 || static_cast<std::uint64_t>(literal) > UINT32_MAX ||
            static_cast<std::uint64_t>(literal) >= program_->source()->literal_count()) {
            error = "literal pool key is outside its admitted program"; return {};
        }
        return LiteralKey{shape, literal};
    }
public:
    ComponentLiteralPool(const ComponentLiteralPool&) = delete;
    ComponentLiteralPool& operator=(const ComponentLiteralPool&) = delete;
    ~ComponentLiteralPool() {
        if (!roots_->on_thread() || busy_) std::terminate();
        roots_->detach(registration_);
    }
    static std::unique_ptr<ComponentLiteralPool> create(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots, std::string& error) {
        error.clear();
        if (!program || !heap || !references || !roots || !roots->idle() ||
            roots->references_.get() != references.get() || heap->shapes().get() != program->shapes().get() ||
            !heap->belongs_to(*references)) {
            error = "literal pool requires its exact idle program, heap and root authority"; return {};
        }
        auto pool = std::unique_ptr<ComponentLiteralPool>(new ComponentLiteralPool(program, heap, references, roots));
        pool->ready_ = true; return pool;
    }
    std::optional<std::size_t> allocation_entries(std::uint32_t function, std::uint32_t shape,
        std::int64_t literal, std::string& error) const {
        error.clear();
        if (!roots_->on_thread() || !ready_ || busy_ || !roots_->idle()) {
            error = "literal demand requires its ready idle execution owner"; return {};
        }
        const auto id = key(function, shape, literal, error); if (!id) return {};
        return words_.contains(*id) ? 0u : 1u;
    }
    std::optional<std::uint64_t> load(std::uint32_t function, std::uint32_t shape,
        std::int64_t literal, std::string& error) const {
        error.clear();
        if (!roots_->on_thread() || !ready_ || busy_ || !roots_->idle()) {
            error = "literal pool load requires its ready idle execution owner"; return {};
        }
        const auto id = key(function, shape, literal, error); if (!id) return {};
        const auto found = words_.find(*id);
        if (found == words_.end()) {
            busy_ = true;
            struct BusyGuard { bool& busy; ~BusyGuard(){busy=false;} } busy_guard{busy_};
            const auto string = program_->source()->literal_string(static_cast<std::size_t>(literal));
            if (!string || shape >= program_->shapes()->layouts().size()) {
                error = "literal pool key is outside its admitted program";
                return {};
            }
            const auto word = *program_->shapes()->graph().identity(shape);
            auto [slot, inserted] = words_.try_emplace(*id, 0);
            if (!inserted) return slot->second;
            struct Pending {
                decltype(words_)& words;
                LiteralKey id;
                bool committed = false;
                ~Pending(){if(!committed)words.erase(id);}
            } pending{words_,*id};
            auto origin = heap_->allocation_origin_scope(ComponentHeap::AllocationOrigin::LiteralPool);
            auto value = heap_->make_string(word, *string, error);
            if (!value) return {};
            slot->second = value->payload;
            pending.committed = true;
            return value->payload;
        }
        return found->second;
    }
    static bool enumerate(const void* context, RootSink sink, void* sink_context, std::string& error) {
        if (!context || !sink) { error = "literal pool enumeration requires an owner and sink"; return false; }
        auto& pool = *static_cast<ComponentLiteralPool*>(const_cast<void*>(context));
        if (!pool.roots_->on_thread() || !pool.ready_ || pool.busy_) {
            error = "literal pool enumeration requires its ready idle thread"; return false;
        }
        pool.busy_ = true;
        struct Guard { bool& value; ~Guard() { value = false; } } guard{pool.busy_};
        for (const auto& [key, word] : pool.words_) {
            (void)key;
            const VjValue value{VJ_VALUE_HEAP_HANDLE, pool.heap_->arena_id(), word};
            if (!sink(sink_context, std::span<const VjValue>(&value, 1), error)) return false;
        }
        return true;
    }
};

} // namespace vj::engine::cpp
