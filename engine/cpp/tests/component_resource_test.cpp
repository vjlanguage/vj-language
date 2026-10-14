#include "vj/value_construction.hpp"
#include "vj/value_store.hpp"
#include <array>
#include <cassert>
#include <iostream>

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
    assert(heap.values.trace_root_sources(&source, reachable, error));
    assert(heap.values.prepare_collection(error));
    assert(heap.values.sweep_traced(reachable));
}

int main() {
    std::string error;
    CheckedTypeNode resource; resource.kind = IR_TYPE_STRUCT; resource.children = {1};
    resource.field_names = {"token"}; resource.name = "Database";
    resource.defining_module = "std.dbTypes"; resource.has_declaration_offset = true;
    resource.nominal_declaration_id = 1;
    CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
    CheckedTypeNode optional; optional.kind = IR_TYPE_NULLABLE; optional.children = {0};
    auto graph = CheckedTypeGraph::admit_owned({resource, integer, optional}, {0, 2}, error); assert(graph);
    const ValueResourceShape bindings[]{ {0, VJCompilerHostType::DbDatabase} };
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 64, error, bindings); assert(layouts);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    assert(shapes->layouts()[0].words == 1 && shapes->layouts()[0].contains_references);
    assert(shapes->layouts()[2].words == 2 && shapes->layouts()[2].contains_references);
    auto heap = std::make_shared<Heap>();
    const std::array fields{ValueType{ValueKind::Int}};
    heap->layout = *heap->values.register_record_layout(fields, error);
    auto refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        heap->values.arena_id(), 19, heap, Heap::validate});
    auto roots = std::make_shared<ConstructionRoots>(refs);
    const std::uint32_t words[]{*shapes->graph().identity(0), *shapes->graph().identity(2)};
    auto layout = ComponentFrameLayout::freeze(shapes, words, 64, error); assert(layout);
    std::shared_ptr<ComponentFrame> frame(ComponentFrame::create(layout, refs, error)); assert(frame);
    auto token = RegisteredComponentFrame::create(roots, frame, error); assert(token);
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
        auto result = ValueConstruction::create(shapes, roots, words[0], error); assert(result); return result;
    };
    auto pending = construct();
    const std::uint32_t field[]{0};
    const std::uint64_t public_token[]{777};
    assert(!pending->write(field, public_token, error)); // No field construction through opaque storage.
    const std::uint64_t forged_word[]{forged.payload}, wrong_word[]{wrong.payload}, collision_word[]{collision.payload};
    assert(!pending->write({}, forged_word, error));
    assert(!pending->write({}, wrong_word, error));
    assert(!pending->write({}, collision_word, error));
    const std::uint64_t unrelated_word[]{unrelated.payload};
    assert(!pending->write({}, unrelated_word, error)); // Correct kind and concrete type do not replace exact layout.
    const std::uint64_t native_word[]{native.payload};
    assert(pending->write({}, native_word, error));
    collect(*heap, *roots); // Private construction is a capability root before commit.
    assert(!lifetime.expired());
    assert(pending->commit(*token, 0, error));
    pending.reset();
    assert(frame->read(0, error)[0] == native.payload);
    const std::uint64_t absent[]{0, UINT64_MAX};
    assert(frame->publish(1, absent, error)); // Inactive bits are not references.
    const std::uint64_t present[]{1, native.payload};
    assert(frame->publish(1, present, error));
    collect(*heap, *roots);
    assert(!lifetime.expired());
    std::shared_ptr<ComponentFrame> child(ComponentFrame::create(layout, refs, error));
    auto child_token = RegisteredComponentFrame::create(roots, child, error); assert(child_token);
    const ComponentTransfer copy[]{{0, 0}, {1, 1}};
    assert(child->transfer(*frame, copy, error));
    token.reset(); frame.reset();
    collect(*heap, *roots); assert(!lifetime.expired());
    auto other_heap = std::make_shared<Heap>();
    auto other_refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        other_heap->values.arena_id(), 21, other_heap, Heap::validate});
    auto foreign = ComponentFrame::create(layout, other_refs, error); assert(foreign);
    assert(!foreign->transfer(*child, copy, error));
    assert(!other_heap->values.native_resource(native,
        static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase), error));
    // A scoped native borrow retains the capability after managed roots retire.
    auto borrow = heap->values.native_resource(native,
        static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase), error); assert(borrow);
    child_token.reset(); child.reset();
    collect(*heap, *roots); assert(!lifetime.expired());
    auto stale = construct(); assert(!stale->write({}, native_word, error));
    assert(stale->abort(error));
    borrow.reset(); assert(lifetime.expired());
    std::cout << "opaque component capability construction, transfer and roots passed\n";
}
