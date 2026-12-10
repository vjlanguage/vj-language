#include "vj/component_frame.hpp"
#include "vj/value_store.hpp"
#include <array>
#include "doctest/doctest.h"
#include "isolated_doctest.hpp"
#include <iostream>

using namespace vj::engine::cpp;

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result;
    result.kind = kind;
    result.children.assign(children.begin(), children.end());
    if (kind == IR_TYPE_STRUCT) {
        for (std::size_t field = 0; field < result.children.size(); ++field) {
            result.field_names.push_back(std::pmr::string("field", result.field_names.get_allocator()));
            result.field_names.back() += std::to_string(field);
        }
    }
    return result;
}

static std::shared_ptr<const CheckedValueLayouts> layout_owner(std::vector<CheckedTypeNode> nodes) {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned(std::move(nodes), {0}, error);
    REQUIRE((graph && error.empty()));
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 4096, error);
    REQUIRE((layouts && error.empty()));
    return std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
}

struct HeapOwner {
    ValueStore values;
    std::size_t validations = 0;
    ComponentFrame* reentrant = nullptr;
    bool throw_validation = false;
    bool validate(IRTypeKind kind, VjValue value, std::string& error) {
        ++validations;
        if (throw_validation) throw std::bad_alloc{};
        if (reentrant) {
            const auto roots = reentrant->root_source();
            std::vector<VjValue> output;
            REQUIRE(!materialize_root_sources(&roots, output, error));
            error.clear();
        }
        REQUIRE(kind == IR_TYPE_STRING);
        return values.string_view(value, error).has_value();
    }
    static bool check(void* context, const CheckedValueLayouts& shapes, std::uint32_t shape, VjValue value, std::string& error) {
        return static_cast<HeapOwner*>(context)->validate(shapes.graph().nodes()[shape].kind, value, error);
    }
};

static std::unique_ptr<ComponentFrame> frame(std::shared_ptr<const CheckedValueLayouts> owner,
    std::span<const std::uint32_t> words, std::shared_ptr<const ComponentReferenceOwner> references) {
    std::string error;
    auto value = ComponentFrame::create(ComponentFrameLayout::freeze(std::move(owner), words, 4096, error),
        std::move(references), error);
    REQUIRE((value && error.empty()));
    return value;
}

static void collect(HeapOwner& heap, const RootSource& roots) {
    std::string error;
    std::vector<VjValue> reachable;
    REQUIRE(heap.values.trace_root_sources(&roots, reachable, error));
    REQUIRE(heap.values.prepare_collection(error));
    REQUIRE(heap.values.sweep_traced(reachable));
}

TEST_CASE("component frame publication transfer and root lifetime") {
    std::string error;
    auto owner = layout_owner({node(IR_TYPE_STRUCT, {1, 2}),
        node(IR_TYPE_UNION, {3, 4, 5, 6}), node(IR_TYPE_NULLABLE, {5}),
        node(IR_TYPE_NULL), node(IR_TYPE_I64), node(IR_TYPE_STRING),
        node(IR_TYPE_STRUCT, {4, 5})});
    const std::uint32_t layout_types[]{*owner->graph().identity(0),0,*owner->graph().identity(5)};
    auto admitted=ComponentFrameLayout::freeze(owner,layout_types,4096,error);REQUIRE(admitted);
    const auto& storage=admitted->storage();
    REQUIRE(storage.component_words==admitted->ranges().words);
    REQUIRE(storage.values==admitted->ranges().values.size());
    std::uint32_t expected_depth=0;
    for(const auto range:admitted->ranges().values)if(range.shape!=UINT32_MAX)
        expected_depth=std::max(expected_depth,owner->layouts()[range.shape].traversal_depth);
    REQUIRE(storage.traversal_words==2*std::size_t(expected_depth));
    REQUIRE(storage.flag_words==(2*storage.values+7)/8);
    REQUIRE(storage.total_words==std::max(std::size_t{1},2*storage.component_words+storage.flag_words+storage.traversal_words));
    const std::uint32_t holes[]{0,0};auto empty=ComponentFrameLayout::freeze(owner,holes,4096,error);REQUIRE(empty);
    REQUIRE((empty->storage().component_words==0&&empty->storage().values==2));
    REQUIRE((empty->storage().flag_words==1&&empty->storage().total_words==1));
    auto no_values=ComponentFrameLayout::freeze(owner,{},4096,error);REQUIRE(no_values);
    REQUIRE((no_values->storage().values==0&&no_values->storage().total_words==1));
    const std::uint32_t shared_values[]{0,2};
    auto bound=ComponentFrameLayout::freeze(owner,layout_types,4096,error,shared_values);REQUIRE(bound);
    REQUIRE((bound->binding_index(0)==0&&bound->binding_index(2)==1));
    REQUIRE((bound->binding_index(1)==UINT32_MAX&&bound->binding_index(3)==UINT32_MAX));
    REQUIRE(bound->storage().binding_words==2);
    REQUIRE(bound->storage().binding_offset==2*storage.component_words+storage.flag_words+storage.traversal_words);
    REQUIRE(bound->storage().total_words==bound->storage().binding_offset+2);
    const std::uint32_t duplicate_bindings[]{0,0},hole_binding[]{1},foreign_binding[]{3};
    REQUIRE(!ComponentFrameLayout::freeze(owner,layout_types,4096,error,duplicate_bindings));
    REQUIRE(!ComponentFrameLayout::freeze(owner,layout_types,4096,error,hole_binding));
    REQUIRE(!ComponentFrameLayout::freeze(owner,layout_types,4096,error,foreign_binding));
    REQUIRE(!ComponentFrameLayout::freeze(owner,layout_types,storage.component_words+1,error,shared_values));
    auto zero_owner=layout_owner({node(IR_TYPE_STRUCT)});
    const std::uint32_t zero_types[]{1,1},zero_bindings[]{0,1};
    auto zero_bound=ComponentFrameLayout::freeze(zero_owner,zero_types,2,error,zero_bindings);REQUIRE(zero_bound);
    REQUIRE((zero_bound->storage().component_words==0&&zero_bound->storage().binding_words==2));
    REQUIRE((zero_bound->binding_index(0)==0&&zero_bound->binding_index(1)==1));
    REQUIRE(!ComponentFrameLayout::freeze(zero_owner,zero_types,1,error,zero_bindings));
    auto heap_context = std::make_shared<HeapOwner>();
    auto& heap = *heap_context;
    auto references = std::make_shared<const ComponentReferenceOwner>(
        ComponentReferenceOwner{heap.values.arena_id(), 123, heap_context, HeapOwner::check});
    const auto first = *heap.values.make_string("first", error);
    const auto second = *heap.values.make_string("second", error);
    const auto dead = *heap.values.make_string("dead", error);
    const auto canonical_record = *owner->graph().identity(0);
    const std::uint32_t types[]{canonical_record, canonical_record, 0};
    auto current = frame(owner, types, references);
    auto roots = current->root_source();
    std::vector<VjValue> result;
    REQUIRE((materialize_root_sources(&roots, result, error) && result.empty()));
    const std::uint64_t a[]{3, 9223372036854775808ULL, first.payload, 1, second.payload};
    REQUIRE(current->publish(0, a, error));
    REQUIRE(current->read(0, error)[1] == 9223372036854775808ULL); // Full-width int preserved.
    REQUIRE((materialize_root_sources(&roots, result, error) && result.size() == 2));
    REQUIRE((result[0].payload == first.payload && result[1].payload == second.payload));
    collect(heap, roots);
    REQUIRE((heap.values.string_view(first, error) && heap.values.string_view(second, error)));
    REQUIRE(!heap.values.string_view(dead, error));
    REQUIRE(!current->publish(2, {}, error)); // An unused state hole cannot become a value.
    const std::uint64_t invalid_union[]{7, 0, 0, 0, 0};
    REQUIRE(!current->publish(0, invalid_union, error));
    REQUIRE(current->read(0, error)[2] == first.payload); // Failure preserves old public value.
    const std::uint64_t invalid_optional[]{0, 0, 0, 2, 0};
    REQUIRE(!current->publish(0, invalid_optional, error));
    const std::uint64_t inactive_garbage[]{0, 0, UINT64_MAX, 0, UINT64_MAX};
    REQUIRE(current->publish(1, inactive_garbage, error));
    REQUIRE((materialize_root_sources(&roots, result, error) && result.size() == 2));

    const ComponentTransfer swap[]{{0, 1}, {1, 0}};
    REQUIRE(current->transfer(*current, swap, error));
    REQUIRE((current->read(0, error)[0] == 0 && current->read(1, error)[2] == first.payload));
    const ComponentTransfer duplicate[]{{0, 1}, {0, 1}};
    REQUIRE(!current->transfer(*current, duplicate, error));
    REQUIRE(current->read(0, error)[0] == 0);
    auto child = frame(owner, types, references);
    const ComponentTransfer copy[]{{0, 1}};
    const auto validations = heap.validations;
    REQUIRE(child->transfer(*current, copy, error));
    REQUIRE(heap.validations == validations); // Noncollecting copy does not call validators.
    const ComponentTransfer uninitialized[]{{0, 1}};
    REQUIRE(!current->transfer(*child, uninitialized, error));
    auto child_roots = child->root_source();
    collect(heap, child_roots);
    REQUIRE((heap.values.string_view(first, error) && heap.values.string_view(second, error)));
    auto foreign_context = std::make_shared<HeapOwner>();
    auto foreign_references = std::make_shared<const ComponentReferenceOwner>(
        ComponentReferenceOwner{foreign_context->values.arena_id(), 123, foreign_context, HeapOwner::check});
    auto foreign_frame = frame(owner, types, foreign_references);
    REQUIRE(!foreign_frame->transfer(*child, copy, error));
    auto other_owner = layout_owner({node(IR_TYPE_STRUCT, {1, 2}),
        node(IR_TYPE_UNION, {3, 4, 5, 6}), node(IR_TYPE_NULLABLE, {5}),
        node(IR_TYPE_NULL), node(IR_TYPE_I64), node(IR_TYPE_STRING),
        node(IR_TYPE_STRUCT, {4, 5})});
    auto other = frame(other_owner, types, references);
    const ComponentTransfer from_child[]{{0, 0}};
    REQUIRE(!other->transfer(*child, from_child, error)); // Equal bytes do not share an owner.
    owner.reset(); // Both accepted frames retain their exact layout owner.
    current.reset(); // This frame is retired before collecting only the child.
    collect(heap, child_roots);
    heap.reentrant = child.get();
    REQUIRE(child->publish(0, a, error));
    heap.reentrant = nullptr;
    heap.throw_validation = true;
    try { (void)child->publish(0, a, error); REQUIRE(false); }
    catch (const std::bad_alloc&) {}
    heap.throw_validation = false;
    REQUIRE(child->read(0, error)[2] == first.payload);
    REQUIRE(child->publish(0, inactive_garbage, error)); // Guard reset after exception.
    collect(heap, child_roots);
    REQUIRE((!heap.values.string_view(first, error) && !heap.values.string_view(second, error)));

    {
        auto scalar = layout_owner({node(IR_TYPE_I1), node(IR_TYPE_VOID)});
        const std::uint32_t words[]{*scalar->graph().identity(0), *scalar->graph().identity(1)};
        auto booleans = frame(scalar, words, references);
        const std::uint64_t bad[]{2}, good[]{1};
        REQUIRE(!booleans->publish(0, bad, error));
        REQUIRE(booleans->publish(0, good, error));
        REQUIRE(booleans->publish(1, {}, error));
        bool rejected = false;
        std::thread worker([&] {
            std::string detail;
            rejected = !booleans->publish(0, good, detail);
        });
        worker.join();
        REQUIRE((rejected && booleans->read(0, error)[0] == 1));
    }
    {
        auto enumeration = node(IR_TYPE_STRUCT, {1, 2});
        enumeration.is_variant = true; enumeration.variant_tags = {-7, 9};
        auto enums = layout_owner({enumeration, node(IR_TYPE_VOID), node(IR_TYPE_STRING)});
        const std::uint32_t words[]{*enums->graph().identity(0)};
        auto value = frame(enums, words, references);
        const std::uint64_t unit[]{std::bit_cast<std::uint64_t>(std::int64_t{-7}), UINT64_MAX};
        REQUIRE(value->publish(0, unit, error));
        auto source = value->root_source();
        REQUIRE((materialize_root_sources(&source, result, error) && result.empty()));
        const std::uint64_t wrong[]{8, 0};
        REQUIRE(!value->publish(0, wrong, error));
    }
    {
        struct Authority {
            std::uint64_t function;
            std::uint64_t task;
            static bool check(void* context, const CheckedValueLayouts& shapes, std::uint32_t shape, VjValue value, std::string& error) {
                auto& owner = *static_cast<Authority*>(context);
                const auto kind = shapes.graph().nodes()[shape].kind;
                const auto& node = shapes.graph().nodes()[shape];
                const bool signature = !node.children.empty() &&
                    shapes.graph().nodes()[node.children[0]].kind == IR_TYPE_VOID;
                const bool valid = signature && (kind == IR_TYPE_FUNCTION
                    ? value.tag == VJ_VALUE_FUNCTION_ID && value.payload == owner.function
                    : kind == IR_TYPE_TASK && value.tag == VJ_VALUE_TASK_HANDLE && value.payload == owner.task);
                if (!valid) error = "reference is outside this callable/Task catalogue";
                return valid;
            }
        };
        auto layouts = layout_owner({node(IR_TYPE_FUNCTION, {1}),
            node(IR_TYPE_VOID), node(IR_TYPE_TASK, {1}), node(IR_TYPE_FUNCTION, {4}),
            node(IR_TYPE_I1)});
        const std::uint32_t words[]{*layouts->graph().identity(0), *layouts->graph().identity(2)};
        auto a_context = std::make_shared<Authority>(Authority{42, 77});
        auto b_context = std::make_shared<Authority>(Authority{43, 78});
        const std::weak_ptr<Authority> pinned = a_context;
        auto a_owner = std::make_shared<const ComponentReferenceOwner>(
            ComponentReferenceOwner{7, 8, a_context, Authority::check});
        auto b_owner = std::make_shared<const ComponentReferenceOwner>(
            ComponentReferenceOwner{7, 8, b_context, Authority::check}); // Same arena numbers.
        auto source = ComponentFrame::create(ComponentFrameLayout::freeze(layouts, words, 64, error), a_owner, error);
        auto same = ComponentFrame::create(ComponentFrameLayout::freeze(layouts, words, 64, error), a_owner, error);
        auto different = ComponentFrame::create(ComponentFrameLayout::freeze(layouts, words, 64, error), b_owner, error);
        REQUIRE((source && same && different));
        const std::uint64_t function[]{42}, task[]{77};
        REQUIRE((source->publish(0, function, error) && source->publish(1, task, error)));
        const std::uint32_t wrong_signature[]{*layouts->graph().identity(3)};
        auto typed = ComponentFrame::create(ComponentFrameLayout::freeze(layouts, wrong_signature, 64, error), a_owner, error);
        REQUIRE((typed && !typed->publish(0, function, error))); // Same callable payload, wrong checked result shape.
        REQUIRE(!different->publish(0, function, error));
        const ComponentTransfer both[]{{0, 0}, {1, 1}};
        REQUIRE(same->transfer(*source, both, error));
        REQUIRE(!different->transfer(*source, both, error));
        auto roots = same->root_source();
        REQUIRE((materialize_root_sources(&roots, result, error) && result.size() == 2));
        REQUIRE((result[0].tag == VJ_VALUE_FUNCTION_ID && result[0].auxiliary == 7));
        REQUIRE((result[1].tag == VJ_VALUE_TASK_HANDLE && result[1].auxiliary == 8));
        a_context.reset(); a_owner.reset();
        REQUIRE(!pinned.expired());
        source.reset(); same.reset(); typed.reset();
        REQUIRE(pinned.expired()); // Frame authority retained and released its context.
    }
    {
        std::vector<CheckedTypeNode> nodes;
        for (std::uint32_t index = 0; index < 512; ++index)
            nodes.push_back(node(IR_TYPE_STRUCT, {index + 1}));
        nodes.push_back(node(IR_TYPE_STRING));
        auto deep = layout_owner(std::move(nodes));
        const std::uint32_t words[]{*deep->graph().identity(0)};
        auto value = frame(deep, words, references);
        const auto text = *heap.values.make_string("deep reference", error);
        const std::uint64_t payload[]{text.payload};
        REQUIRE(value->publish(0, payload, error));
        auto source = value->root_source();
        collect(heap, source);
        REQUIRE(heap.values.string_view(text, error));
        REQUIRE((materialize_root_sources(&source, result, error) && result.size() == 1));
    }
    {
        auto zero = layout_owner({node(IR_TYPE_VOID), node(IR_TYPE_NULL)});
        auto empty = frame(zero, {}, references);
        auto source = empty->root_source();
        REQUIRE((materialize_root_sources(&source, result, error) && result.empty()));
        const std::uint32_t words[]{*zero->graph().identity(0), *zero->graph().identity(1)};
        auto units = frame(zero, words, references);
        REQUIRE((units->publish(0, {}, error) && units->publish(1, component_null_words, error)));
        REQUIRE(units->read(1, error)[0] == component_null_words[0]);
        REQUIRE(units->publish(1, component_undefined_words, error));
        REQUIRE(units->read(1, error)[0] == component_undefined_words[0]);
        const std::uint64_t malformed[]{2};
        REQUIRE(!units->publish(1, malformed, error));
        auto units_source = units->root_source();
        REQUIRE((materialize_root_sources(&units_source, result, error) && result.empty()));
        const ComponentTransfer swap[]{{0, 1}};
        REQUIRE(!units->transfer(*units, swap, error));
    }
    {
        auto duplicates = layout_owner({node(IR_TYPE_I64), node(IR_TYPE_I64)});
        const std::uint32_t noncanonical[]{2}, outside[]{UINT32_MAX};
        REQUIRE(!duplicates->frame_from_type_words(noncanonical, 64, error));
        REQUIRE(!duplicates->frame_from_type_words(outside, 64, error));
    }
    std::cout << "component frame publication, parallel transfer and actual GC gates passed\n";
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "component frame");
}
