#pragma once

#include "vj/component_heap.hpp"
#include "vj/component_task_store.hpp"
#include "vj/component_environment_store.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include <algorithm>
#include <unordered_set>

namespace vj::engine::cpp {

// One mark worklist spans the managed domains. All validation and allocations
// precede either sweep. Registered roots must be frozen by the execution owner.
class ComponentCollector final {
public:
    static bool collect(ComponentHeap& heap, ComponentTaskStore* tasks,
        const RootSource* roots, std::string& error, ComponentEnvironmentStore* environments = nullptr) {
        error.clear();
        if (!heap.enter(error) || (tasks && !tasks->enter(error)) || (environments && !environments->enter(error))) return false;
        std::shared_ptr<const ComponentReferenceOwner> authority;
        if (tasks || environments) {
            authority = heap.references_.lock();
            if (!authority || (tasks && (authority.get() != tasks->references_.lock().get() ||
                tasks->shapes_.get() != heap.shapes_.get() || authority->task_arena != tasks->arena_id())) ||
                (environments && (authority.get() != environments->references_.lock().get() ||
                 environments->program_->shapes().get() != heap.shapes_.get()))) {
                error = "joint collection requires exact bound reference and shape owners"; return false;
            }
        }
        ComponentHeap::Busy heap_guard(heap.busy_);
        // The heap guard already blocks mutation in a standalone collection.
        bool unused_task_guard = false;
        ComponentTaskStore::Busy task_guard(tasks ? tasks->busy_ : unused_task_guard);
        bool unused_environment_guard = false;
        ComponentEnvironmentStore::Busy environment_guard(environments ? environments->busy_ : unused_environment_guard);
        auto& pending = heap.collection_pending_;
        pending.clear();
        if (!materialize_root_sources(roots, pending, error)) return false;
        const bool trace_roots = vj::runtime::startup_trace_process_enabled();
        const auto trace_root_metric = [&](const char* name, std::size_t value) {
            if (trace_roots) vj::runtime::startup_trace_process_metric(name, value);
        };
        trace_root_metric("cpp.component-gc.roots.pending", pending.size());
        auto& heap_marked = heap.collection_heap_marked_;
        heap_marked.assign(heap.slots_.size(), 0);
        std::vector<std::uint8_t> empty_task_marks;
        auto& task_marked = tasks ? tasks->collection_task_marked_ : empty_task_marks;
        task_marked.assign(tasks ? tasks->slots_.size() : 0, 0);
        std::vector<std::uint8_t> empty_cell_marks;
        auto& cell_marked = environments ? environments->collection_cell_marked_ : empty_cell_marks;
        cell_marked.assign(environments ? environments->cells_.size() : 0, 0);
        std::unordered_set<std::uint64_t> empty_closure_marks;
        auto& closure_marked = environments ? environments->collection_closure_marked_ : empty_closure_marks;
        closure_marked.clear();
        const auto append = [](void* context, std::span<const VjValue> values, std::string&) {
            auto& pending = *static_cast<std::vector<VjValue>*>(context);
            pending.insert(pending.end(), values.begin(), values.end()); return true;
        };
        while (!pending.empty()) {
            const auto value = pending.back(); pending.pop_back();
            if (value.tag == VJ_VALUE_FUNCTION_ID) {
                if (ComponentEnvironmentStore::is_closure(value.payload)) {
                    if (!environments) { error = "closure root requires its joint environment tracing owner"; return false; }
                    const auto* closure = environments->resolve_closure(value, error); if (!closure) return false;
                    if (!closure_marked.insert(value.payload).second) continue;
                    const auto& plan = environments->program_->closure_sites()[closure->site];
                    for(const auto& capture:plan.captures){
                        if(capture.shared){
                            const VjValue cell{VJ_VALUE_HEAP_HANDLE,environments->cell_arena_.id(),closure->words[capture.offset]};
                            if(!environments->validate_cell(cell,capture.type_word,error))return false;
                            pending.push_back(cell);
                        }else{
                            const auto words=std::span<const std::uint64_t>(closure->words).subspan(capture.offset,capture.words);
                            if(!walk_component_value(*heap.shapes_,capture.type_word-1,words,{},true,environments->traversal_,
                                [&](std::uint32_t,IRTypeKind kind,std::uint64_t payload){
                                    pending.push_back({kind==IR_TYPE_TASK?VJ_VALUE_TASK_HANDLE:kind==IR_TYPE_FUNCTION?VJ_VALUE_FUNCTION_ID:VJ_VALUE_HEAP_HANDLE,
                                        kind==IR_TYPE_TASK?authority->task_arena:authority->value_arena,payload});return true;
                                },error))return false;
                        }
                    }
                    continue;
                }
                if (value.auxiliary != heap.arena_id() || !heap.code_.context || !heap.code_.validate_leaf ||
                    !heap.code_.validate_leaf(heap.code_.context.get(), value, error)) {
                    if (error.empty()) error = "collection code root lacks its immutable admitted owner";
                    return false;
                }
                continue;
            }
            if (environments && value.tag == VJ_VALUE_HEAP_HANDLE && value.auxiliary == environments->cell_arena()) {
                const auto* cell = environments->resolve_cell(value, error); if (!cell) return false;
                const auto index = static_cast<std::uint32_t>(value.payload) - 1;
                if (cell_marked[index]) continue;
                cell_marked[index] = true;
                if(cell->initialized && !walk_component_value(*heap.shapes_,cell->type_word-1,cell->words(),{},true,environments->traversal_,
                    [&](std::uint32_t,IRTypeKind kind,std::uint64_t payload){
                        pending.push_back(kind==IR_TYPE_TASK?VjValue{VJ_VALUE_TASK_HANDLE,authority->task_arena,payload}:
                            kind==IR_TYPE_FUNCTION?VjValue{VJ_VALUE_FUNCTION_ID,authority->value_arena,payload}:heap.reference(payload));
                        return true;
                    },error))return false;
                continue;
            }
            if (value.tag == VJ_VALUE_TASK_HANDLE) {
                if (!tasks) { error = "collection Task root has no joint tracing owner"; return false; }
                const auto* entry = tasks->resolve(value, error); if (!entry) return false;
                const auto index = static_cast<std::uint32_t>(value.payload) - 1;
                if (task_marked[index]) continue;
                task_marked[index] = true;
                if (entry->state == ComponentTaskStore::State::Fulfilled) {
                    const auto source = entry->result->root_source();
                    if (!enumerate_root_sources(&source, append, &pending, error)) return false;
                }
                continue;
            }
            const auto* entry = heap.resolve(value, error); if (!entry) return false;
            const auto index = static_cast<std::uint32_t>(value.payload) - 1;
            if (heap_marked[index]) continue;
            heap_marked[index] = true;
            if (const auto* array = std::get_if<ComponentHeap::Array>(&entry->data)) {
                const auto element = heap.shapes_->graph().nodes()[entry->shape].children[0];
                const auto stride = heap.shapes_->layouts()[element].words;
                for (std::size_t i = 0; i < array->count; ++i)
                    if (!walk_component_value(*heap.shapes_, element,
                        [&]() {
                            const auto chunk = i / ComponentHeap::array_chunk_elements;
                            const auto local = i % ComponentHeap::array_chunk_elements;
                            return std::span<const std::uint64_t>(
                                (*array->chunks)[chunk]->words).subspan(local * stride, stride);
                        }(),
                        {}, true, heap.scratch_, [&](std::uint32_t child, IRTypeKind kind, std::uint64_t payload) {
                            if (!heap.validate_edge(child, kind, payload, error)) return false;
                            pending.push_back(kind == IR_TYPE_TASK
                                ? VjValue{VJ_VALUE_TASK_HANDLE, authority ? authority->task_arena : 0, payload}
                                : kind == IR_TYPE_FUNCTION
                                    ? VjValue{VJ_VALUE_FUNCTION_ID, heap.arena_id(), payload}
                                    : heap.reference(payload));
                            return true;
                        }, error)) return false;
            }
        }
        trace_root_metric("cpp.component-gc.roots.heap-marked",
            static_cast<std::size_t>(std::count(heap_marked.begin(), heap_marked.end(), true)));
        trace_root_metric("cpp.component-gc.roots.task-marked",
            static_cast<std::size_t>(std::count(task_marked.begin(), task_marked.end(), true)));
        trace_root_metric("cpp.component-gc.roots.environment-cells-marked",
            static_cast<std::size_t>(std::count(cell_marked.begin(), cell_marked.end(), true)));
        heap.free_.reserve(heap.slots_.size());
        if (tasks) tasks->free_.reserve(tasks->slots_.size());
        if (environments) environments->free_.reserve(environments->cells_.size());
        // No allocation or user execution after this boundary. Runtime owners
        // defer native destruction that would mutate/dispose registered frames.
        for (std::size_t i = 0; i < heap.slots_.size(); ++i) {
            auto& slot = heap.slots_[i];
            if (!slot.entry || heap_marked[i]) continue;
            slot.entry.reset();
            if (slot.generation != UINT32_MAX) { ++slot.generation; heap.free_.push_back(static_cast<std::uint32_t>(i)); }
        }
        if (tasks) for (std::size_t i = 0; i < tasks->slots_.size(); ++i) {
            auto& slot = tasks->slots_[i];
            if (!slot.entry || task_marked[i]) continue;
            slot.entry.reset();
            if (slot.generation != UINT32_MAX) { ++slot.generation; tasks->free_.push_back(static_cast<std::uint32_t>(i)); }
        }
        if (environments) {
            for (std::size_t i = 0; i < environments->cells_.size(); ++i) {
                auto& slot = environments->cells_[i];
                if (!slot.cell || cell_marked[i]) continue;
                slot.cell.reset();
                if (slot.generation != UINT32_MAX) { ++slot.generation; environments->free_.push_back(static_cast<std::uint32_t>(i)); }
            }
            for (auto i = environments->closures_.begin(); i != environments->closures_.end();) {
                if (!closure_marked.contains(i->first)) i = environments->closures_.erase(i); else ++i;
            }
            environments->debt_ = 0;
        }
        heap.allocation_debt_ = 0;
        if (tasks) tasks->allocation_debt_ = 0;
        return true;
    }
};

inline bool ComponentHeap::collect(const RootSource* roots, std::string& error) {
    return ComponentCollector::collect(*this, nullptr, roots, error);
}

} // namespace vj::engine::cpp
