#pragma once

#include "vj/checked_component_program.hpp"
#include "vj/component_heap.hpp"
#include "vj/value_construction.hpp"
#include <unordered_map>

namespace vj::engine::cpp {

// Program constants retain canonical heap identity through one runtime root.
class ComponentLiteralPool final {
    struct LiteralKey final {
        std::uint32_t string_shape = 0;
        std::int64_t literal = 0;
        friend bool operator==(const LiteralKey&, const LiteralKey&) = default;
    };
    struct LiteralKeyHash final {
        std::size_t operator()(const LiteralKey& key) const noexcept {
            std::size_t value = key.string_shape;
            value = (value * 1315423911u) ^ static_cast<std::uint64_t>(key.literal);
            return value;
        }
    };
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::uint32_t string_shape_ = UINT32_MAX;
    std::uint32_t string_word_ = 0;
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
    std::optional<LiteralKey> key(const CheckedTypeGraph& frame_graph,
        std::uint32_t function, std::uint32_t instruction, std::uint32_t shape,
        std::int64_t literal, std::string& error) const {
        const auto frame_nodes = frame_graph.nodes();
        const char* rejection = nullptr;
        if (function >= program_->functions().size()) {
            rejection = "function_out_of_range";
        } else if (shape >= frame_nodes.size()) {
            rejection = "frame_shape_out_of_range";
        } else if (frame_nodes[shape].kind != IR_TYPE_STRING) {
            rejection = "frame_shape_not_string";
        } else if (string_shape_ == UINT32_MAX || !string_word_) {
            rejection = "canonical_string_identity_missing";
        } else if (literal < 0 || static_cast<std::uint64_t>(literal) > UINT32_MAX) {
            rejection = "literal_out_of_range";
        }
        if (rejection) {
            const auto program_nodes = program_->shapes()->graph().nodes();
            const auto source_functions = program_->source()->functions();
            const auto source_types = program_->source()->checked_types().nodes();
            const auto source_root = function < source_functions.size() &&
                instruction < source_functions[function].instructions.size() &&
                source_functions[function].instructions[instruction].result <
                    source_functions[function].value_type_roots.size()
                ? source_functions[function].value_type_roots[
                    source_functions[function].instructions[instruction].result] : 0U;
            error = std::string("literal_key_rejected:") + rejection + " f=" +
                std::to_string(function) + " i=" + std::to_string(instruction) +
                " fs=" + std::to_string(shape) + " fk=" + std::to_string(shape < frame_nodes.size()
                    ? static_cast<unsigned>(frame_nodes[shape].kind) : UINT32_MAX) +
                " root=" + std::to_string(source_root) + " rk=" + std::to_string(source_root &&
                    source_root - 1 < source_types.size()
                    ? static_cast<unsigned>(source_types[source_root - 1].kind) : UINT32_MAX) +
                " pk=" + std::to_string(shape < program_nodes.size()
                    ? static_cast<unsigned>(program_nodes[shape].kind) : UINT32_MAX) +
                " lit=" + std::to_string(literal) + "/" + std::to_string(program_->source()->literal_count());
            return {};
        }
        return LiteralKey{string_shape_, literal};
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
        const auto& graph = program->shapes()->graph();
        for (std::uint32_t index = 0; index < graph.nodes().size(); ++index) {
            if (graph.nodes()[index].kind != IR_TYPE_STRING) continue;
            const auto word = graph.identity(index);
            if (!word) {
                error = "literal pool cannot resolve its admitted String identity";
                return {};
            }
            pool->string_shape_ = index;
            pool->string_word_ = *word;
            break;
        }
        pool->ready_ = true; return pool;
    }
    std::optional<std::size_t> allocation_entries(const CheckedTypeGraph& frame_graph,
        std::uint32_t function, std::uint32_t instruction, std::uint32_t shape,
        std::int64_t literal, std::string& error) const {
        error.clear();
        if (!roots_->idle() || !ready_ || busy_) {
            error = "literal demand requires its ready idle execution owner"; return {};
        }
        const auto id = key(frame_graph, function, instruction, shape, literal, error); if (!id) return {};
        if (words_.contains(*id)) return 0u;
        if (static_cast<std::uint64_t>(literal) >= program_->source()->literal_count()) {
            error = "literal_key_rejected:literal_out_of_range";
            return {};
        }
        return 1u;
    }
    std::optional<std::uint64_t> load(const CheckedTypeGraph& frame_graph,
        std::uint32_t function, std::uint32_t instruction, std::uint32_t shape,
        std::int64_t literal, std::string& error) const {
        error.clear();
        if (!roots_->idle() || !ready_ || busy_) {
            error = "literal pool load requires its ready idle execution owner"; return {};
        }
        const auto id = key(frame_graph, function, instruction, shape, literal, error); if (!id) return {};
        const auto found = words_.find(*id);
        if (found == words_.end()) {
            busy_ = true;
            struct BusyGuard { bool& busy; ~BusyGuard(){busy=false;} } busy_guard{busy_};
            const auto string = program_->source()->literal_string(static_cast<std::size_t>(literal));
            if (!string) {
                error = "literal pool source does not contain the admitted string literal: function=" +
                    std::to_string(function) + " literal=" + std::to_string(literal) +
                    " literalCount=" + std::to_string(program_->source()->literal_count());
                return {};
            }
            auto [slot, inserted] = words_.try_emplace(*id, 0);
            if (!inserted) return slot->second;
            struct Pending {
                decltype(words_)& words;
                LiteralKey id;
                bool committed = false;
                ~Pending(){if(!committed)words.erase(id);}
            } pending{words_,*id};
            auto origin = heap_->allocation_origin_scope(ComponentHeap::AllocationOrigin::LiteralPool);
            auto value = heap_->make_program_string(string_word_, *string, error);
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
