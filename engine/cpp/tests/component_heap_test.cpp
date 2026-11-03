#include "vj/component_heap.hpp"
#include "vj/value_construction.hpp"
#include <array>
#include <cassert>
#include <iostream>
#include <vector>

using namespace vj::engine::cpp;

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result; result.kind = kind; result.children.assign(children.begin(), children.end());
    if (kind == IR_TYPE_STRUCT)
        for (std::size_t i = 0; i < result.children.size(); ++i) result.field_names.push_back("field" + std::to_string(i));
    return result;
}
struct Capability final : NativeResource {
    std::uint32_t kind() const noexcept override { return static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase); }
};
struct Collision final : NativeResource {
    std::uint32_t kind() const noexcept override { return static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase); }
};

struct RetirementProbe final : NativeResource {
    std::shared_ptr<ComponentFrame> frame;
    bool* rejected;
    RetirementProbe(std::shared_ptr<ComponentFrame> frame,bool& rejected):frame(std::move(frame)),rejected(&rejected){}
    std::uint32_t kind() const noexcept override{return static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase);}
    ~RetirementProbe(){std::string error;const std::uint64_t changed[]{99};*rejected=!frame->publish(0,changed,error);}
};
int main() {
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
        node(IR_TYPE_ARRAY, {14}), fixed}, {0, 10, 11, 13, 15, 16}, error); assert(graph);
    const ValueResourceShape binding[]{ {12, VJCompilerHostType::DbDatabase} };
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 128, error, binding); assert(layouts);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    const auto word = [&](std::uint32_t id) { return *shapes->graph().identity(id); };
    auto policy = ComponentNativePolicy{std::make_shared<int>(0),
        [](void*, std::uint32_t, const std::shared_ptr<NativeResource>& value, std::string& detail) {
            if (std::dynamic_pointer_cast<Capability>(value) || std::dynamic_pointer_cast<RetirementProbe>(value)) return true;
            detail = "controlled concrete resource mismatch"; return false;
        }};
    auto heap = std::make_shared<ComponentHeap>(shapes, 64, 4096, policy);
    auto foreign = std::make_shared<ComponentHeap>(shapes, 64, 4096, policy);
    assert(heap->arena_id() != foreign->arena_id());
    const auto text = *heap->make_string(word(5), "hello", error);
    assert(heap->string(text, error) == "hello");
    assert(!foreign->validate(5, text, error));
    assert(!heap->validate(11, text, error));
    assert(!heap->make_string(word(5), std::string_view("\xc0\xaf", 2), error));
    assert(!heap->make_string(word(5), std::string_view("\xed\xa0\x80", 3), error));
    assert(!heap->make_string(word(5), std::string_view("\xf4\x90\x80\x80", 4), error));
    assert(heap->make_string(word(5), "\xf0\x9f\x98\x80", error));
    const std::uint8_t arbitrary[]{0xff, 0, 0xc0};
    assert(heap->make_bytes(word(11), arbitrary, error));
    {
        ComponentHeap limited(shapes, 1, 4);
        assert(limited.available_entries(error) == 1);
        const auto kept = *limited.make_string(word(5), "kept", error);
        assert(limited.available_entries(error) == 0);
        assert(!limited.make_string(word(5), "over capacity", error));
        assert(limited.string(kept, error) == "kept");
        assert(limited.collect(nullptr, error));
        assert(limited.available_entries(error) == 1);
        const auto reused = *limited.make_string(word(5), "new generation", error);
        assert(reused.payload != kept.payload && !limited.validate(5, kept, error));
        assert(limited.string(reused, error) == "new generation");
    }
    {
        ComponentHeap budget(shapes,4,4096);
        assert(budget.available_entries(error) == 4);
        assert(!budget.collection_due(error) && error.empty());
        assert(budget.make_string(word(5),"one",error));assert(!budget.collection_due(error));
        assert(budget.make_string(word(5),"two",error));assert(budget.collection_due(error));
        assert(budget.available_entries(error) == 2);
        const VjValue unknown{VJ_VALUE_TASK_HANDLE,17,1};
        const RootSource invalid{nullptr,&unknown,[](const void* context,RootSink sink,void* sink_context,std::string& detail){
            return sink(sink_context,std::span(static_cast<const VjValue*>(context),1),detail);
        }};
        assert(!budget.collect(&invalid,error));assert(budget.collection_due(error));
        assert(budget.available_entries(error) == 2);
        assert(budget.collect(nullptr,error));assert(!budget.collection_due(error));
        assert(budget.make_string(word(5),"reuse",error));assert(!budget.collection_due(error));
        assert(!budget.make_string(word(11),"wrong type",error));assert(!budget.collection_due(error));
        const auto one=*budget.make_string(word(5),"live one",error),two=*budget.make_string(word(5),"live two",error),three=*budget.make_string(word(5),"live three",error);
        const VjValue live[]{one,two,three};
        const RootSource full{nullptr,&live,[](const void* context,RootSink sink,void* sink_context,std::string& detail){
            return sink(sink_context,std::span(*static_cast<const VjValue(*)[3]>(context)),detail);
        }};
        assert(budget.allocation_blocked(error));assert(budget.collect(&full,error));
        // The unrooted earlier "reuse" entry is freed; fill it and retain all four.
        const auto four=*budget.make_string(word(5),"live four",error);
        const VjValue all[]{one,two,three,four};
        const RootSource unchanged{nullptr,&all,[](const void* context,RootSink sink,void* sink_context,std::string& detail){
            return sink(sink_context,std::span(*static_cast<const VjValue(*)[4]>(context)),detail);
        }};
        assert(budget.collect(&unchanged,error));assert(budget.allocation_blocked(error));
        assert(budget.available_entries(error) == 0);
        for(unsigned check=0;check<10;++check)assert(!budget.collection_due(error));
        assert(!budget.make_string(word(5),"over capacity",error));assert(!budget.collection_due(error));
    }
    const std::uint64_t pair[]{41, 42};
    assert(heap->make_array(word(16), 2, pair, error));
    assert(!heap->make_array(word(16), 1, std::span(pair).first(1), error));
    const std::uint64_t elements[]{2, UINT64_MAX, 3, std::bit_cast<std::uint64_t>(-0.0), 4, text.payload, 0, UINT64_MAX};
    const auto array = *heap->make_array(word(6), 4, elements, error);
    assert(heap->array_count(array, error) == 4);
    assert((*heap->array_element(array, 0, error))[1] == UINT64_MAX);
    assert((*heap->array_element(array, 1, error))[1] == std::bit_cast<std::uint64_t>(-0.0));
    assert(!heap->array_element(array, 4, error));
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
    assert(heap->array_count(extended, error) == 134);
    assert((*heap->array_element(extended, 3, error))[1] == 4);
    assert((*heap->array_element(extended, 4, error))[1] == 1000);
    assert((*heap->array_element(extended, 133, error))[1] == 1129);
    assert(heap->array_count(array, error) == 4);
    const std::uint64_t bad_bool[]{1, 2}, bad_tag[]{7, 0};
    assert(!heap->make_array(word(6), 1, bad_bool, error));
    assert(!heap->make_array(word(6), 1, bad_tag, error));
    assert(!heap->make_array(word(6), SIZE_MAX, {}, error));
    const auto units = *heap->make_array(word(10), 3, {}, error);
    assert(heap->array_count(units, error) == 3 && heap->array_element(units, 2, error)->empty());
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
    std::shared_ptr<ComponentFrame> frame(ComponentFrame::create(ComponentFrameLayout::freeze(shapes, frame_words, 128, error), refs, error)); assert(frame);
    auto token = RegisteredComponentFrame::create(roots, frame, error); assert(token);
    auto pending = ValueConstruction::create(shapes, roots, word(6), error); assert(pending);
    const std::uint64_t outer_word[]{outer.payload}; assert(pending->write({}, outer_word, error));
    auto source = roots->root_source();
    assert(heap->collect(&source, error)); // Private construction retains transitive typed children.
    assert(heap->string(text, error) == "hello");
    assert(heap->array_count(array, error) == 4 && heap->array_count(object, error) == 1);
    assert(!heap->array_count(units, error));
    assert(pending->commit(*token, 0, error)); pending.reset();
    assert(heap->collect(&source, error));
    assert(heap->string(text, error));
    {
        auto frozen_roots=std::make_shared<ConstructionRoots>(refs);
        const std::uint32_t scalar_words[]{word(3)};
        std::shared_ptr<ComponentFrame> scalar_frame(ComponentFrame::create(ComponentFrameLayout::freeze(shapes,scalar_words,128,error),refs,error));assert(scalar_frame);
        auto scalar_token=RegisteredComponentFrame::create(frozen_roots,scalar_frame,error);assert(scalar_token);
        const std::uint64_t original[]{7};assert(scalar_frame->publish(0,original,error));
        bool mutation_rejected=false;
        assert(heap->make_resource(word(12),std::make_shared<RetirementProbe>(scalar_frame,mutation_rejected),error));
        auto lease=ConstructionRoots::freeze(frozen_roots,error);assert(lease);
        assert(!ConstructionRoots::freeze(frozen_roots,error));
        assert(!scalar_frame->publish(0,original,error));
        assert(!ValueConstruction::create(shapes,frozen_roots,word(3),error));
        auto frozen_source=lease->root_source();
        const auto all_source=roots->root_source();frozen_source.parent=&all_source;
        assert(heap->collect(&frozen_source,error));assert(mutation_rejected);
        lease.reset();assert(scalar_frame->publish(0,original,error));
        const auto kept=*heap->make_string(word(5),"kept after unknown root",error);
        const VjValue unknown[]{kept,{VJ_VALUE_FUNCTION_ID,heap->arena_id(),UINT64_MAX}};
        RootSource bad{nullptr,&unknown,[](const void* context,RootSink sink,void* sink_context,std::string& detail){
            return sink(sink_context,std::span(*static_cast<const VjValue(*)[2]>(context)),detail);
        }};
        lease=ConstructionRoots::freeze(frozen_roots,error);assert(lease);
        assert(!heap->collect(&bad,error));assert(heap->string(kept,error));
        lease.reset();assert(scalar_frame->publish(0,original,error));
    }
    const RootSource failed{&source, nullptr,
        [](const void*, RootSink, void*, std::string& detail) { detail = "injected enumeration rejection"; return false; }};
    assert(!heap->collect(&failed, error) && heap->string(text, error));
    const RootSource exhausted{&source, nullptr,
        [](const void*, RootSink, void*, std::string&) -> bool { throw std::bad_alloc{}; }};
    assert(!heap->collect(&exhausted, error) && heap->array_count(array, error) == 4);
    const RootSource reentrant{&source, heap.get(),
        [](const void* context, RootSink, void*, std::string& detail) {
            auto& heap = *static_cast<ComponentHeap*>(const_cast<void*>(context));
            assert(!heap.collect(nullptr, detail));
            detail = "injected collection reentry rejected"; return false;
        }};
    assert(!heap->collect(&reentrant, error) && heap->string(text, error));
    // A bad/foreign or unknown Task root aborts before sweeping valid entries.
    const std::array bad_roots{VjValue{VJ_VALUE_TASK_HANDLE, 17, 1}};
    const std::span<const VjValue> span(bad_roots);
    const RootSource bad_source{nullptr, &span, enumerate_root_span};
    assert(!heap->collect(&bad_source, error) && heap->string(text, error));
    const std::uint64_t task_payload[]{1}; assert(!heap->make_array(word(15), 1, task_payload, error));
    assert(!heap->make_resource(word(12), std::make_shared<Collision>(), error));
    auto capability = std::make_shared<Capability>();
    std::weak_ptr<Capability> weak = capability;
    const auto native = *heap->make_resource(word(12), capability, error); capability.reset();
    auto borrow = heap->resource(native, word(12), error); assert(borrow);
    const std::uint64_t native_words[]{native.payload};
    const auto resources = *heap->make_array(word(13), 1, native_words, error);
    const std::array resource_roots{resources};
    const std::span<const VjValue> resource_span(resource_roots);
    const RootSource native_source{&source, &resource_span, enumerate_root_span};
    assert(heap->collect(&native_source, error) && !weak.expired());
    token.reset(); frame.reset();
    assert(heap->collect(nullptr, error));
    assert(!heap->string(text, error) && !heap->validate(6, outer, error));
    assert(!weak.expired()); borrow.reset(); assert(weak.expired());
    const auto fresh = *heap->make_string(word(5), "fresh", error);
    assert(!heap->validate(5, text, error) && heap->string(fresh, error) == "fresh");
    bool wrong_thread = false;
    std::thread thread([&] { std::string detail; wrong_thread = !heap->make_string(word(5), "bad", detail); });
    thread.join(); assert(wrong_thread);
    std::cout << "typed heap component arrays, roots, generations and resources passed\n";
}
