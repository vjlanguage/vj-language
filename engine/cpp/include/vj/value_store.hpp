#ifndef VJ_CPP_VALUE_STORE_HPP
#define VJ_CPP_VALUE_STORE_HPP

#include "vj/native_abi.h"
#include "vj/component_candidate_allocator.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <initializer_list>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace vj::engine::cpp {

struct RootSource;

enum class ValueKind : std::uint8_t {
    Bool, Int, Float, String, Record, NullableString, NullableRecord, Array, NullableArray,
    Bytes, NullableBytes, NullableBool, NullableInt, NullableFloat,
    Function, Variant, NullableVariant, Any,
};

struct ValueType {
    ValueKind kind;
    // Store-local identity for record/array references; otherwise zero.
    std::uint32_t layout = 0;
    // Execution-owned checked signature identity for callable members.
    std::uint32_t signature = 0;
};

enum class AggregateKind : std::uint8_t { Record, Array, Variant };
struct VariantAlternative {
    std::int64_t tag;
    std::optional<ValueType> payload;
};
struct AggregateLayout {
    AggregateKind kind;
    std::vector<ValueType, ComponentCandidateAllocator<ValueType>> members;
    std::optional<std::size_t> fixed_length = std::nullopt;
    std::vector<VariantAlternative, ComponentCandidateAllocator<VariantAlternative>> alternatives = {};

    template<class Allocator>
    [[nodiscard]] static ComponentCandidateAllocator<ValueType> member_allocator(
        const Allocator& allocator) {
        if constexpr (requires { allocator.memory(); })
            return ComponentCandidateAllocator<ValueType>{allocator.memory()};
        return {};
    }
    template<class Allocator>
    [[nodiscard]] static ComponentCandidateAllocator<VariantAlternative> alternative_allocator(
        const Allocator& allocator) {
        if constexpr (requires { allocator.memory(); })
            return ComponentCandidateAllocator<VariantAlternative>{allocator.memory()};
        return {};
    }

    AggregateLayout(AggregateKind layout_kind, std::initializer_list<ValueType> layout_members)
        : kind(layout_kind), members(layout_members) {}
    template<class MemberAllocator>
    AggregateLayout(AggregateKind layout_kind,
        const std::vector<ValueType, MemberAllocator>& layout_members)
        : kind(layout_kind), members(member_allocator(layout_members.get_allocator())) {
        members.assign(layout_members.begin(), layout_members.end());
    }
    template<class MemberAllocator>
    AggregateLayout(AggregateKind layout_kind,
        std::vector<ValueType, MemberAllocator>&& layout_members)
        : kind(layout_kind), members(member_allocator(layout_members.get_allocator())) {
        members.assign(std::make_move_iterator(layout_members.begin()),
            std::make_move_iterator(layout_members.end()));
    }
    template<class MemberAllocator, class AlternativeAllocator>
    AggregateLayout(AggregateKind layout_kind,
        std::vector<ValueType, MemberAllocator>&& layout_members,
        std::optional<std::size_t> length,
        std::vector<VariantAlternative, AlternativeAllocator>&& layout_alternatives)
        : kind(layout_kind), members(member_allocator(layout_members.get_allocator())),
          fixed_length(length),
          alternatives(alternative_allocator(layout_alternatives.get_allocator())) {
        members.assign(std::make_move_iterator(layout_members.begin()),
            std::make_move_iterator(layout_members.end()));
        alternatives.assign(std::make_move_iterator(layout_alternatives.begin()),
            std::make_move_iterator(layout_alternatives.end()));
    }
};

// Native capabilities are attached only by trusted host construction. Source
// record fields do not confer authority. Resources must not retain VJ handles.
class NativeResource {
public:
    virtual ~NativeResource() = default;
    [[nodiscard]] virtual std::uint32_t kind() const noexcept = 0;
};

// Diagnostic counts. Heap-kind order is String, Array, Object, Record, Bytes,
// OptionalScalar, Variant; copy slot zero denotes a non-heap immediate.
struct ValueFlowCounts {
    std::array<std::uint64_t, 7> allocations{};
    std::array<std::uint64_t, 8> copies{};
    // Record, Array, Object successful backing detachments.
    std::array<std::uint64_t, 3> detachments{};
    // Family zero is Record, one is Array; operation ordinals index each row.
    std::array<std::array<std::uint64_t, 8>, 2> primitive_calls{};
    std::array<std::array<std::uint64_t, 8>, 2> primitive_failures{};
    std::array<std::array<std::uint64_t, 8>, 2> primitive_allocations{};
    std::uint64_t rejected_copy_handles = 0;
    bool saturated = false;
};

// Reserve a namespace in the same registry as managed heap owners. A Task
// service retains this reservation until every handle producer is destroyed.
// Automatically allocated identities are monotonic and never reused.
class ArenaIdentity final {
    const std::uint32_t id_;
public:
    ArenaIdentity();
    ~ArenaIdentity();
    ArenaIdentity(const ArenaIdentity&) = delete;
    ArenaIdentity& operator=(const ArenaIdentity&) = delete;
    [[nodiscard]] std::uint32_t id() const noexcept { return id_; }
};

// Invocation-owned dynamic values shared by the C++ execution strategies.
// Aggregate copies share immutable identities. Updates publish a new version
// and rebind the caller's slot only after successful construction.
class ValueStore final {
public:
    // Allocate a process-unique owner identity for a production execution.
    ValueStore();
    // Arena ids must be nonzero and unique among live value stores. This is
    // checked so a handle from one owner cannot accidentally validate in another.
    explicit ValueStore(std::uint32_t arena_id);
    ~ValueStore();
    ValueStore(ValueStore&&) noexcept;
    ValueStore& operator=(ValueStore&&) noexcept;
    ValueStore(const ValueStore&) = delete;
    ValueStore& operator=(const ValueStore&) = delete;

    [[nodiscard]] std::uint32_t arena_id() const noexcept;
    [[nodiscard]] std::uint64_t allocation_count() const noexcept;
    [[nodiscard]] std::uint64_t live_allocation_count() const noexcept;
    // Opt-in, instance-owned diagnostics; no clocks or output on the normal path.
    [[nodiscard]] bool value_flow_profile_enabled() const noexcept {
        return value_flow_profile_enabled_ && impl_ != nullptr;
    }
    [[nodiscard]] std::optional<ValueFlowCounts> value_flow_counts() const noexcept;
    void record_primitive_flow(bool array, std::uint32_t operation,
        std::uint64_t allocations_before, bool succeeded) noexcept;
    using CallableValidator = bool (*)(void*, VjValue, std::uint32_t) noexcept;
    // The validator context must outlive callable operations on this store.
    // Binding is one-time; an unbound store rejects every callable value.
    [[nodiscard]] bool bind_callable_validator(void* context, CallableValidator validator,
        std::string& error);
    // Invalidate a retiring execution context without permitting rebinding.
    void invalidate_callable_validator(void* context) noexcept;

    [[nodiscard]] std::optional<VjValue> make_string(std::string_view value,
                                                      std::string& error);
    // Immutable binary storage. Construction copies the input; views borrow
    // this owner and expire when the value is collected or the owner dies.
    [[nodiscard]] std::optional<VjValue> make_bytes(std::span<const std::uint8_t> value,
                                                   std::string& error);
    [[nodiscard]] std::optional<std::span<const std::uint8_t>> bytes_view(
        VjValue value, std::string& error) const;
    // Optional scalar slots use canonical Null or an immutable, exact-kind box.
    // The box preserves every payload bit and is traced as an opaque leaf.
    [[nodiscard]] std::optional<VjValue> make_optional_scalar(
        ValueKind scalar_kind, VjValue value, std::string& error);
    [[nodiscard]] std::optional<VjValue> optional_scalar_value(
        ValueKind scalar_kind, VjValue optional, std::string& error) const;
    [[nodiscard]] std::optional<VjValue> make_array(std::span<const VjValue> values,
                                                     std::string& error);
    [[nodiscard]] std::optional<VjValue> make_object(std::string& error);

    // Layouts are immutable, owned and store-local. Nested records can name an
    // earlier layout or the layout being registered (for recursive fields).
    [[nodiscard]] std::optional<std::uint32_t> register_record_layout(
        std::span<const ValueType> fields, std::string& error);
    // Batch references may name any layout in the batch. Validation and all
    // allocations complete before publishing any layout.
    [[nodiscard]] std::optional<std::vector<std::uint32_t>> register_record_layouts(
        std::span<const std::vector<ValueType>> layouts, std::string& error);
    [[nodiscard]] std::size_t aggregate_layout_count() const noexcept;
    [[nodiscard]] std::optional<std::uint32_t> aggregate_layout(
        VjValue value, std::string& error) const;
    [[nodiscard]] std::optional<ValueType> array_element_type(std::uint32_t layout) const noexcept;
    [[nodiscard]] bool array_layout_matches(std::uint32_t layout, ValueType element,
        std::optional<std::size_t> fixed_length = std::nullopt) const noexcept;
    [[nodiscard]] std::optional<std::vector<std::uint32_t>> register_aggregate_layouts(
        std::span<const AggregateLayout> layouts, std::string& error);
    // One serialized layout lease excludes other layout registration. Existing
    // values/layouts remain usable; provisional IDs cannot construct values.
    // The store's implementation outlives the lease. Heap allocation/collection
    // exclusion belongs to the enclosing product publication transaction.
    class PreparedAggregateLayouts final {
        friend class ValueStore;
        struct State;
        std::unique_ptr<State> state_;
        explicit PreparedAggregateLayouts(std::unique_ptr<State> state) noexcept;
    public:
        ~PreparedAggregateLayouts();
        PreparedAggregateLayouts(const PreparedAggregateLayouts&) = delete;
        PreparedAggregateLayouts& operator=(const PreparedAggregateLayouts&) = delete;
        [[nodiscard]] std::span<const std::uint32_t> identities() const noexcept;
        // Reserved publication only; no allocations, callbacks or execution.
        // A committed predecessor cannot unlock a later pending admission.
        void commit() noexcept;
    };
    [[nodiscard]] std::unique_ptr<PreparedAggregateLayouts> prepare_aggregate_layouts(
        std::span<const AggregateLayout> layouts, std::string& error);
    [[nodiscard]] std::optional<VjValue> make_typed_array(
        std::uint32_t layout, std::span<const VjValue> values, std::string& error);
    [[nodiscard]] std::optional<std::uint32_t> array_layout(
        VjValue array, std::string& error) const;
    // Immutable checked variants. Payload absence is distinct from Null payload.
    [[nodiscard]] std::optional<VjValue> make_variant(std::uint32_t layout,
        std::int64_t tag, std::optional<VjValue> payload, std::string& error);
    [[nodiscard]] std::optional<std::int64_t> variant_tag(VjValue value,
        std::uint32_t layout, std::string& error) const;
    [[nodiscard]] std::optional<VjValue> variant_payload(VjValue value,
        std::uint32_t layout, std::int64_t expected_tag, std::string& error);
    // Publish only fully initialized records; failed construction publishes none.
    [[nodiscard]] std::optional<VjValue> make_record(
        std::uint32_t layout, std::span<const VjValue> fields, std::string& error);
    [[nodiscard]] std::optional<VjValue> record_get(
        VjValue record, std::uint32_t layout, std::size_t field, std::string& error);
    // Read-only host inspection borrows an existing value without creating a
    // language value-semantic copy. Keep its parent rooted; never mutate or
    // publish an aggregate borrowed this way into source execution.
    [[nodiscard]] std::optional<VjValue> inspect_record_field(
        VjValue record, std::uint32_t layout, std::size_t field, std::string& error) const;
    [[nodiscard]] std::optional<VjValue> inspect_array_element(
        VjValue array, std::size_t index, std::string& error) const;
    [[nodiscard]] std::optional<std::uint32_t> record_layout(
        VjValue record, std::string& error) const;
    [[nodiscard]] bool record_set(
        VjValue& record, std::uint32_t layout, std::size_t field,
        VjValue value, std::string& error);

    [[nodiscard]] std::optional<VjValue> make_native_record(
        std::uint32_t layout, std::span<const VjValue> fields,
        std::shared_ptr<NativeResource> resource, std::string& error);
    [[nodiscard]] std::shared_ptr<NativeResource> native_resource(
        VjValue record, std::uint32_t kind, std::string& error) const;

    // Published heap values are immutable. Copying validates and shares identity;
    // setters prepare a new version and replace the caller's slot on success.
    [[nodiscard]] std::optional<VjValue> copy_value(VjValue value, std::string& error);

    [[nodiscard]] std::optional<std::size_t> array_length(VjValue array,
                                                           std::string& error) const;
    [[nodiscard]] std::optional<VjValue> array_get(VjValue array, std::size_t index,
                                                    std::string& error);
    [[nodiscard]] bool array_append(VjValue& array, VjValue value, std::string& error);
    [[nodiscard]] bool array_extend(VjValue& array, VjValue source, std::string& error);
    [[nodiscard]] bool array_set(VjValue& array, std::size_t index, VjValue value,
                                 std::string& error);

    [[nodiscard]] std::optional<VjValue> object_get(VjValue object,
                                                     std::string_view key,
                                                     std::string& error);
    [[nodiscard]] bool object_set(VjValue& object, std::string_view key, VjValue value,
                                  std::string& error);
    [[nodiscard]] std::optional<std::string_view> string_view(VjValue value,
                                                               std::string& error) const;

    // Compare owned byte content after validating both string handles. Invalid
    // values fail even when their payload bits happen to be identical.
    [[nodiscard]] std::optional<VjValue> concatenate_strings(VjValue left, VjValue right,
                                                          std::string& error);

    [[nodiscard]] std::optional<bool> strings_equal(VjValue left, VjValue right,
                                                   std::string& error) const;

    // Collection is explicit so each strategy can publish its own live slot
    // map at the same safepoints. Handles are stable until collected.
    // Trace without reclaiming or changing mark state. Output includes reachable
    // heap handles and non-heap children for an execution-owned coordinator.
    // Failure preserves both the store and the caller's previous output.
    [[nodiscard]] bool trace_reachable(std::span<const VjValue> roots,
        std::vector<VjValue>& reachable, std::string& error) const;
    [[nodiscard]] bool trace_root_sources(const RootSource* roots,
        std::vector<VjValue>& reachable, std::string& error) const;
    // Coordinator protocol: trace every domain, prepare every domain, then
    // sweep without intervening allocation or mutation of the object graph.
    [[nodiscard]] bool prepare_collection(std::string& error);
    // The caller supplies the complete reachable heap set from trace_reachable.
    // Invalid handles or insufficient preparation fail before any reclamation.
    [[nodiscard]] bool sweep_traced(std::span<const VjValue> reachable) noexcept;
    [[nodiscard]] bool collect(std::span<const VjValue> roots, std::string& error);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool value_flow_profile_enabled_ = false;
};

} // namespace vj::engine::cpp

#endif
