#include "vj/value_construction.hpp"
#include "vj/value_store.hpp"
#include <array>
#include "doctest/doctest.h"
#include "isolated_doctest.hpp"
#include <iostream>
#include <stdexcept>

using namespace vj::engine::cpp;

// Controlled capability fixture, not database/crypto accepted-work qualification.
struct Capability final : NativeResource {
    std::uint32_t kind() const noexcept override {
        return static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase);
    }
};
struct Collision final : NativeResource {
    std::uint32_t kind() const noexcept override {
        return static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase);
    }
};
struct WrongKind final : NativeResource {
    std::uint32_t kind() const noexcept override {
        return static_cast<std::uint32_t>(VJCompilerHostType::DbTransaction);
    }
};
struct Heap final {
    ValueStore values;
    std::uint32_t layout = 0;
    static bool validate(void* context, const CheckedValueLayouts& shapes,
        std::uint32_t shape, VjValue value, std::string& error) {
        auto& heap = *static_cast<Heap*>(context);
        const auto required = shapes.layouts()[shape].resource_kind;
        if (!required || heap.values.record_layout(value, error) != heap.layout) return false;
        const auto resource = heap.values.native_resource(value, required, error);
        if (!resource) return false;
        if (!std::dynamic_pointer_cast<Capability>(resource)) {
            error = "fixture resource concrete capability differs"; return false;
        }
        return true;
    }
};

static void collect(Heap& heap, ConstructionRoots& roots) {
    std::string error;
    const auto source = roots.root_source();
    std::vector<VjValue> reachable;
    REQUIRE(heap.values.trace_root_sources(&source, reachable, error));
    REQUIRE(heap.values.prepare_collection(error));
    REQUIRE(heap.values.sweep_traced(reachable));
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "component resource");
}

TEST_CASE("component resource capability construction, transfer, and roots") {
    std::string error;
    CheckedTypeNode resource; resource.kind = IR_TYPE_STRUCT; resource.children = {1};
    resource.field_names = {"token"}; resource.name = "Database";
    resource.defining_module = "std.dbTypes"; resource.has_declaration_offset = true;
    resource.nominal_declaration_id = 1;
    CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
    CheckedTypeNode optional; optional.kind = IR_TYPE_NULLABLE; optional.children = {0};
    auto graph = CheckedTypeGraph::admit_owned({resource, integer, optional}, {0, 2}, error); REQUIRE(graph);
    const ValueResourceShape bindings[]{ {0, VJCompilerHostType::DbDatabase} };
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 64, error, bindings); REQUIRE(layouts);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    REQUIRE((shapes->layouts()[0].words == 1 && shapes->layouts()[0].contains_references));
    REQUIRE((shapes->layouts()[2].words == 2 && shapes->layouts()[2].contains_references));
    auto heap = std::make_shared<Heap>();
    const std::array fields{ValueType{ValueKind::Int}};
    heap->layout = *heap->values.register_record_layout(fields, error);
    auto refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        heap->values.arena_id(), 19, heap, Heap::validate});
    auto roots = std::make_shared<ConstructionRoots>(refs);
    const std::uint32_t words[]{*shapes->graph().identity(0), *shapes->graph().identity(2)};
    auto layout = ComponentFrameLayout::freeze(shapes, words, 64, error); REQUIRE(layout);
    std::shared_ptr<ComponentFrame> frame(ComponentFrame::create(layout, refs, error)); REQUIRE(frame);
    auto token = RegisteredComponentFrame::create(roots, frame, error); REQUIRE(token);
    const std::array metadata{VjValue{VJ_VALUE_INT, 0, 777}};
    const auto forged = *heap->values.make_record(heap->layout, metadata, error);
    const auto wrong = *heap->values.make_native_record(heap->layout, metadata, std::make_shared<WrongKind>(), error);
    const auto collision = *heap->values.make_native_record(heap->layout, metadata, std::make_shared<Collision>(), error);
    const std::array unrelated_fields{ValueType{ValueKind::Int}, ValueType{ValueKind::Int}};
    const auto unrelated_layout = *heap->values.register_record_layout(unrelated_fields, error);
    const std::array unrelated_metadata{metadata[0], metadata[0]};
    const auto unrelated = *heap->values.make_native_record(unrelated_layout, unrelated_metadata, std::make_shared<Capability>(), error);
    auto capability = std::make_shared<Capability>();
    const std::weak_ptr<Capability> lifetime = capability;
    const auto native = *heap->values.make_native_record(heap->layout, metadata, capability, error);
    capability.reset();
    const auto construct = [&] {
        auto result = ValueConstruction::create(shapes, roots, words[0], error);
        CHECK(result);
        if (!result) throw std::runtime_error(error);
        return result;
    };
    auto pending = construct();
    const std::uint32_t field[]{0};
    const std::uint64_t public_token[]{777};
    REQUIRE(!pending->write(field, public_token, error)); // No field construction through opaque storage.
    const std::uint64_t forged_word[]{forged.payload}, wrong_word[]{wrong.payload}, collision_word[]{collision.payload};
    REQUIRE(!pending->write({}, forged_word, error));
    REQUIRE(!pending->write({}, wrong_word, error));
    REQUIRE(!pending->write({}, collision_word, error));
    const std::uint64_t unrelated_word[]{unrelated.payload};
    REQUIRE(!pending->write({}, unrelated_word, error)); // Correct kind and concrete type do not replace exact layout.
    const std::uint64_t native_word[]{native.payload};
    REQUIRE(pending->write({}, native_word, error));
    collect(*heap, *roots); // Private construction is a capability root before commit.
    REQUIRE(!lifetime.expired());
    REQUIRE(pending->commit(*token, 0, error));
    pending.reset();
    REQUIRE(frame->read(0, error)[0] == native.payload);
    const std::uint64_t absent[]{0, UINT64_MAX};
    REQUIRE(frame->publish(1, absent, error)); // Inactive bits are not references.
    const std::uint64_t present[]{1, native.payload};
    REQUIRE(frame->publish(1, present, error));
    collect(*heap, *roots);
    REQUIRE(!lifetime.expired());
    std::shared_ptr<ComponentFrame> child(ComponentFrame::create(layout, refs, error));
    auto child_token = RegisteredComponentFrame::create(roots, child, error); REQUIRE(child_token);
    const ComponentTransfer copy[]{{0, 0}, {1, 1}};
    REQUIRE(child->transfer(*frame, copy, error));
    token.reset(); frame.reset();
    collect(*heap, *roots); REQUIRE(!lifetime.expired());
    auto other_heap = std::make_shared<Heap>();
    auto other_refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        other_heap->values.arena_id(), 21, other_heap, Heap::validate});
    auto foreign = ComponentFrame::create(layout, other_refs, error); REQUIRE(foreign);
    REQUIRE(!foreign->transfer(*child, copy, error));
    REQUIRE(!other_heap->values.native_resource(native,
        static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase), error));
    // A scoped native borrow retains the capability after managed roots retire.
    auto borrow = heap->values.native_resource(native,
        static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase), error); REQUIRE(borrow);
    child_token.reset(); child.reset();
    collect(*heap, *roots); REQUIRE(!lifetime.expired());
    auto stale = construct(); REQUIRE(!stale->write({}, native_word, error));
    REQUIRE(stale->abort(error));
    borrow.reset(); REQUIRE(lifetime.expired());
}
