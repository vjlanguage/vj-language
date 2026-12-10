#include "vj/component_heap.hpp"
#include "vj/component_dynamic_cast.hpp"
#include "vj/value_construction.hpp"
#include <array>
#include "doctest/doctest.h"
#include "isolated_doctest.hpp"
#include <iostream>
#include <vector>

using namespace vj::engine::cpp;

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result; result.kind = kind; result.children.assign(children.begin(), children.end());
    if (kind == IR_TYPE_STRUCT)
        for (std::size_t i = 0; i < result.children.size(); ++i) result.field_names.emplace_back("field" + std::to_string(i));
    return result;
}
struct Capability final : NativeResource {
    std::uint32_t kind() const noexcept override { return static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase); }
};
struct Collision final : NativeResource {
    std::uint32_t kind() const noexcept override { return static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase); }
};
struct JsonCapability final : NativeResource {
    std::uint32_t kind() const noexcept override { return static_cast<std::uint32_t>(VJCompilerHostType::JsonObject); }
};

TEST_CASE("dynamic array casts validate and convert elements") {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_ANY), node(IR_TYPE_I64), node(IR_TYPE_NULL),
        node(IR_TYPE_NULLABLE, {1}), node(IR_TYPE_ARRAY, {0}), node(IR_TYPE_ARRAY, {1}),
        node(IR_TYPE_ARRAY, {3}), node(IR_TYPE_ARRAY, {4}), node(IR_TYPE_ARRAY, {5})},
        {0, 1, 2, 3, 4, 5, 6, 7, 8}, error);
    REQUIRE_MESSAGE(graph, error);
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 64, error);
    REQUIRE_MESSAGE(layouts, error);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    const auto word = [&](std::uint32_t id) { return *shapes->graph().identity(id); };
    ComponentHeap heap(shapes, 32, 128);
    const std::uint64_t one_words[]{1};
    const auto one = heap.make_any(word(0), word(1), one_words, error);
    const auto null = heap.make_any(word(0), word(2), component_null_words, error);
    REQUIRE_MESSAGE(one, error); REQUIRE_MESSAGE(null, error);
    auto make_array = [&](std::vector<std::uint64_t> values) {
        const auto count = values.size();
        return heap.make_array_owned(word(4), count, std::move(values), error);
    };
    const auto array = make_array({one->payload, null->payload});
    REQUIRE_MESSAGE(array, error);
    const std::uint64_t input[]{array->payload};
    std::vector<std::uint64_t> output;
    CHECK_FALSE(cast_dynamic_value(heap, 4, input, 5, output, error));
    error.clear();
    REQUIRE_MESSAGE(cast_dynamic_value(heap, 4, input, 6, output, error), error);
    const auto result = heap.array_view(6, {VJ_VALUE_HEAP_HANDLE, heap.arena_id(), output[0]}, error);
    REQUIRE_MESSAGE(result, error);
    const auto first = result->get(0), second = result->get(1);
    REQUIRE(first); REQUIRE(second);
    const auto optional = component_optional_layout(*shapes, 3, error);
    REQUIRE_MESSAGE(optional, error);
    CHECK((*first)[0] == optional->present);
    CHECK((*first)[optional->payload_offset] == 1);
    CHECK((*second)[0] == optional->absent);
    const auto inner = make_array({one->payload, one->payload});
    REQUIRE_MESSAGE(inner, error);
    const auto outer = heap.make_array_owned(word(7), 1, std::vector<std::uint64_t>{inner->payload}, error);
    REQUIRE_MESSAGE(outer, error);
    const std::uint64_t nested_input[]{outer->payload};
    REQUIRE_MESSAGE(cast_dynamic_value(heap, 7, nested_input, 8, output, error), error);
    const auto nested = heap.array_view(8, {VJ_VALUE_HEAP_HANDLE, heap.arena_id(), output[0]}, error);
    REQUIRE_MESSAGE(nested, error);
    const auto nested_element = nested->get(0);
    REQUIRE(nested_element);
    const auto integers = heap.array_view(5, {VJ_VALUE_HEAP_HANDLE, heap.arena_id(), (*nested_element)[0]}, error);
    REQUIRE_MESSAGE(integers, error);
    CHECK(integers->size() == 2);
    CHECK((*integers->get(1))[0] == 1);
}

TEST_CASE("dynamic object fields preserve values and participate in collection") {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_ANY), node(IR_TYPE_STRING)}, {0, 1}, error);
    REQUIRE_MESSAGE(graph, error);
    const auto object_shape = graph->ensure_dynamic_object(error);
    REQUIRE_MESSAGE(object_shape, error);
    CHECK(*object_shape == 2);
    CHECK(graph->ensure_dynamic_object(error) == object_shape);
    const auto encoded = CheckedTypeGraphCodec::encode(*graph, {}, error);
    REQUIRE_MESSAGE(encoded, error);
    auto decoded = CheckedTypeGraphCodec::decode(*encoded, {}, error);
    REQUIRE_MESSAGE(decoded, error);
    CHECK(decoded->nodes()[2].kind == IR_TYPE_DYNAMIC_OBJECT);
    auto layout = CheckedValueLayouts::build(std::move(*graph), 64, error);
    REQUIRE_MESSAGE(layout, error);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layout));
    const auto word = [&](std::uint32_t id) { return *shapes->graph().identity(id); };
    ComponentHeap heap(shapes, 16, 64);
    const auto object = heap.make_dynamic_object(word(2), error);
    const auto text = heap.make_string(word(1), "kept", error);
    REQUIRE(object); REQUIRE(text);
    const std::uint64_t text_words[]{text->payload};
    const auto value = heap.make_any(word(0), word(1), text_words, error);
    REQUIRE(value);
    REQUIRE(heap.set_dynamic_object_field(*object, "field", *value, error));
    REQUIRE(heap.set_dynamic_object_field(*object, "second", *value, error));
    const auto replacement_text = heap.make_string(word(1), "updated", error);
    REQUIRE(replacement_text);
    const std::uint64_t replacement_words[]{replacement_text->payload};
    const auto replacement = heap.make_any(word(0), word(1), replacement_words, error);
    REQUIRE(replacement);
    REQUIRE(heap.set_dynamic_object_field(*object, "field", *replacement, error));
    const auto fields = heap.dynamic_object_fields(*object, error);
    REQUIRE(fields);
    REQUIRE(fields->size() == 2);
    CHECK((*fields)[0].name == "field");
    CHECK((*fields)[1].name == "second");
    const RootSource root{nullptr, &*object, [](const void* context, RootSink sink, void* sink_context, std::string& detail) {
        return sink(sink_context, std::span(static_cast<const VjValue*>(context), 1), detail);
    }};
    REQUIRE(heap.collect(&root, error));
    const auto field = heap.dynamic_object_field(*object, "field", error);
    REQUIRE(field);
    CHECK(field->payload == replacement->payload);
    CHECK(heap.string(*text, error));
    REQUIRE(heap.remove_dynamic_object_field(*object, "field", error));
    REQUIRE(heap.collect(&root, error));
    CHECK_FALSE(heap.any_view(0, *replacement, error));
    CHECK_FALSE(heap.string(*replacement_text, error));
    REQUIRE(heap.remove_dynamic_object_field(*object, "second", error));
    REQUIRE(heap.collect(&root, error));
    CHECK_FALSE(heap.any_view(0, *value, error));
    CHECK_FALSE(heap.string(*text, error));
}

TEST_CASE("JSON dynamic fields retain and release their values") {
    std::string error;
    auto object = node(IR_TYPE_STRUCT, {2});
    object.name = "JsonObject";
    object.defining_module = "std.jsonValue";
    object.has_declaration_offset = true;
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_ANY), node(IR_TYPE_STRING),
        node(IR_TYPE_I64), object}, {0, 1, 3}, error);
    REQUIRE(graph);
    const ValueResourceShape binding[]{{3, VJCompilerHostType::JsonObject}};
    auto layout = CheckedValueLayouts::build(std::move(*graph), 64, error, binding);
    REQUIRE(layout);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layout));
    const auto word = [&](std::uint32_t id) { return *shapes->graph().identity(id); };
    ComponentNativePolicy policy{std::make_shared<int>(0),
        [](void*, std::uint32_t, const std::shared_ptr<NativeResource>& resource, std::string&) {
            return static_cast<bool>(std::dynamic_pointer_cast<JsonCapability>(resource));
        }};
    ComponentHeap heap(shapes, 16, 64, policy);
    const auto resource = heap.make_resource(word(3), std::make_shared<JsonCapability>(), error);
    const auto text = heap.make_string(word(1), "kept", error);
    REQUIRE(resource); REQUIRE(text);
    const std::uint64_t text_words[]{text->payload};
    const auto value = heap.make_any(word(0), word(1), text_words, error);
    REQUIRE(value);
    REQUIRE(heap.set_json_dynamic_field(*resource, "field", *value, error));
    const RootSource root{nullptr, &*resource, [](const void* context, RootSink sink, void* sink_context, std::string& detail) {
        return sink(sink_context, std::span(static_cast<const VjValue*>(context), 1), detail);
    }};
    REQUIRE(heap.collect(&root, error));
    REQUIRE(heap.json_dynamic_field(*resource, "field", error));
    CHECK(heap.string(*text, error));
    REQUIRE(heap.remove_json_dynamic_field(*resource, "field", error));
    REQUIRE(heap.collect(&root, error));
    CHECK_FALSE(heap.any_view(0, *value, error));
    CHECK_FALSE(heap.string(*text, error));
}

struct RetirementProbe final : NativeResource {
    std::shared_ptr<ComponentFrame> frame;
    bool* rejected;
    RetirementProbe(std::shared_ptr<ComponentFrame> frame,bool& rejected):frame(std::move(frame)),rejected(&rejected){}
    std::uint32_t kind() const noexcept override{return static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase);}
    ~RetirementProbe(){std::string error;const std::uint64_t changed[]{99};*rejected=!frame->publish(0,changed,error);}
};
TEST_CASE("Any box preserves dynamic shape and traces contained references") {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_ANY), node(IR_TYPE_STRING),
        node(IR_TYPE_I64), node(IR_TYPE_STRUCT, {1, 2})}, {0, 1, 2, 3}, error);
    REQUIRE(graph);
    auto layout = CheckedValueLayouts::build(std::move(*graph), 64, error);
    REQUIRE(layout);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layout));
    const auto word = [&](std::uint32_t id) { return *shapes->graph().identity(id); };
    ComponentHeap heap(shapes, 16, 64);
    const auto text = heap.make_string(word(1), "kept", error);
    REQUIRE(text);
    const std::uint64_t record[]{text->payload, 42};
    const auto boxed = heap.make_any(word(0), word(3), record, error);
    REQUIRE(boxed);
    const auto view = heap.any_view(0, *boxed, error);
    REQUIRE(view);
    CHECK(view->dynamic_type_word == word(3));
    REQUIRE(view->words.size() == 2);
    CHECK(view->words[0] == text->payload);
    CHECK(view->words[1] == 42);
    CHECK_FALSE(heap.make_any(word(0), word(3), std::span(record, 1), error));
    const std::uint64_t foreign[]{0, 42};
    CHECK_FALSE(heap.make_any(word(0), word(3), foreign, error));
    const RootSource root{nullptr, &*boxed, [](const void* context, RootSink sink, void* sink_context, std::string& detail) {
        return sink(sink_context, std::span(static_cast<const VjValue*>(context), 1), detail);
    }};
    REQUIRE(heap.collect(&root, error));
    const auto retained = heap.string(*text, error);
    REQUIRE(retained);
    CHECK(*retained == "kept");
    REQUIRE(heap.collect(nullptr, error));
    CHECK_FALSE(heap.any_view(0, *boxed, error));
    CHECK_FALSE(heap.string(*text, error));
}
TEST_CASE("interface boxes preserve concrete values, method entries, and GC edges") {
    std::string error;
    auto interface = node(IR_TYPE_PTR, {3});
    interface.metadata_kind = static_cast<std::uint8_t>(VJ_TYPE_INTERFACE + 1);
    interface.name = "Speaker";
    interface.defining_module = "tests/interfaces.vj";
    interface.has_declaration_offset = true;
    auto graph = CheckedTypeGraph::admit_owned({interface, node(IR_TYPE_STRUCT, {2}),
        node(IR_TYPE_STRING), node(IR_TYPE_VOID)}, {0, 1}, error);
    REQUIRE(graph);
    auto layout = CheckedValueLayouts::build(std::move(*graph), 64, error);
    REQUIRE(layout);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layout));
    const auto word = [&](std::uint32_t id) { return *shapes->graph().identity(id); };
    auto heap = std::make_shared<ComponentHeap>(shapes, 16, 64);
    auto references = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        heap->arena_id(), 17, heap,
        +[](void* context, const CheckedValueLayouts& owner, std::uint32_t shape,
            VjValue value, std::string& detail) {
            auto& value_heap = *static_cast<ComponentHeap*>(context);
            return value_heap.shapes().get() == &owner && value_heap.validate(shape, value, detail);
        }});
    REQUIRE(heap->bind_references(references, error));
    const auto text = heap->make_string(word(2), "speaker", error);
    REQUIRE(text);
    const std::uint64_t concrete[]{text->payload};
    const std::uint32_t methods[]{7, 11};
    const auto boxed = heap->make_interface(word(0), word(1), concrete, methods, error);
    REQUIRE(boxed);
    const auto view = heap->interface_view(0, *boxed, error);
    REQUIRE(view);
    CHECK(view->concrete_type_word == word(1));
    REQUIRE(view->words.size() == 1);
    CHECK(view->words[0] == text->payload);
    REQUIRE(view->methods.size() == 2);
    CHECK(view->methods[0] == 7);
    CHECK(view->methods[1] == 11);
    const RootSource root{nullptr, &*boxed, [](const void* context, RootSink sink,
        void* sink_context, std::string& detail) {
        return sink(sink_context, std::span(static_cast<const VjValue*>(context), 1), detail);
    }};
    REQUIRE(heap->collect(&root, error));
    REQUIRE(heap->string(*text, error) == "speaker");
    REQUIRE(heap->collect(nullptr, error));
    CHECK_FALSE(heap->interface_view(0, *boxed, error));
    CHECK_FALSE(heap->string(*text, error));
}
TEST_CASE("component heap arrays, roots, generations, and resources") {
    std::string error;
    auto resource = node(IR_TYPE_STRUCT, {3}); resource.name = "Database";
    resource.defining_module = "std.dbTypes"; resource.has_declaration_offset = true;
    // Recursive generic value/field shapes, not a JSON-specific heap selector.
    auto fixed = node(IR_TYPE_ARRAY, {3}); fixed.array_fixed_length = true; fixed.array_length = 2;
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_UNION, {1, 2, 3, 4, 5, 6, 7}),
        node(IR_TYPE_NULL), node(IR_TYPE_I1), node(IR_TYPE_I64), node(IR_TYPE_F64),
        node(IR_TYPE_STRING), node(IR_TYPE_ARRAY, {0}), node(IR_TYPE_ARRAY, {8}),
        node(IR_TYPE_STRUCT, {5, 0}), node(IR_TYPE_VOID), node(IR_TYPE_ARRAY, {9}),
        node(IR_TYPE_BYTES), resource, node(IR_TYPE_ARRAY, {12}), node(IR_TYPE_TASK, {3}),
        node(IR_TYPE_ARRAY, {14}), fixed}, {0, 10, 11, 13, 15, 16}, error); REQUIRE(graph);
    const ValueResourceShape binding[]{ {12, VJCompilerHostType::DbDatabase} };
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 128, error, binding); REQUIRE(layouts);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    const auto word = [&](std::uint32_t id) { return *shapes->graph().identity(id); };
    auto policy = ComponentNativePolicy{std::make_shared<int>(0),
        [](void*, std::uint32_t, const std::shared_ptr<NativeResource>& value, std::string& detail) {
            if (std::dynamic_pointer_cast<Capability>(value) || std::dynamic_pointer_cast<RetirementProbe>(value)) return true;
            detail = "controlled concrete resource mismatch"; return false;
        }};
    auto heap = std::make_shared<ComponentHeap>(shapes, 64, 4096, policy);
    auto foreign = std::make_shared<ComponentHeap>(shapes, 64, 4096, policy);
    REQUIRE(heap->arena_id() != foreign->arena_id());
    const auto text = *heap->make_string(word(5), "hello", error);
    REQUIRE(heap->string(text, error) == "hello");
    REQUIRE(!foreign->validate(5, text, error));
    REQUIRE(!heap->validate(11, text, error));
    REQUIRE(!heap->make_string(word(5), std::string_view("\xc0\xaf", 2), error));
    REQUIRE(!heap->make_string(word(5), std::string_view("\xed\xa0\x80", 3), error));
    REQUIRE(!heap->make_string(word(5), std::string_view("\xf4\x90\x80\x80", 4), error));
    REQUIRE(heap->make_string(word(5), "\xf0\x9f\x98\x80", error));
    {
        ComponentHeap transfer(shapes, 4, 4096);
        std::string input(256, 'a');
        const auto* backing = input.data();
        const auto moved = transfer.make_string_owned(word(5), std::move(input), error);
        REQUIRE(moved);
        const char* terminated=nullptr;
        const auto view = transfer.string(*moved, error,&terminated);
        REQUIRE(view);
        CHECK(view->data() == backing);
        CHECK(terminated == backing);
        CHECK(*view == std::string(256, 'a'));
        CHECK_FALSE(transfer.make_string_owned(word(5), std::string("\xc0\xaf", 2), error));
        CHECK_FALSE(transfer.make_string_owned(word(11), std::string("wrong type"), error));
        const auto middle = transfer.make_string_slice(
            word(5), *transfer.string_info(*moved, error), 17, 200, error);
        REQUIRE(middle);
        REQUIRE(transfer.string(*middle,error,&terminated));
        CHECK(terminated == nullptr);
        const auto tail=transfer.make_string_slice(word(5),*transfer.string_info(*moved,error),17,256,error);
        REQUIRE(tail);
        REQUIRE(transfer.string(*tail,error,&terminated));
        CHECK(terminated == backing+17);
        const auto lease = transfer.string_info(*middle, error)->share_data();
        REQUIRE(transfer.collect(nullptr, error));
        CHECK_FALSE(transfer.validate(5, *middle, error));
        CHECK(lease.get() == backing + 17);
        CHECK(std::string_view(lease.get(), 183) == std::string(183, 'a'));
    }
    const std::uint8_t arbitrary[]{0xff, 0, 0xc0};
    REQUIRE(heap->make_bytes(word(11), arbitrary, error));
    {
        ComponentHeap limited(shapes, 1, 4);
        REQUIRE(limited.available_entries(error) == 1);
        const auto kept = *limited.make_string(word(5), "kept", error);
        REQUIRE(limited.available_entries(error) == 0);
        REQUIRE(!limited.make_string(word(5), "over capacity", error));
        REQUIRE(limited.string(kept, error) == "kept");
        REQUIRE(limited.collect(nullptr, error));
        REQUIRE(limited.available_entries(error) == 1);
        const auto reused = *limited.make_string(word(5), "new generation", error);
        REQUIRE((reused.payload != kept.payload && !limited.validate(5, kept, error)));
        REQUIRE(limited.string(reused, error) == "new generation");
    }
    {
        ComponentHeap budget(shapes,4,4096);
        REQUIRE(budget.available_entries(error) == 4);
        REQUIRE((!budget.collection_due(error) && error.empty()));
        REQUIRE(budget.make_string(word(5),"one",error));REQUIRE(!budget.collection_due(error));
        REQUIRE(budget.make_string(word(5),"two",error));REQUIRE(budget.collection_due(error));
        REQUIRE(budget.available_entries(error) == 2);
        const VjValue unknown{VJ_VALUE_TASK_HANDLE,17,1};
        const RootSource invalid{nullptr,&unknown,[](const void* context,RootSink sink,void* sink_context,std::string& detail){
            return sink(sink_context,std::span(static_cast<const VjValue*>(context),1),detail);
        }};
        REQUIRE(!budget.collect(&invalid,error));REQUIRE(budget.collection_due(error));
        REQUIRE(budget.available_entries(error) == 2);
        REQUIRE(budget.collect(nullptr,error));REQUIRE(!budget.collection_due(error));
        REQUIRE(budget.make_string(word(5),"reuse",error));REQUIRE(!budget.collection_due(error));
        REQUIRE(!budget.make_string(word(11),"wrong type",error));REQUIRE(!budget.collection_due(error));
        const auto one=*budget.make_string(word(5),"live one",error),two=*budget.make_string(word(5),"live two",error),three=*budget.make_string(word(5),"live three",error);
        const VjValue live[]{one,two,three};
        const RootSource full{nullptr,&live,[](const void* context,RootSink sink,void* sink_context,std::string& detail){
            return sink(sink_context,std::span(*static_cast<const VjValue(*)[3]>(context)),detail);
        }};
        REQUIRE(budget.allocation_blocked(error));REQUIRE(budget.collect(&full,error));
        // The unrooted earlier "reuse" entry is freed; fill it and retain all four.
        const auto four=*budget.make_string(word(5),"live four",error);
        const VjValue all[]{one,two,three,four};
        const RootSource unchanged{nullptr,&all,[](const void* context,RootSink sink,void* sink_context,std::string& detail){
            return sink(sink_context,std::span(*static_cast<const VjValue(*)[4]>(context)),detail);
        }};
        REQUIRE(budget.collect(&unchanged,error));REQUIRE(budget.allocation_blocked(error));
        REQUIRE(budget.available_entries(error) == 0);
        for(unsigned check=0;check<10;++check)REQUIRE(!budget.collection_due(error));
        REQUIRE(!budget.make_string(word(5),"over capacity",error));REQUIRE(!budget.collection_due(error));
    }
    const std::uint64_t pair[]{41, 42};
    REQUIRE(heap->make_array(word(16), 2, pair, error));
    REQUIRE(!heap->make_array(word(16), 1, std::span(pair).first(1), error));
    const std::uint64_t elements[]{2, UINT64_MAX, 3, std::bit_cast<std::uint64_t>(-0.0), 4, text.payload, 0, UINT64_MAX};
    const auto array = *heap->make_array(word(6), 4, elements, error);
    REQUIRE(heap->array_count(array, error) == 4);
    REQUIRE((*heap->array_element(array, 0, error))[1] == UINT64_MAX);
    REQUIRE((*heap->array_element(array, 1, error))[1] == std::bit_cast<std::uint64_t>(-0.0));
    REQUIRE(!heap->array_element(array, 4, error));
    const auto checked_element = heap->array_element(6, array, 1, error);
    REQUIRE(checked_element);
    REQUIRE((*checked_element)[1] == std::bit_cast<std::uint64_t>(-0.0));
    REQUIRE(!heap->array_element(6, array, UINT64_MAX, error));
    REQUIRE(!heap->array_element(16, array, 0, error));
    {
        ComponentHeap prefixes(shapes, 64, 4096, policy);
        const std::uint64_t left[]{2, 41}, right[]{2, 42};
        const auto empty = prefixes.make_array(word(6), 0, {}, error);
        REQUIRE(empty);
        const auto first = prefixes.make_array_update(word(6), *empty, 0,
            left, true, error);
        REQUIRE(first);
        const auto borrowed = prefixes.array_element(*first, 0, error);
        REQUIRE(borrowed);
        const auto second = prefixes.make_array_update(word(6), *first, 1,
            *borrowed, true, error);
        REQUIRE(second);
        const auto branch = prefixes.make_array_update(word(6), *first, 1,
            right, true, error);
        REQUIRE(branch);
        REQUIRE(prefixes.array_words(*first, error)->size() == 2);
        REQUIRE((*prefixes.array_element(*second, 1, error))[1] == 41);
        REQUIRE((*prefixes.array_element(*branch, 1, error))[1] == 42);
        const auto shared = prefixes.update_shared_array(word(6), *first, 0, right, false, error);
        REQUIRE(shared);
        REQUIRE(shared->payload == first->payload);
        REQUIRE((*prefixes.array_element(*first, 0, error))[1] == 42);
        REQUIRE((*prefixes.array_element(*second, 0, error))[1] == 41);
        const auto extended_prefix = prefixes.make_array_extend(word(6), *first, *first, error);
        REQUIRE(extended_prefix);
        REQUIRE(prefixes.array_words(*extended_prefix, error)->size() == 4);
    }
    // Array extension must preserve immutable source chunks while handling a
    // partial source tail, a completed tail, and a multi-chunk extension.
    std::vector<std::uint64_t> extension_words;
    extension_words.reserve(130 * 2);
    for (std::uint64_t index = 0; index != 130; ++index) {
        extension_words.push_back(2);
        extension_words.push_back(index + 1000);
    }
    const auto extension = *heap->make_array(word(6), 130, extension_words, error);
    const auto extended = *heap->make_array_extend(word(6), array, extension, error);
    REQUIRE(heap->array_count(extended, error) == 134);
    REQUIRE((*heap->array_element(extended, 3, error))[1] == elements[7]);
    REQUIRE((*heap->array_element(extended, 4, error))[1] == 1000);
    REQUIRE((*heap->array_element(extended, 133, error))[1] == 1129);
    {
        const auto rows=heap->array_view(6,extended,error);
        REQUIRE(rows);
        REQUIRE(rows->size()==134);
        REQUIRE((*rows->get(63))[1]==1059);
        REQUIRE((*rows->get(64))[1]==1060);
        REQUIRE((*rows->get(133))[1]==1129);
        REQUIRE_FALSE(rows->get(134));
        REQUIRE_FALSE(heap->array_view(7,extended,error));
    }
    REQUIRE(heap->array_count(array, error) == 4);
    const std::uint64_t bad_bool[]{1, 2}, bad_tag[]{7, 0};
    REQUIRE(!heap->make_array(word(6), 1, bad_bool, error));
    REQUIRE(!heap->make_array(word(6), 1, bad_tag, error));
    REQUIRE(!heap->make_array(word(6), SIZE_MAX, {}, error));
    const auto units = *heap->make_array(word(10), 3, {}, error);
    REQUIRE((heap->array_count(units, error) == 3 && heap->array_element(units, 2, error)->empty()));
    const std::uint64_t fields[]{text.payload, 5, array.payload};
    const auto object = *heap->make_array(word(7), 1, fields, error);
    const std::uint64_t nested[]{6, object.payload};
    const auto outer = *heap->make_array(word(6), 1, nested, error);
    auto refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(), 17, heap,
        [](void* context, const CheckedValueLayouts& owner, std::uint32_t shape, VjValue value, std::string& detail) {
            auto& heap = *static_cast<ComponentHeap*>(context);
            return heap.shapes().get() == &owner && heap.validate(shape, value, detail);
        }});
    auto roots = std::make_shared<ConstructionRoots>(refs);
    const std::uint32_t frame_words[]{word(6)};
    std::shared_ptr<ComponentFrame> frame(ComponentFrame::create(ComponentFrameLayout::freeze(shapes, frame_words, 128, error), refs, error)); REQUIRE(frame);
    auto token = RegisteredComponentFrame::create(roots, frame, error); REQUIRE(token);
    auto pending = ValueConstruction::create(shapes, roots, word(6), error); REQUIRE(pending);
    const std::uint64_t outer_word[]{outer.payload}; REQUIRE(pending->write({}, outer_word, error));
    auto source = roots->root_source();
    REQUIRE(heap->collect(&source, error)); // Private construction retains transitive typed children.
    REQUIRE(heap->string(text, error) == "hello");
    REQUIRE((heap->array_count(array, error) == 4 && heap->array_count(object, error) == 1));
    REQUIRE(!heap->array_count(units, error));
    REQUIRE(pending->commit(*token, 0, error)); pending.reset();
    REQUIRE(heap->collect(&source, error));
    REQUIRE(heap->string(text, error));
    {
        auto frozen_roots=std::make_shared<ConstructionRoots>(refs);
        const std::uint32_t scalar_words[]{word(3)};
        std::shared_ptr<ComponentFrame> scalar_frame(ComponentFrame::create(ComponentFrameLayout::freeze(shapes,scalar_words,128,error),refs,error));REQUIRE(scalar_frame);
        auto scalar_token=RegisteredComponentFrame::create(frozen_roots,scalar_frame,error);REQUIRE(scalar_token);
        const std::uint64_t original[]{7};REQUIRE(scalar_frame->publish(0,original,error));
        bool mutation_rejected=false;
        REQUIRE(heap->make_resource(word(12),std::make_shared<RetirementProbe>(scalar_frame,mutation_rejected),error));
        auto lease=ConstructionRoots::freeze(frozen_roots,error);REQUIRE(lease);
        REQUIRE(!ConstructionRoots::freeze(frozen_roots,error));
        REQUIRE(!scalar_frame->publish(0,original,error));
        REQUIRE(!ValueConstruction::create(shapes,frozen_roots,word(3),error));
        auto frozen_source=lease->root_source();
        const auto all_source=roots->root_source();frozen_source.parent=&all_source;
        REQUIRE(heap->collect(&frozen_source,error));REQUIRE(mutation_rejected);
        lease.reset();REQUIRE(scalar_frame->publish(0,original,error));
        const auto kept=*heap->make_string(word(5),"kept after unknown root",error);
        const VjValue unknown[]{kept,{VJ_VALUE_FUNCTION_ID,heap->arena_id(),UINT64_MAX}};
        RootSource bad{nullptr,&unknown,[](const void* context,RootSink sink,void* sink_context,std::string& detail){
            return sink(sink_context,std::span(*static_cast<const VjValue(*)[2]>(context)),detail);
        }};
        lease=ConstructionRoots::freeze(frozen_roots,error);REQUIRE(lease);
        REQUIRE(!heap->collect(&bad,error));REQUIRE(heap->string(kept,error));
        lease.reset();REQUIRE(scalar_frame->publish(0,original,error));
    }
    const RootSource failed{&source, nullptr,
        [](const void*, RootSink, void*, std::string& detail) { detail = "injected enumeration rejection"; return false; }};
    REQUIRE((!heap->collect(&failed, error) && heap->string(text, error)));
    const RootSource exhausted{&source, nullptr,
        [](const void*, RootSink, void*, std::string&) -> bool { throw std::bad_alloc{}; }};
    REQUIRE((!heap->collect(&exhausted, error) && heap->array_count(array, error) == 4));
    const RootSource reentrant{&source, heap.get(),
        [](const void* context, RootSink, void*, std::string& detail) {
            auto& heap = *static_cast<ComponentHeap*>(const_cast<void*>(context));
            CHECK(!heap.collect(nullptr, detail));
            detail = "injected collection reentry rejected"; return false;
        }};
    REQUIRE((!heap->collect(&reentrant, error) && heap->string(text, error)));
    // A bad/foreign or unknown Task root aborts before sweeping valid entries.
    const std::array bad_roots{VjValue{VJ_VALUE_TASK_HANDLE, 17, 1}};
    const std::span<const VjValue> span(bad_roots);
    const RootSource bad_source{nullptr, &span, enumerate_root_span};
    REQUIRE((!heap->collect(&bad_source, error) && heap->string(text, error)));
    const std::uint64_t task_payload[]{1}; REQUIRE(!heap->make_array(word(15), 1, task_payload, error));
    REQUIRE(!heap->make_resource(word(12), std::make_shared<Collision>(), error));
    auto capability = std::make_shared<Capability>();
    std::weak_ptr<Capability> weak = capability;
    const auto native = *heap->make_resource(word(12), capability, error); capability.reset();
    auto borrow = heap->resource(native, word(12), error); REQUIRE(borrow);
    const std::uint64_t native_words[]{native.payload};
    const auto resources = *heap->make_array(word(13), 1, native_words, error);
    const std::array resource_roots{resources};
    const std::span<const VjValue> resource_span(resource_roots);
    const RootSource native_source{&source, &resource_span, enumerate_root_span};
    REQUIRE((heap->collect(&native_source, error) && !weak.expired()));
    token.reset(); frame.reset();
    REQUIRE(heap->collect(nullptr, error));
    REQUIRE((!heap->string(text, error) && !heap->validate(6, outer, error)));
    REQUIRE(!weak.expired()); borrow.reset(); REQUIRE(weak.expired());
    const auto fresh = *heap->make_string(word(5), "fresh", error);
    REQUIRE((!heap->validate(5, text, error) && heap->string(fresh, error) == "fresh"));
    bool wrong_thread = false;
    std::thread thread([&] { std::string detail; wrong_thread = !heap->make_string(word(5), "bad", detail); });
    thread.join(); REQUIRE(wrong_thread);
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "component heap");
}
