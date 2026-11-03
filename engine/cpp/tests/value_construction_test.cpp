#include "vj/value_construction.hpp"
#include "vj/value_store.hpp"
#include <array>
#include <cassert>
#include <iostream>

using namespace vj::engine::cpp;

template <typename Target>
concept ConstructionCommitTarget = requires(ValueConstruction& value, Target& target, std::string& error) {
    value.commit(target, 0, error);
};
static_assert(!ConstructionCommitTarget<ComponentFrame>);
static_assert(ConstructionCommitTarget<RegisteredComponentFrame>);

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result; result.kind = kind; result.children.assign(children.begin(), children.end());
    if (kind == IR_TYPE_STRUCT)
        for (std::size_t i = 0; i < result.children.size(); ++i) result.field_names.push_back("field" + std::to_string(i));
    return result;
}
struct Heap {
    ValueStore values;
    std::size_t validations = 0;
    bool fail = false;
    static bool validate(void* context, const CheckedValueLayouts& shapes,
        std::uint32_t shape, VjValue value, std::string& error) {
        auto& heap = *static_cast<Heap*>(context);
        ++heap.validations;
        if (heap.fail) throw std::bad_alloc{};
        assert(shapes.graph().nodes()[shape].kind == IR_TYPE_STRING);
        return heap.values.string_view(value, error).has_value();
    }
};
static void collect(Heap& heap, ConstructionRoots& roots) {
    std::string error;
    const auto source = roots.root_source();
    std::vector<VjValue> reachable;
    assert(heap.values.trace_root_sources(&source, reachable, error));
    assert(heap.values.prepare_collection(error));
    assert(heap.values.sweep_traced(reachable));
}

int main() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_STRUCT, {1, 2, 3}),
        node(IR_TYPE_STRING), node(IR_TYPE_UNION, {4, 5, 6}), node(IR_TYPE_NULLABLE, {1}),
        node(IR_TYPE_NULL), node(IR_TYPE_I1), node(IR_TYPE_STRUCT, {7, 1}), node(IR_TYPE_I64)}, {0}, error);
    assert(graph);
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 4096, error); assert(layouts);
    auto owner = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    auto heap = std::make_shared<Heap>();
    auto refs = std::make_shared<const ComponentReferenceOwner>(
        ComponentReferenceOwner{heap->values.arena_id(), 17, heap, Heap::validate});
    const auto word = [&](std::uint32_t node) { return *owner->graph().identity(node); };
    const std::uint32_t frame_types[]{word(0)};
    std::shared_ptr<ComponentFrame> frame(ComponentFrame::create(ComponentFrameLayout::freeze(owner, frame_types, 4096, error), refs, error)); assert(frame);
    auto roots = std::make_shared<ConstructionRoots>(refs);
    auto registered = RegisteredComponentFrame::create(roots, frame, error); assert(registered);
    const auto make = [&](std::uint32_t type) {
        auto value = ValueConstruction::create(owner, roots, word(type), error); assert(value); return value;
    };
    const std::uint32_t first_path[]{0}, variant_path[]{1}, nested_path[]{1, 2};
    const std::uint32_t optional_path[]{2}, optional_payload[]{2, 0};
    const std::uint32_t child_number[]{0}, child_text[]{1};
    const auto old = *heap->values.make_string("old public", error);
    const std::uint64_t old_value[]{old.payload, 0, UINT64_MAX, UINT64_MAX, 0, UINT64_MAX};
    assert(frame->publish(0, old_value, error));
    {
        auto parent = make(0);
        auto child = make(6);
        collect(*heap, *roots); // Unwritten words and absent selections are not roots.
        assert(heap->values.string_view(old, error));
        assert(!parent->commit(*registered, 0, error));
        assert(frame->read(0, error)[0] == old.payload);
        const auto first = *heap->values.make_string("new first", error);
        const std::uint64_t first_word[]{first.payload};
        assert(parent->write(first_path, first_word, error));
        assert(!parent->write(first_path, first_word, error)); // Write-once ranges.
        assert(!parent->adopt(nested_path, *child, error)); // No selected alternative yet.
        assert(!parent->select(variant_path, 9, error));
        assert(parent->select(variant_path, 2, error));
        const auto nested = *heap->values.make_string("nested", error);
        const std::uint64_t nested_word[]{nested.payload};
        assert(child->write(child_text, nested_word, error));
        assert(!parent->adopt(nested_path, *child, error)); // Child still lacks its integer.
        collect(*heap, *roots);
        assert(heap->values.string_view(first, error) && heap->values.string_view(nested, error));
        const std::uint64_t number[]{UINT64_MAX};
        assert(child->write(child_number, number, error));
        const auto validations = heap->validations;
        assert(parent->adopt(nested_path, *child, error));
        assert(heap->validations == validations + 1); // Validate the active reference before transfer.
        assert(!child->write(child_text, nested_word, error));
        child.reset();
        collect(*heap, *roots);
        assert(heap->values.string_view(nested, error)); // Parent now owns the only temporary root.
        assert(!parent->select(variant_path, 0, error)); // Selected branches cannot change.
        assert(parent->select(optional_path, 1, error));
        const auto optional = *heap->values.make_string("optional", error);
        const std::uint64_t optional_word[]{optional.payload};
        heap->fail = true;
        try { (void)parent->write(optional_payload, optional_word, error); assert(false); }
        catch (const std::bad_alloc&) {}
        heap->fail = false;
        assert(parent->write(optional_payload, optional_word, error));
        heap->fail = true;
        try { (void)parent->commit(*registered, 0, error); assert(false); }
        catch (const std::bad_alloc&) {}
        heap->fail = false;
        assert(frame->read(0, error)[0] == old.payload); // Failed validation cannot publish a partial result.
        const auto before_commit = heap->validations;
        assert(parent->commit(*registered, 0, error));
        assert(heap->validations == before_commit + 3); // Only three active String references, not inactive words.
        assert(!parent->commit(*registered, 0, error));
        collect(*heap, *roots);
        assert(!heap->values.string_view(old, error));
        assert(heap->values.string_view(first, error) && heap->values.string_view(nested, error) &&
            heap->values.string_view(optional, error));
        const auto published = frame->read(0, error);
        assert(published[2] == UINT64_MAX && published[3] == nested.payload);
    }
    {
        auto parent = make(0);
        auto child = make(6);
        const auto text = *heap->values.make_string("rollback child", error);
        const std::uint64_t payload[]{text.payload}, number[]{7};
        assert(parent->select(variant_path, 2, error));
        assert(child->write(child_text, payload, error) && child->write(child_number, number, error));
        assert(parent->adopt(nested_path, *child, error));
        assert(parent->abort(error));
        assert(!parent->abort(error));
        collect(*heap, *roots);
        assert(!heap->values.string_view(text, error)); // Aborted parent does not recursively free shared values.
        assert(frame->read(0, error)[2] == UINT64_MAX); // Previous public record survives.
    }
    {
        auto a = make(1), b = make(1), c = make(1);
        const auto first = *heap->values.make_string("a", error);
        const auto middle = *heap->values.make_string("b", error);
        const auto last = *heap->values.make_string("c", error);
        const std::uint64_t x[]{first.payload}, y[]{middle.payload}, z[]{last.payload};
        assert(a->write({}, x, error) && b->write({}, y, error) && c->write({}, z, error));
        b.reset(); // Detach a middle registration without a LIFO restriction.
        collect(*heap, *roots);
        assert(heap->values.string_view(first, error) && heap->values.string_view(last, error));
        assert(!heap->values.string_view(middle, error));
        const auto source = roots->root_source();
        std::vector<VjValue> output;
        auto throwing = [](void*, std::span<const VjValue>, std::string&) -> bool { throw std::bad_alloc{}; };
        try { (void)enumerate_root_sources(&source, throwing, nullptr, error); assert(false); }
        catch (const std::bad_alloc&) {}
        assert(a->abort(error)); // Enumeration guards reset after exceptions.
        collect(*heap, *roots);
        assert(!heap->values.string_view(first, error) && heap->values.string_view(last, error));
        assert(!a->write({}, x, error));
    }
    {
        auto value = make(3);
        const std::uint32_t inactive[]{0};
        assert(value->select({}, 0, error));
        const std::uint64_t bad[]{UINT64_MAX};
        assert(!value->write(inactive, bad, error));
        assert(value->abort(error));
        auto boolean = make(5);
        const std::uint64_t wrong[]{2}, valid[]{1};
        assert(!boolean->write({}, wrong, error));
        assert(boolean->write({}, valid, error));
        bool rejected = false;
        std::thread worker([&] { std::string detail; rejected = !boolean->abort(detail); });
        worker.join(); assert(rejected);
    }
    {
        auto child = make(1);
        auto other_roots = std::make_shared<ConstructionRoots>(refs);
        auto parent = ValueConstruction::create(owner, other_roots, word(0), error); assert(parent);
        const auto text = *heap->values.make_string("cross registry", error);
        const std::uint64_t payload[]{text.payload}; assert(child->write({}, payload, error));
        assert(!parent->adopt(first_path, *child, error));
        assert(child->abort(error) && parent->abort(error));
        std::shared_ptr<ComponentFrame> other_frame(ComponentFrame::create(ComponentFrameLayout::freeze(owner, frame_types, 4096, error), refs, error));
        assert(!RegisteredComponentFrame::create(other_roots, frame, error)); // One active registration per frame.
        auto other_registration = RegisteredComponentFrame::create(other_roots, other_frame, error);
        assert(other_registration);
        auto ready = make(0);
        assert(ready->write({}, frame->read(0, error), error));
        assert(!ready->commit(*other_registration, 0, error));
        assert(error.find("collection owner") != std::string::npos);
        assert(ready->abort(error));
    }
    {
        auto unfinished = make(0);
        assert(!unfinished->seal(error));
        assert(unfinished->abort(error));
        auto construction = make(0);
        assert(construction->write({}, frame->read(0, error), error));
        auto owned = construction->seal(error); assert(owned);
        assert(!construction->abort(error));
        assert(owned->belongs_to(*owner, *refs, word(0)));
        const ComponentReferenceOwner foreign{refs->value_arena, refs->task_arena, heap, Heap::validate};
        assert(!owned->belongs_to(*owner, foreign, word(0)));
        registered.reset(); // Only the graph node below retains the record's references.
        frame.reset();
        auto source = owned->root_source();
        const auto other = roots->root_source(); source.parent = &other;
        std::vector<VjValue> reachable;
        assert(heap->values.trace_root_sources(&source, reachable, error));
        assert(reachable.size() == 3);
        assert(heap->values.prepare_collection(error) && heap->values.sweep_traced(reachable));
        assert(owned->borrow([&](auto words, auto&) {
            assert(words.size() == 6 && words[2] == UINT64_MAX);
            std::string detail;
            assert(!owned->borrow([](auto, auto&) { return true; }, detail));
            return true;
        }, error));
        auto throwing = [](void*, std::span<const VjValue>, std::string&) -> bool { throw std::bad_alloc{}; };
        try { (void)enumerate_root_sources(&source, throwing, nullptr, error); assert(false); }
        catch (const std::bad_alloc&) {}
        assert(owned->borrow([](auto, auto&) { return true; }, error));
        bool denied = false;
        std::thread worker([&] { std::string detail; denied = !owned->borrow([](auto, auto&) { return true; }, detail); });
        worker.join(); assert(denied);
        // Merely holding owned storage does not turn it into an unconditional root.
        collect(*heap, *roots);
        assert(!owned->borrow([](auto, auto&) { return true; }, error));
        construction.reset(); unfinished.reset(); roots.reset(); refs.reset();
        assert(!owned->borrow([](auto, auto&) { return true; }, error));
    }
    {
        auto scalar_graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_NULL)}, {0}, error); assert(scalar_graph);
        auto scalar_layout = CheckedValueLayouts::build(std::move(*scalar_graph), 4096, error); assert(scalar_layout);
        auto scalar_owner = std::make_shared<const CheckedValueLayouts>(std::move(*scalar_layout));
        auto scalar_refs = std::make_shared<const ComponentReferenceOwner>(
            ComponentReferenceOwner{heap->values.arena_id(), 17, heap, Heap::validate});
        auto scalar_roots = std::make_shared<ConstructionRoots>(scalar_refs);
        auto value = ValueConstruction::create(scalar_owner, scalar_roots, *scalar_owner->graph().identity(0), error);
        assert(value);
        auto owned = value->seal(error); assert(owned);
        assert(owned->borrow([](auto words, auto&) { return words.empty(); }, error));
        value.reset(); scalar_roots.reset(); scalar_refs.reset();
        assert(!owned->borrow([](auto, auto&) { return true; }, error));
    }
    std::cout << "construction, sealed graph values, rollback and collection gates passed\n";
}
