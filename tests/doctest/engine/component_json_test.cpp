#ifdef NDEBUG
#undef NDEBUG
#endif

#include "vj/component_json.hpp"
#include "vj/component_json_object.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/json_value_host.hpp"
#include "doctest/doctest.h"
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace vj::engine::cpp;
namespace { thread_local int allocation_failure = -1; }
void* operator new(std::size_t size) {
    if (allocation_failure >= 0 && allocation_failure-- == 0) { allocation_failure = -1; throw std::bad_alloc{}; }
    if (void* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc{};
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result; result.kind = kind; result.children.assign(children.begin(), children.end()); return result;
}

TEST_CASE("Component JSON object resources retain nested serialization depth") {
    ComponentJsonObjectResource resource(static_cast<std::uint32_t>(VJCompilerHostType::JsonObject));
    CHECK(resource.nesting_depth() == 1);
    REQUIRE(resource.set("child", "{}"));
    CHECK(resource.nesting_depth() == 2);

    std::string nested(510, '[');
    nested += '0';
    nested.append(510, ']');
    REQUIRE(resource.set("deep", std::move(nested)));
    CHECK(resource.nesting_depth() == 511);

    REQUIRE(resource.set("deep", "0"));
    CHECK(resource.nesting_depth() == 2);
}

TEST_CASE("Component JSON validates types and preserves encoded values") {
    std::string error;
    auto value = node(IR_TYPE_STRUCT, {5, 4, 1, 3, 2, 8, 7});
    value.name = "JsonValue"; value.defining_module = "std/jsonValue.vj";
    value.has_declaration_offset = true; value.declaration_offset = 7; value.is_variant = true;
    value.field_names = {"String", "Float", "Null", "Integer", "Bool", "Object", "Array"};
    value.variant_tags = {77, -2, 31, 5, 9, 16, 23};
    auto field = node(IR_TYPE_STRUCT, {0, 5}); field.field_names = {"value", "key"};
    field.name = "JsonField"; field.defining_module = value.defining_module;
    field.has_declaration_offset = true; field.declaration_offset = 8;
    auto dynamic_error = node(IR_TYPE_STRUCT, {3, 5, 0});
    dynamic_error.name = "DynamicError"; dynamic_error.field_names = {"status", "stack", "headers"};
    auto graph = CheckedTypeGraph::admit_owned({value, node(IR_TYPE_VOID), node(IR_TYPE_I1),
        node(IR_TYPE_I64), node(IR_TYPE_F64), node(IR_TYPE_STRING), field,
        node(IR_TYPE_ARRAY, {0}), node(IR_TYPE_ARRAY, {6}), node(IR_TYPE_ARRAY, {5}),
        dynamic_error, node(IR_TYPE_ANY)}, {0}, error); REQUIRE_UNARY(graph);
    const auto value_word = *graph->identity(0), field_word = *graph->identity(6);
    const auto json_field_array_word = *graph->identity(8), dynamic_error_word = *graph->identity(10);
    const auto any_word = *graph->identity(11), string_word = *graph->identity(5);
    ValueStore old_values;
    auto old_layouts = CheckedAggregateLayouts::bind(*graph, old_values, error); REQUIRE_UNARY(old_layouts);
    auto old_codec = JsonValueHost::bind_checked(0, 6, *graph, *old_layouts, old_values, error); REQUIRE_UNARY(old_codec);
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 128, error); REQUIRE_UNARY(layouts);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    auto heap = std::make_shared<ComponentHeap>(shapes, 100000, 1000000);
    auto refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(), 17, heap,
        [](void* context, const CheckedValueLayouts& shapes, std::uint32_t shape, VjValue reference, std::string& detail) {
            auto& heap = *static_cast<ComponentHeap*>(context);
            return heap.shapes().get() == &shapes && heap.validate(shape, reference, detail);
        }});
    auto roots = std::make_shared<ConstructionRoots>(refs);
    const std::uint32_t words[]{value_word, value_word};
    std::shared_ptr<ComponentFrame> frame(ComponentFrame::create(ComponentFrameLayout::freeze(shapes, words, 128, error), refs, error)); REQUIRE_UNARY(frame);
    auto token = RegisteredComponentFrame::create(roots, frame, error); REQUIRE_UNARY(token);
    auto codec = ComponentJson::bind(heap, refs, value_word, field_word, error); REQUIRE_UNARY(codec);
    auto dynamic_codec = ComponentJson::bind_dynamic(heap, refs, value_word, field_word, error); REQUIRE_UNARY(dynamic_codec);
    REQUIRE_UNARY(!ComponentJson::bind(heap, refs, 0, field_word, error));
    REQUIRE_UNARY(!ComponentJson::bind(heap, refs, value_word, value_word, error));
    const auto message = heap->make_string(string_word, "typed error stack: primary", error); REQUIRE_UNARY(message);
    const auto header = heap->make_string(string_word, "X-Error-Metadata", error); REQUIRE_UNARY(header);
    const auto string_case = static_cast<std::size_t>(std::find(value.field_names.begin(), value.field_names.end(), "String") - value.field_names.begin());
    const auto object_case = static_cast<std::size_t>(std::find(value.field_names.begin(), value.field_names.end(), "Object") - value.field_names.begin());
    std::vector<std::uint64_t> field_words(shapes->layouts()[6].words);
    const auto& field_layout = shapes->layouts()[6];
    const auto field_key = static_cast<std::size_t>(std::find(field.field_names.begin(), field.field_names.end(), "key") - field.field_names.begin());
    const auto field_value = static_cast<std::size_t>(std::find(field.field_names.begin(), field.field_names.end(), "value") - field.field_names.begin());
    field_words[field_layout.child_offsets[field_key]] = header->payload;
    field_words[field_layout.child_offsets[field_value] + shapes->layouts()[0].child_offsets[string_case]] = message->payload;
    field_words[field_layout.child_offsets[field_value]] = static_cast<std::uint64_t>(value.variant_tags[string_case]);
    auto fields = heap->make_array_owned(json_field_array_word, 1, std::move(field_words), error); REQUIRE_UNARY(fields);
    std::array<std::uint64_t, 2> headers{};
    headers[0] = static_cast<std::uint64_t>(value.variant_tags[object_case]);
    headers[shapes->layouts()[0].child_offsets[object_case]] = fields->payload;
    std::vector<std::uint64_t> error_words(shapes->layouts()[10].words);
    const auto& error_layout = shapes->layouts()[10];
    error_words[error_layout.child_offsets[0]] = 409;
    error_words[error_layout.child_offsets[1]] = message->payload;
    std::copy(headers.begin(), headers.end(), error_words.begin() + error_layout.child_offsets[2]);
    const auto boxed_error = heap->make_any(any_word, dynamic_error_word, error_words, error); REQUIRE_UNARY(boxed_error);
    std::string dynamic_output;
    REQUIRE_UNARY(dynamic_codec->stringify_dynamic(any_word - 1,
        std::array<std::uint64_t, 1>{boxed_error->payload}, dynamic_output, error));
    CHECK(dynamic_output == R"({"status":409,"stack":"typed error stack: primary","headers":{"X-Error-Metadata":"typed error stack: primary"}})");
    const auto make = [&] { auto result = ValueConstruction::create(shapes, roots, value_word, error); REQUIRE_UNARY(result); return result; };
    const auto parse = [&](std::string_view text) {
        auto result = make();
        REQUIRE_UNARY(codec->parse(text, *result, error));
        REQUIRE_UNARY(result->commit(*token, 0, error));
        std::string output; REQUIRE_UNARY(codec->stringify(frame->read(0, error), output, error)); return output;
    };
    const auto old_parse = [&](std::string_view text) {
        const auto input = *old_values.make_string(text, error);
        VjValue result{}, encoded{};
        REQUIRE_UNARY(old_codec->parse(old_values, input, result, error) == VJ_STATUS_OK);
        REQUIRE_UNARY(old_codec->stringify(old_values, result, encoded, error) == VJ_STATUS_OK);
        return std::string(*old_values.string_view(encoded, error));
    };
    const std::string complex = R"({"a":[null,true,false,-9223372036854775808,9223372036854775807,1.25],"x":"\u0000\uD83D\uDE80","dup":1,"dup":2})";
    const std::vector<std::string> corpus{complex, "[]", "{}", "9223372036854775808", "-0.0", "1e-300", "\"escaped\\n\\t\\\\\\\"\""};
    for (const auto& text : corpus) {
        REQUIRE_UNARY(parse(text) == old_parse(text));
        bool valid = true; REQUIRE_UNARY(ComponentJson::is_valid(text, valid, error));
        const auto input = *old_values.make_string(text, error); VjValue old_valid{};
        REQUIRE_UNARY(JsonValueHost::is_valid(old_values, input, old_valid, error) == VJ_STATUS_OK);
        REQUIRE_UNARY(valid == (old_valid.payload != 0));
    }
    REQUIRE_UNARY(parse("9223372036854775808") == "9.223372036854776e+18");
    REQUIRE_UNARY(parse("-0.0") == "-0.0");
    for (const auto& text : {std::string(""), std::string("{"), std::string("[1,]"), std::string("/*x*/null"),
             std::string("NaN"), std::string("1e999"), std::string("true false"), std::string("\"\\uD800\""),
             std::string("\"\xc0\xaf\"", 4)}) {
        bool valid = true;
        REQUIRE_UNARY(ComponentJson::is_valid(text, valid, error) && !valid);
        const auto input = *old_values.make_string(text, error);
        VjValue invalid_old_output{VJ_VALUE_INT, 0, 123};
        REQUIRE_UNARY(old_codec->parse(old_values, input, invalid_old_output, error) == VJ_STATUS_FAILED);
        REQUIRE_UNARY(error == "invalid JSON");
        REQUIRE_UNARY(invalid_old_output.tag == VJ_VALUE_INT && invalid_old_output.auxiliary == 0 && invalid_old_output.payload == 123);
        auto invalid_output = make();
        REQUIRE_UNARY(!codec->parse(text, *invalid_output, error));
        REQUIRE_UNARY(error == "invalid JSON");
        REQUIRE_UNARY(!invalid_output->commit(*token, 0, error));
        REQUIRE_UNARY(invalid_output->abort(error));
    }
    {
        // A representation correctness gate, not a microbenchmark speed claim.
        auto one_entry = std::make_shared<ComponentHeap>(shapes, 1, 128);
        auto one_refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{one_entry->arena_id(), 19, one_entry, refs->validate});
        auto one_roots = std::make_shared<ConstructionRoots>(one_refs);
        auto one_codec = ComponentJson::bind(one_entry, one_refs, value_word, field_word, error); REQUIRE_UNARY(one_codec);
        auto one_result = ValueConstruction::create(shapes, one_roots, value_word, error); REQUIRE_UNARY(one_result);
        auto rejected = ValueConstruction::create(shapes, one_roots, value_word, error); REQUIRE_UNARY(rejected);
        REQUIRE_UNARY(!one_codec->parse("{\"key\":1}", *rejected, error)); // Key fits, backing array exceeds capacity.
        auto rejected_source = one_roots->root_source(); REQUIRE_UNARY(one_entry->collect(&rejected_source, error));
        REQUIRE_UNARY(rejected->abort(error));
        REQUIRE_UNARY(one_codec->parse("[1,2,3]", *one_result, error)); // No per-scalar heap entries fit in this limit.
        auto one_source = one_roots->root_source(); REQUIRE_UNARY(one_entry->collect(&one_source, error));
    }
    const auto expected = parse(complex);
    const ComponentTransfer retain[]{{1, 0}}; REQUIRE_UNARY(frame->transfer(*frame, retain, error));
    auto source = roots->root_source(); REQUIRE_UNARY(heap->collect(&source, error));
    std::string encoded; REQUIRE_UNARY(codec->stringify(frame->read(1, error), encoded, error) && encoded == expected);
    const auto nested = [](unsigned count) { return std::string(count, '[') + "null" + std::string(count, ']'); };
    REQUIRE_UNARY(parse(nested(512)) == old_parse(nested(512)));
    const auto before = std::vector(frame->read(0, error).begin(), frame->read(0, error).end());
    auto too_deep = make(); REQUIRE_UNARY(!codec->parse(nested(513), *too_deep, error));
    REQUIRE_UNARY(error.find("depth limit") != std::string::npos && !too_deep->commit(*token, 0, error));
    REQUIRE_UNARY(std::equal(before.begin(), before.end(), frame->read(0, error).begin()));
    std::string previous = "unchanged";
    const std::uint64_t wrong_tag[]{888, 0}, wrong_bool[]{9, 2}, nonfinite[]{std::bit_cast<std::uint64_t>(std::int64_t{-2}), std::bit_cast<std::uint64_t>(std::numeric_limits<double>::infinity())};
    REQUIRE_UNARY(!codec->stringify(wrong_tag, previous, error) && previous == "unchanged");
    REQUIRE_UNARY(!codec->stringify(wrong_bool, previous, error) && previous == "unchanged");
    REQUIRE_UNARY(!codec->stringify(nonfinite, previous, error) && previous == "unchanged");
    auto wrong_array = std::vector(frame->read(1, error).begin(), frame->read(1, error).end());
    wrong_array[0] = 23; // Object-field backing cannot be used as JsonValue array backing.
    REQUIRE_UNARY(!codec->stringify(wrong_array, previous, error) && previous == "unchanged");
    unsigned failures = 0, successes = 0;
    for (int budget = 0; budget < 100; ++budget) {
        auto result = make(); allocation_failure = budget;
        const auto accepted = codec->parse(complex, *result, error); allocation_failure = -1;
        if (accepted) {
            ++successes; REQUIRE_UNARY(result->commit(*token, 0, error));
            REQUIRE_UNARY(codec->stringify(frame->read(0, error), encoded, error) && encoded == expected);
        } else { ++failures; REQUIRE_UNARY(!error.empty()); REQUIRE_UNARY(!result->commit(*token, 0, error)); }
        REQUIRE_UNARY(codec->stringify(frame->read(1, error), encoded, error) && encoded == expected);
    }
    REQUIRE_UNARY(failures && successes);
    unsigned wire_failures = 0, wire_successes = 0;
    for (int budget = 0; budget < 50; ++budget) {
        previous = "unchanged";
        const auto input = frame->read(1, error);
        allocation_failure = budget;
        const auto accepted = codec->stringify(input, previous, error); allocation_failure = -1;
        if (accepted) { ++wire_successes; REQUIRE_UNARY(previous == expected); }
        else { ++wire_failures; REQUIRE_UNARY(!error.empty() && previous == "unchanged"); }
    }
    REQUIRE_UNARY(wire_failures && wire_successes); previous = "unchanged";
    auto foreign_refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(), 17, heap, refs->validate});
    auto foreign_roots = std::make_shared<ConstructionRoots>(foreign_refs);
    auto foreign = ValueConstruction::create(shapes, foreign_roots, value_word, error); REQUIRE_UNARY(foreign);
    REQUIRE_UNARY(!codec->parse("null", *foreign, error));
    const auto stale = std::vector(frame->read(1, error).begin(), frame->read(1, error).end());
    token.reset(); frame.reset();
    REQUIRE_UNARY(heap->collect(&source, error));
    REQUIRE_UNARY(!codec->stringify(stale, previous, error) && previous == "unchanged");
    std::cout << "component JSON differential semantics, ownership and failure gates passed\n";
}
