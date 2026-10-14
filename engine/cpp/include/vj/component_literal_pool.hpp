#pragma once

#include "vj/checked_component_program.hpp"
#include "vj/component_heap.hpp"
#include "vj/value_construction.hpp"
#include <unordered_map>

namespace vj::engine::cpp {

// Program constants retain canonical heap identity through one runtime root.
class ComponentLiteralPool final {
    struct LiteralKey final {
        std::uint32_t function = 0;
        std::uint32_t shape = 0;
        std::int64_t literal = 0;
        friend bool operator==(const LiteralKey&, const LiteralKey&) = default;
    };
    struct LiteralKeyHash final {
        std::size_t operator()(const LiteralKey& key) const noexcept {
            std::size_t value = key.function;
            value = (value * 1315423911u) ^ key.shape;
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
    bool ready_ = false, busy_ = false;
    ComponentLiteralPool(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots)
        : program_(std::move(program)), heap_(std::move(heap)), references_(std::move(references)), roots_(std::move(roots)) {
        registration_.source = {nullptr, this, enumerate};
        roots_->attach(registration_);
    }
    static std::optional<LiteralKey> key(std::uint32_t function, std::uint32_t shape,
        std::int64_t literal, std::string& error) {
        if (literal < 0 || static_cast<std::uint64_t>(literal) > UINT32_MAX) {
            error = "literal pool index exceeds its canonical domain"; return {};
        }
        return LiteralKey{function, shape, literal};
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
        const auto strings = program->source()->literal_strings_snapshot();
        const auto admitted_types = program->source()->admitted_types_snapshot();
        for (std::size_t f = 0; f < program->functions().size(); ++f) {
            if (f >= admitted_types.values.size()) {
                error = "literal pool has no admitted value-type table"; return {};
            }
            const auto& value_types = admitted_types.values[f];
            const auto body_owner=program->executable_body(static_cast<std::uint32_t>(f));
            if(!body_owner){error="literal pool function has no executable body";return {};}
            // Executable body instructions are already relocated into the
            // source generation's canonical literal table.  Looking up a
            // linked body's global literal identity in its private package
            // resource slice silently substituted unrelated strings.
            const auto body_strings = strings;
            for (const auto& op : body_owner->instructions) {
                if (op.opcode != VJ_CPP_OPCODE_STRING_CONSTANT) continue;
                if (op.result >= value_types.size() || !value_types[op.result] ||
                    value_types[op.result] - 1 >= program->shapes()->layouts().size()) {
                    error = "literal pool instruction has no admitted canonical result shape"; return {};
                }
                const auto shape = value_types[op.result] - 1;
                const auto id = key(static_cast<std::uint32_t>(f), shape, op.immediate, error); if (!id) return {};
                if (static_cast<std::uint64_t>(op.immediate) >= body_strings.size()) {
                    error = "literal pool instruction has no admitted text"; return {};
                }
                if (pool->words_.contains(*id)) continue;
                const auto word = *program->shapes()->graph().identity(shape);
                const auto value = heap->make_string(word, body_strings[op.immediate], error); if (!value) return {};
                pool->words_.emplace(*id, value->payload);
            }
        }
        pool->ready_ = true; return pool;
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
            const auto string = program_->source()->literal_string(static_cast<std::size_t>(literal));
            if (!string || shape >= program_->shapes()->layouts().size()) {
                error = "literal pool key is outside its admitted program";
                return {};
            }
            const auto word = *program_->shapes()->graph().identity(shape);
            auto value = heap_->make_string(word, *string, error);
            if (!value) return {};
            words_.emplace(*id, value->payload);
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
