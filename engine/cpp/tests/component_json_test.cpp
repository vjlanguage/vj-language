#ifdef NDEBUG
#undef NDEBUG
#endif

#include "vj/component_json.hpp"
#include "vj/json_value_host.hpp"
#include <cassert>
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

int main() {
    std::string error;
    auto value = node(IR_TYPE_STRUCT, {5, 4, 1, 3, 2, 8, 7});
    value.name = "JsonValue"; value.defining_module = "std/jsonValue.vj";
    value.has_declaration_offset = true; value.declaration_offset = 7; value.is_variant = true;
    value.field_names = {"String", "Float", "Null", "Integer", "Bool", "Object", "Array"};
    value.variant_tags = {77, -2, 31, 5, 9, 16, 23};
    auto field = node(IR_TYPE_STRUCT, {0, 5}); field.field_names = {"value", "key"};
    field.name = "JsonField"; field.defining_module = value.defining_module;
    field.has_declaration_offset = true; field.declaration_offset = 8;
    auto graph = CheckedTypeGraph::admit_owned({value, node(IR_TYPE_VOID), node(IR_TYPE_I1),
        node(IR_TYPE_I64), node(IR_TYPE_F64), node(IR_TYPE_STRING), field,
        node(IR_TYPE_ARRAY, {0}), node(IR_TYPE_ARRAY, {6})}, {0}, error); assert(graph);
    const auto value_word = *graph->identity(0), field_word = *graph->identity(6);
    ValueStore old_values;
    auto old_layouts = CheckedAggregateLayouts::bind(*graph, old_values, error); assert(old_layouts);
    auto old_codec = JsonValueHost::bind_checked(0, 6, *graph, *old_layouts, old_values, error); assert(old_codec);
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 128, error); assert(layouts);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    auto heap = std::make_shared<ComponentHeap>(shapes, 100000, 1000000);
    auto refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(), 17, heap,
        [](void* context, const CheckedValueLayouts& shapes, std::uint32_t shape, VjValue reference, std::string& detail) {
            auto& heap = *static_cast<ComponentHeap*>(context);
            return heap.shapes().get() == &shapes && heap.validate(shape, reference, detail);
        }});
    auto roots = std::make_shared<ConstructionRoots>(refs);
    const std::uint32_t words[]{value_word, value_word};
    std::shared_ptr<ComponentFrame> frame(ComponentFrame::create(ComponentFrameLayout::freeze(shapes, words, 128, error), refs, error)); assert(frame);
    auto token = RegisteredComponentFrame::create(roots, frame, error); assert(token);
    auto codec = ComponentJson::bind(heap, refs, value_word, field_word, error); assert(codec);
    assert(!ComponentJson::bind(heap, refs, 0, field_word, error));
    assert(!ComponentJson::bind(heap, refs, value_word, value_word, error));
    const auto make = [&] { auto result = ValueConstruction::create(shapes, roots, value_word, error); assert(result); return result; };
    const auto parse = [&](std::string_view text) {
        auto result = make();
        assert(codec->parse(text, *result, error));
        assert(result->commit(*token, 0, error));
        std::string output; assert(codec->stringify(frame->read(0, error), output, error)); return output;
    };
    const auto old_parse = [&](std::string_view text) {
        const auto input = *old_values.make_string(text, error);
        VjValue result{}, encoded{};
        assert(old_codec->parse(old_values, input, result, error) == VJ_STATUS_OK);
        assert(old_codec->stringify(old_values, result, encoded, error) == VJ_STATUS_OK);
        return std::string(*old_values.string_view(encoded, error));
    };
    const std::string complex = R"({"a":[null,true,false,-9223372036854775808,9223372036854775807,1.25],"x":"\u0000\uD83D\uDE80","dup":1,"dup":2})";
    const std::vector<std::string> corpus{complex, "[]", "{}", "9223372036854775808", "-0.0", "1e-300", "\"escaped\\n\\t\\\\\\\"\"",
        "", "{", "[1,]", "/*x*/null", "NaN", "1e999", "true false", "\"\\uD800\"", std::string("\"\xc0\xaf\"", 4)};
    for (const auto& text : corpus) {
        assert(parse(text) == old_parse(text));
        bool valid = true; assert(ComponentJson::is_valid(text, valid, error));
        const auto input = *old_values.make_string(text, error); VjValue old_valid{};
        assert(JsonValueHost::is_valid(old_values, input, old_valid, error) == VJ_STATUS_OK);
        assert(valid == (old_valid.payload != 0));
    }
    {
        // A representation correctness gate, not a microbenchmark speed claim.
        auto one_entry = std::make_shared<ComponentHeap>(shapes, 1, 128);
        auto one_refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{one_entry->arena_id(), 19, one_entry, refs->validate});
        auto one_roots = std::make_shared<ConstructionRoots>(one_refs);
        auto one_codec = ComponentJson::bind(one_entry, one_refs, value_word, field_word, error); assert(one_codec);
        auto one_result = ValueConstruction::create(shapes, one_roots, value_word, error); assert(one_result);
        auto rejected = ValueConstruction::create(shapes, one_roots, value_word, error); assert(rejected);
        assert(!one_codec->parse("{\"key\":1}", *rejected, error)); // Key fits, backing array exceeds capacity.
        auto rejected_source = one_roots->root_source(); assert(one_entry->collect(&rejected_source, error));
        assert(rejected->abort(error));
        assert(one_codec->parse("[1,2,3]", *one_result, error)); // No per-scalar heap entries fit in this limit.
        auto one_source = one_roots->root_source(); assert(one_entry->collect(&one_source, error));
    }
    const auto expected = parse(complex);
    const ComponentTransfer retain[]{{1, 0}}; assert(frame->transfer(*frame, retain, error));
    auto source = roots->root_source(); assert(heap->collect(&source, error));
    std::string encoded; assert(codec->stringify(frame->read(1, error), encoded, error) && encoded == expected);
    const auto nested = [](unsigned count) { return std::string(count, '[') + "null" + std::string(count, ']'); };
    assert(parse(nested(512)) == old_parse(nested(512)));
    const auto before = std::vector(frame->read(0, error).begin(), frame->read(0, error).end());
    auto too_deep = make(); assert(!codec->parse(nested(513), *too_deep, error));
    assert(error.find("depth limit") != std::string::npos && !too_deep->commit(*token, 0, error));
    assert(std::equal(before.begin(), before.end(), frame->read(0, error).begin()));
    std::string previous = "unchanged";
    const std::uint64_t wrong_tag[]{888, 0}, wrong_bool[]{9, 2}, nonfinite[]{std::bit_cast<std::uint64_t>(std::int64_t{-2}), std::bit_cast<std::uint64_t>(std::numeric_limits<double>::infinity())};
    assert(!codec->stringify(wrong_tag, previous, error) && previous == "unchanged");
    assert(!codec->stringify(wrong_bool, previous, error) && previous == "unchanged");
    assert(!codec->stringify(nonfinite, previous, error) && previous == "unchanged");
    auto wrong_array = std::vector(frame->read(1, error).begin(), frame->read(1, error).end());
    wrong_array[0] = 23; // Object-field backing cannot be used as JsonValue array backing.
    assert(!codec->stringify(wrong_array, previous, error) && previous == "unchanged");
    unsigned failures = 0, successes = 0;
    for (int budget = 0; budget < 100; ++budget) {
        auto result = make(); allocation_failure = budget;
        const auto accepted = codec->parse(complex, *result, error); allocation_failure = -1;
        if (accepted) {
            ++successes; assert(result->commit(*token, 0, error));
            assert(codec->stringify(frame->read(0, error), encoded, error) && encoded == expected);
        } else { ++failures; assert(!error.empty()); assert(!result->commit(*token, 0, error)); }
        assert(codec->stringify(frame->read(1, error), encoded, error) && encoded == expected);
    }
    assert(failures && successes);
    unsigned wire_failures = 0, wire_successes = 0;
    for (int budget = 0; budget < 50; ++budget) {
        previous = "unchanged";
        const auto input = frame->read(1, error);
        allocation_failure = budget;
        const auto accepted = codec->stringify(input, previous, error); allocation_failure = -1;
        if (accepted) { ++wire_successes; assert(previous == expected); }
        else { ++wire_failures; assert(!error.empty() && previous == "unchanged"); }
    }
    assert(wire_failures && wire_successes); previous = "unchanged";
    auto foreign_refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(), 17, heap, refs->validate});
    auto foreign_roots = std::make_shared<ConstructionRoots>(foreign_refs);
    auto foreign = ValueConstruction::create(shapes, foreign_roots, value_word, error); assert(foreign);
    assert(!codec->parse("null", *foreign, error));
    const auto stale = std::vector(frame->read(1, error).begin(), frame->read(1, error).end());
    token.reset(); frame.reset();
    assert(heap->collect(&source, error));
    assert(!codec->stringify(stale, previous, error) && previous == "unchanged");
    std::cout << "component JSON differential semantics, ownership and failure gates passed\n";
}
