#include "vj/value_store.hpp"
#include "vj/root_source.hpp"
#include "value_store_generation.hpp"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <unordered_set>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
#include <type_traits>

namespace vj::engine::cpp {
namespace {

enum class HeapKind : std::uint8_t { String, Array, Object, Record, Bytes, OptionalScalar, Variant };

struct ValueFlowProfile {
    std::string path;
    ValueFlowCounts counts;
    void add(std::uint64_t& counter, std::uint64_t amount = 1) noexcept {
        if (amount > std::numeric_limits<std::uint64_t>::max() - counter) {
            counter = std::numeric_limits<std::uint64_t>::max();
            counts.saturated = true;
        } else counter += amount;
    }
    void flush(std::uint32_t owner, std::uint64_t total_allocations) const noexcept {
        static std::mutex output_mutex;
        try {
            std::lock_guard lock(output_mutex);
            FILE* file = std::fopen(path.c_str(), "a");
            if (!file) {
                std::fprintf(stderr, "C++ value-flow profile output could not be opened\n");
                return;
            }
            bool failed = false;
            const auto print = [&](const char* format, auto... arguments) {
                if constexpr (sizeof...(arguments) == 0) {
                    if (std::fputs(format, file) == EOF) failed = true;
                } else if (std::fprintf(file, format, arguments...) < 0) failed = true;
            };
            print("{\"schema\":1,\"arena\":%u,\"totalLogicalAllocations\":%llu,\"saturated\":%s,\"allocationKinds\":[",
                owner, static_cast<unsigned long long>(total_allocations), counts.saturated ? "true" : "false");
            const auto emit_array = [&](const auto& values) {
                for (std::size_t i = 0; i < values.size(); ++i)
                    print("%s%llu", i ? "," : "", static_cast<unsigned long long>(values[i]));
            };
            emit_array(counts.allocations);
            print("],\"copyKinds\":["); emit_array(counts.copies);
            print("],\"backingDetachments\":["); emit_array(counts.detachments);
            print("],\"rejectedCopyHandles\":%llu,\"primitives\":[",
                static_cast<unsigned long long>(counts.rejected_copy_handles));
            bool first = true;
            for (std::size_t family = 0; family < 2; ++family)
                for (std::size_t op = 1; op <= 8; ++op) {
                    print("%s{\"family\":%zu,\"operation\":%zu,\"calls\":%llu,\"failures\":%llu,\"logicalAllocations\":%llu}",
                        first ? "" : ",", family, op,
                        static_cast<unsigned long long>(counts.primitive_calls[family][op]),
                        static_cast<unsigned long long>(counts.primitive_failures[family][op]),
                        static_cast<unsigned long long>(counts.primitive_allocations[family][op]));
                    first = false;
                }
            print("]}\n");
            if (std::fclose(file) != 0) failed = true;
            if (failed) std::fprintf(stderr, "C++ value-flow profile output write or close failed\n");
        } catch (...) {
            std::fprintf(stderr, "C++ value-flow profile output failed\n");
        }
    }
};

struct OptionalScalarData { ValueKind kind; VjValue value; };
struct VariantData { std::uint32_t layout; std::int64_t tag; std::optional<VjValue> payload; };
using BytesData = std::vector<std::uint8_t>;
// Published arrays share immutable versions. Only a private new version can
// edit a uniquely held node; sharing any version makes its path non-unique.
class ArrayData {
    struct Node {};
    struct Leaf : Node { std::vector<VjValue> values; };
    struct Branch : Node { std::vector<std::shared_ptr<Node>> children; };
    std::shared_ptr<Node> root_;
    std::size_t size_ = 0;
    unsigned depth_ = 0;

    static void write(std::shared_ptr<Node>& node, unsigned depth,
        std::size_t index, VjValue value) {
        if (depth == 0) {
            if (!node) node = std::make_shared<Leaf>();
            else if (node.use_count() != 1) node = std::make_shared<Leaf>(*static_cast<const Leaf*>(node.get()));
            auto& values = static_cast<Leaf*>(node.get())->values;
            const auto slot = index & 31;
            if (slot == values.size()) values.push_back(value);
            else values.at(slot) = value;
            return;
        }
        if (!node) node = std::make_shared<Branch>();
        else if (node.use_count() != 1) node = std::make_shared<Branch>(*static_cast<const Branch*>(node.get()));
        auto& children = static_cast<Branch*>(node.get())->children;
        const auto slot = (index >> (depth * 5)) & 31;
        if (slot == children.size()) children.emplace_back();
        write(children.at(slot), depth - 1, index, value);
    }
    static void append_values(const Node* node, unsigned depth, std::vector<VjValue>& output) {
        if (!node) return;
        if (depth == 0) {
            const auto& values = static_cast<const Leaf*>(node)->values;
            output.insert(output.end(), values.begin(), values.end());
        } else {
            for (const auto& child : static_cast<const Branch*>(node)->children)
                append_values(child.get(), depth - 1, output);
        }
    }
public:
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] const VjValue& operator[](std::size_t index) const {
        const Node* node = root_.get();
        for (unsigned depth = depth_; depth; --depth)
            node = static_cast<const Branch*>(node)->children.at((index >> (depth * 5)) & 31).get();
        return static_cast<const Leaf*>(node)->values.at(index & 31);
    }
    void set(std::size_t index, VjValue value) {
        if (index >= size_) throw std::out_of_range("persistent array index");
        write(root_, depth_, index, value);
    }
    void push_back(VjValue value) {
        if (size_ == std::numeric_limits<std::size_t>::max()) throw std::length_error("persistent array length");
        const unsigned bits = (depth_ + 1) * 5;
        if (bits < std::numeric_limits<std::size_t>::digits && size_ == (std::size_t{1} << bits)) {
            auto root = std::make_shared<Branch>();
            root->children.push_back(root_);
            root_ = std::move(root);
            ++depth_;
        }
        write(root_, depth_, size_, value);
        ++size_;
    }
    void append_to(std::vector<VjValue>& output) const { append_values(root_.get(), depth_, output); }
};
using ObjectData = std::unordered_map<std::string, VjValue>;
struct RecordData {
    std::uint32_t layout;
    std::vector<VjValue> fields;
    std::shared_ptr<NativeResource> resource;
};
using HeapData = std::variant<std::string, std::shared_ptr<ArrayData>,
    std::shared_ptr<ObjectData>, std::shared_ptr<RecordData>, BytesData, OptionalScalarData, VariantData>;

struct HeapEntry {
    std::uint32_t generation = 1;
    bool marked = false;
    bool live = false;
    bool retired = false;
    HeapKind kind = HeapKind::String;
    std::uint32_t array_layout = 0;
    HeapData data = std::string{};
};

std::uint64_t make_handle(std::uint32_t index, std::uint32_t generation) {
    return (static_cast<std::uint64_t>(generation) << 32) |
           (static_cast<std::uint64_t>(index) + 1);
}

std::uint32_t handle_index(std::uint64_t handle) {
    return static_cast<std::uint32_t>(handle) - 1;
}

std::uint32_t handle_generation(std::uint64_t handle) {
    return static_cast<std::uint32_t>(handle >> 32);
}

void set_error(std::string& error, std::string_view message) {
    error.assign(message);
}

std::mutex& arena_ids_mutex() {
    static std::mutex mutex;
    return mutex;
}

std::unordered_set<std::uint32_t>& live_arena_ids() {
    static std::unordered_set<std::uint32_t> ids;
    return ids;
}

std::uint64_t& next_arena_id() {
    static std::uint64_t next = 1;
    return next;
}

bool register_arena_id(std::uint32_t id) {
    std::lock_guard lock(arena_ids_mutex());
    if (!live_arena_ids().insert(id).second) return false;
    next_arena_id() = std::max(next_arena_id(), static_cast<std::uint64_t>(id) + 1);
    return true;
}

std::uint32_t allocate_arena_id() {
    std::lock_guard lock(arena_ids_mutex());
    auto& next_id = next_arena_id();
    while (next_id <= std::numeric_limits<std::uint32_t>::max()) {
        const auto id = static_cast<std::uint32_t>(next_id++);
        if (live_arena_ids().insert(id).second) return id;
    }
    throw std::overflow_error("C++ value-store owner identities exhausted");
}

void unregister_arena_id(std::uint32_t id) noexcept {
    std::lock_guard lock(arena_ids_mutex());
    live_arena_ids().erase(id);
}

} // namespace

struct ValueStore::Impl {
    explicit Impl(std::uint32_t id) : owner_id(id) {
        const char* path = std::getenv("VJ_CPP_VALUE_FLOW_PROFILE_FILE");
        if (path && path[0]) {
            flow = std::make_unique<ValueFlowProfile>();
            flow->path = path;
        }
    }
    ~Impl() {
        if (flow) flow->flush(owner_id, allocations);
        unregister_arena_id(owner_id);
    }
    std::unique_ptr<ValueFlowProfile> flow;

    std::uint32_t owner_id;
    std::uint64_t allocations = 0;
    std::uint64_t live_allocations = 0;
    void* callable_context = nullptr;
    ValueStore::CallableValidator callable_validator = nullptr;
    std::deque<HeapEntry> entries;
    std::vector<std::uint32_t> free_entries;
    std::vector<AggregateLayout> layouts;
    bool preparing_layouts = false;

    HeapEntry* resolve(VjValue value, std::string& error) {
        if (value.tag != VJ_VALUE_HEAP_HANDLE || value.auxiliary != owner_id ||
            value.payload == 0) {
            set_error(error, "value is not a handle owned by this C++ value store");
            return nullptr;
        }
        const std::uint32_t index = handle_index(value.payload);
        if (index >= entries.size()) {
            set_error(error, "value handle index is outside this C++ value store");
            return nullptr;
        }
        HeapEntry& entry = entries[index];
        if (!entry.live || entry.generation != handle_generation(value.payload)) {
            set_error(error, "value handle is stale");
            return nullptr;
        }
        return &entry;
    }

    const HeapEntry* resolve(VjValue value, std::string& error) const {
        return const_cast<Impl*>(this)->resolve(value, error);
    }

    VjValue allocate(HeapKind kind, HeapData data, std::uint32_t array_layout = 0) {
        std::uint32_t index;
        if (free_entries.empty()) {
            if (entries.size() >= std::numeric_limits<std::uint32_t>::max() - 1) {
                throw std::bad_alloc();
            }
            index = static_cast<std::uint32_t>(entries.size());
            entries.emplace_back();
        } else {
            index = free_entries.back();
            free_entries.pop_back();
        }
        HeapEntry& entry = entries[index];
        assert(!entry.live && !entry.retired);
        entry.live = true;
        entry.marked = false;
        entry.kind = kind;
        entry.array_layout = array_layout;
        entry.data = std::move(data);
        if (allocations != std::numeric_limits<std::uint64_t>::max()) ++allocations;
        if (live_allocations != std::numeric_limits<std::uint64_t>::max()) ++live_allocations;
        if (flow) {
            flow->add(flow->counts.allocations[static_cast<std::size_t>(kind)]);
            if (allocations == std::numeric_limits<std::uint64_t>::max()) flow->counts.saturated = true;
        }
        return VjValue{VJ_VALUE_HEAP_HANDLE, owner_id,
                       make_handle(index, entry.generation)};
    }

    std::optional<VjValue> copy(VjValue value, std::string& error) {
        if (value.tag != VJ_VALUE_HEAP_HANDLE) {
            if (flow) flow->add(flow->counts.copies[0]);
            return value;
        }
        HeapEntry* entry = resolve(value, error);
        if (!entry) {
            if (flow) flow->add(flow->counts.rejected_copy_handles);
            return std::nullopt;
        }
        if (flow) flow->add(flow->counts.copies[1 + static_cast<std::size_t>(entry->kind)]);
        return value;
    }

    bool matches_value(VjValue value, ValueType type, std::string& error) const {
        if ((type.kind == ValueKind::NullableString || type.kind == ValueKind::NullableBytes ||
             type.kind == ValueKind::NullableRecord || type.kind == ValueKind::NullableArray ||
             type.kind == ValueKind::NullableBool || type.kind == ValueKind::NullableInt ||
             type.kind == ValueKind::NullableFloat || type.kind == ValueKind::NullableVariant) &&
            value.tag == VJ_VALUE_NULL && value.auxiliary == 0 && value.payload == 0)
            return true;
        switch (type.kind) {
        case ValueKind::Any:
            break;
        case ValueKind::Variant: case ValueKind::NullableVariant: {
            const auto* entry = resolve(value, error);
            if (!entry) return false;
            if (entry->kind == HeapKind::Variant && std::get<VariantData>(entry->data).layout == type.layout) return true;
            break;
        }
        case ValueKind::Function:
            if (type.signature != 0 && value.tag == VJ_VALUE_FUNCTION_ID &&
                callable_context && callable_validator && callable_validator(callable_context, value, type.signature))
                return true;
            break;
        case ValueKind::Bool:
            if (value.tag == VJ_VALUE_BOOL && value.auxiliary == 0 && value.payload <= 1)
                return true;
            break;
        case ValueKind::Int:
            if (value.tag == VJ_VALUE_INT && value.auxiliary == 0) return true;
            break;
        case ValueKind::Float:
            if (value.tag == VJ_VALUE_FLOAT64 && value.auxiliary == 0) return true;
            break;
        case ValueKind::NullableBool: case ValueKind::NullableInt: case ValueKind::NullableFloat: {
            const auto* entry = resolve(value, error);
            if (!entry) return false;
            if (entry->kind != HeapKind::OptionalScalar) break;
            const auto expected = type.kind == ValueKind::NullableBool ? ValueKind::Bool :
                type.kind == ValueKind::NullableInt ? ValueKind::Int : ValueKind::Float;
            if (std::get<OptionalScalarData>(entry->data).kind == expected) return true;
            break;
        }
        case ValueKind::String: case ValueKind::NullableString:
        case ValueKind::Bytes: case ValueKind::NullableBytes:
        case ValueKind::Record: case ValueKind::NullableRecord:
        case ValueKind::Array: case ValueKind::NullableArray: {
            const auto* entry = resolve(value, error);
            if (!entry) return false;
            if (type.kind == ValueKind::String || type.kind == ValueKind::NullableString) {
                if (entry->kind == HeapKind::String) return true;
            } else if (type.kind == ValueKind::Bytes || type.kind == ValueKind::NullableBytes) {
                if (entry->kind == HeapKind::Bytes) return true;
            } else if (type.kind == ValueKind::Array || type.kind == ValueKind::NullableArray) {
                if (entry->kind == HeapKind::Array && entry->array_layout == type.layout) return true;
            } else if (entry->kind == HeapKind::Record &&
                       std::get<std::shared_ptr<RecordData>>(entry->data)->layout == type.layout) {
                return true;
            }
            break;
        }
        }
        set_error(error, "C++ value does not match its declared descriptor");
        return false;
    }

    HeapEntry* resolve_record(VjValue value, std::uint32_t layout,
                              std::size_t field, std::string& error) {
        auto* entry = resolve(value, error);
        if (!entry) return nullptr;
        if (entry->kind != HeapKind::Record || layout == 0 || layout > layouts.size()) {
            set_error(error, "C++ value is not a record of a registered layout");
            return nullptr;
        }
        const auto& data = *std::get<std::shared_ptr<RecordData>>(entry->data);
        if (data.layout != layout) {
            set_error(error, "C++ record layout identity does not match");
            return nullptr;
        }
        if (field >= data.fields.size()) {
            set_error(error, "C++ record field index is out of bounds");
            return nullptr;
        }
        return entry;
    }


};

ArenaIdentity::ArenaIdentity() : id_(allocate_arena_id()) {}
ArenaIdentity::~ArenaIdentity() { unregister_arena_id(id_); }

ValueStore::ValueStore() {
    const auto id = allocate_arena_id();
    try {
        impl_ = std::make_unique<Impl>(id);
        value_flow_profile_enabled_ = impl_->flow != nullptr;
    } catch (...) {
        unregister_arena_id(id);
        throw;
    }
}

ValueStore::ValueStore(std::uint32_t arena_id) {
    if (arena_id == 0) throw std::invalid_argument("C++ value-store arena id must be nonzero");
    if (!register_arena_id(arena_id)) {
        throw std::invalid_argument("C++ value-store arena id is already in use");
    }
    try {
        impl_ = std::make_unique<Impl>(arena_id);
        value_flow_profile_enabled_ = impl_->flow != nullptr;
    } catch (...) {
        unregister_arena_id(arena_id);
        throw;
    }
}

ValueStore::~ValueStore() = default;
ValueStore::ValueStore(ValueStore&&) noexcept = default;
ValueStore& ValueStore::operator=(ValueStore&&) noexcept = default;

std::optional<ValueFlowCounts> ValueStore::value_flow_counts() const noexcept {
    if (!impl_ || !impl_->flow) return std::nullopt;
    return impl_->flow->counts;
}

void ValueStore::record_primitive_flow(bool array, std::uint32_t operation,
    std::uint64_t allocations_before, bool succeeded) noexcept {
    if (!impl_ || !impl_->flow || operation == 0 || operation >= 8) return;
    auto& flow = *impl_->flow;
    const auto family = array ? 1U : 0U;
    flow.add(flow.counts.primitive_calls[family][operation]);
    if (!succeeded) flow.add(flow.counts.primitive_failures[family][operation]);
    if (impl_->allocations < allocations_before ||
        impl_->allocations == std::numeric_limits<std::uint64_t>::max()) flow.counts.saturated = true;
    else flow.add(flow.counts.primitive_allocations[family][operation], impl_->allocations - allocations_before);
}

std::uint32_t ValueStore::arena_id() const noexcept {
    return impl_ ? impl_->owner_id : 0;
}

std::uint64_t ValueStore::allocation_count() const noexcept {
    return impl_ ? impl_->allocations : 0;
}

std::uint64_t ValueStore::live_allocation_count() const noexcept {
    return impl_ ? impl_->live_allocations : 0;
}

bool ValueStore::bind_callable_validator(void* context, CallableValidator validator,
    std::string& error) {
    if (!impl_ || !context || !validator || impl_->callable_validator) {
        set_error(error, "C++ callable validator owner is invalid or already bound");
        return false;
    }
    impl_->callable_context = context;
    impl_->callable_validator = validator;
    return true;
}

void ValueStore::invalidate_callable_validator(void* context) noexcept {
    if (impl_ && impl_->callable_context == context) impl_->callable_context = nullptr;
}

std::optional<VjValue> ValueStore::make_string(std::string_view value, std::string& error) {
    try {
        return impl_->allocate(HeapKind::String, std::string(value));
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while creating a C++ string");
        return std::nullopt;
    }
}

std::optional<VjValue> ValueStore::make_bytes(std::span<const std::uint8_t> value,
                                           std::string& error) {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    try {
        BytesData bytes;
        if (!value.empty()) bytes.assign(value.begin(), value.end());
        return impl_->allocate(HeapKind::Bytes, std::move(bytes));
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while creating C++ bytes");
        return std::nullopt;
    } catch (const std::length_error&) {
        set_error(error, "C++ byte buffer exceeds the storage limit");
        return std::nullopt;
    }
}

std::optional<std::span<const std::uint8_t>> ValueStore::bytes_view(
    VjValue value, std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const auto* entry = impl_->resolve(value, error);
    if (!entry) return std::nullopt;
    if (entry->kind != HeapKind::Bytes) {
        set_error(error, "C++ value is not a byte buffer");
        return std::nullopt;
    }
    const auto& bytes = std::get<BytesData>(entry->data);
    return std::span<const std::uint8_t>(bytes);
}

std::optional<VjValue> ValueStore::make_optional_scalar(
    ValueKind kind, VjValue value, std::string& error) {
    error.clear();
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    if (kind != ValueKind::Bool && kind != ValueKind::Int && kind != ValueKind::Float) {
        set_error(error, "C++ optional scalar requires Bool, Int, or Float");
        return std::nullopt;
    }
    if (value.tag == VJ_VALUE_NULL && value.auxiliary == 0 && value.payload == 0) return value;
    if (!impl_->matches_value(value, {kind}, error)) return std::nullopt;
    try {
        return impl_->allocate(HeapKind::OptionalScalar, OptionalScalarData{kind, value});
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while creating a C++ optional scalar");
        return std::nullopt;
    }
}

std::optional<VjValue> ValueStore::optional_scalar_value(
    ValueKind kind, VjValue value, std::string& error) const {
    error.clear();
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    if (kind != ValueKind::Bool && kind != ValueKind::Int && kind != ValueKind::Float) {
        set_error(error, "C++ optional scalar requires Bool, Int, or Float");
        return std::nullopt;
    }
    if (value.tag == VJ_VALUE_NULL && value.auxiliary == 0 && value.payload == 0) return value;
    const auto* entry = impl_->resolve(value, error);
    if (!entry) return std::nullopt;
    if (entry->kind != HeapKind::OptionalScalar ||
        std::get<OptionalScalarData>(entry->data).kind != kind) {
        set_error(error, "C++ optional scalar inner type mismatch");
        return std::nullopt;
    }
    return std::get<OptionalScalarData>(entry->data).value;
}

std::optional<VjValue> ValueStore::make_array(std::span<const VjValue> values,
                                             std::string& error) {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    try {
        auto storage = std::make_shared<ArrayData>();
        for (VjValue value : values) {
            auto copied = impl_->copy(value, error);
            if (!copied) return std::nullopt;
            storage->push_back(*copied);
        }
        return impl_->allocate(HeapKind::Array, std::move(storage));
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while creating a C++ array");
        return std::nullopt;
    }
}

std::optional<VjValue> ValueStore::make_object(std::string& error) {
    try {
        return impl_->allocate(HeapKind::Object, std::make_shared<ObjectData>());
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while creating a C++ object");
        return std::nullopt;
    }
}

std::optional<std::uint32_t> ValueStore::register_record_layout(
    std::span<const ValueType> fields, std::string& error) {
    try {
        const std::vector<ValueType> layout(fields.begin(), fields.end());
        const auto identities = register_record_layouts(std::span(&layout, 1), error);
        if (!identities) return std::nullopt;
        return identities->front();
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while registering a C++ record layout");
        return std::nullopt;
    }
}

std::size_t ValueStore::aggregate_layout_count() const noexcept {
    return impl_ ? impl_->layouts.size() : 0;
}

std::optional<ValueType> ValueStore::array_element_type(std::uint32_t layout) const noexcept {
    if (!impl_ || layout == 0 || layout > impl_->layouts.size()) return std::nullopt;
    const auto& descriptor = impl_->layouts[layout - 1];
    if (descriptor.kind != AggregateKind::Array || descriptor.members.size() != 1) return std::nullopt;
    return descriptor.members[0];
}

bool ValueStore::array_layout_matches(std::uint32_t layout, ValueType element,
    std::optional<std::size_t> fixed_length) const noexcept {
    if (!impl_ || layout == 0 || layout > impl_->layouts.size()) return false;
    const auto& descriptor = impl_->layouts[layout - 1];
    return descriptor.kind == AggregateKind::Array && descriptor.members.size() == 1 &&
        descriptor.members[0].kind == element.kind && descriptor.members[0].layout == element.layout &&
        descriptor.members[0].signature == element.signature &&
        descriptor.fixed_length == fixed_length;
}

std::optional<std::vector<std::uint32_t>> ValueStore::register_record_layouts(
    std::span<const std::vector<ValueType>> records, std::string& error) {
    try {
        std::vector<AggregateLayout> layouts;
        layouts.reserve(records.size());
        for (const auto& fields : records) layouts.push_back({AggregateKind::Record, fields});
        return register_aggregate_layouts(layouts, error);
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while registering C++ record layouts");
        return std::nullopt;
    }
}

struct ValueStore::PreparedAggregateLayouts::State {
    Impl& owner;
    std::size_t base;
    std::vector<AggregateLayout> tail;
    std::vector<std::uint32_t> ids;
    bool committed = false;
    explicit State(Impl& impl) : owner(impl), base(impl.layouts.size()) {}
};

ValueStore::PreparedAggregateLayouts::PreparedAggregateLayouts(
    std::unique_ptr<State> state) noexcept : state_(std::move(state)) {}

ValueStore::PreparedAggregateLayouts::~PreparedAggregateLayouts() {
    if (!state_->committed) state_->owner.preparing_layouts = false;
}

std::span<const std::uint32_t> ValueStore::PreparedAggregateLayouts::identities() const noexcept {
    return state_->ids;
}

void ValueStore::PreparedAggregateLayouts::commit() noexcept {
    if (state_->committed) return;
    static_assert(std::is_nothrow_move_constructible_v<AggregateLayout>);
    auto& owner = state_->owner;
    assert(owner.preparing_layouts && owner.layouts.size() == state_->base);
    assert(owner.layouts.capacity() - owner.layouts.size() >= state_->tail.size());
    for (auto& row : state_->tail) owner.layouts.push_back(std::move(row));
    state_->committed = true;
    owner.preparing_layouts = false;
}

std::unique_ptr<ValueStore::PreparedAggregateLayouts> ValueStore::prepare_aggregate_layouts(
    std::span<const AggregateLayout> batch, std::string& error) {
    error.clear();
    const auto maximum = impl_ ? std::min<std::size_t>(UINT32_MAX, impl_->layouts.max_size()) : 0;
    if (!impl_ || impl_->preparing_layouts ||
        batch.size() > maximum - impl_->layouts.size()) {
        set_error(error, "C++ aggregate layout owner is unavailable, busy or exhausted");
        return nullptr;
    }
    const auto count = impl_->layouts.size() + batch.size();
    try {
        const auto valid_type = [&](ValueType type) {
            const bool record = type.kind == ValueKind::Record || type.kind == ValueKind::NullableRecord;
            const bool array = type.kind == ValueKind::Array || type.kind == ValueKind::NullableArray;
            const bool variant = type.kind == ValueKind::Variant || type.kind == ValueKind::NullableVariant;
            const bool aggregate = record || array || variant;
            const bool callable = type.kind == ValueKind::Function;
            if (type.kind > ValueKind::NullableVariant ||
                (callable ? type.signature == 0 : type.signature != 0) ||
                (aggregate ? type.layout == 0 || type.layout > count : type.layout != 0)) {
                set_error(error, "C++ aggregate layout contains an invalid member type"); return false;
            }
            if (aggregate) {
                const auto kind = type.layout <= impl_->layouts.size()
                    ? impl_->layouts[type.layout - 1].kind : batch[type.layout - impl_->layouts.size() - 1].kind;
                if (kind != (record ? AggregateKind::Record : array ? AggregateKind::Array : AggregateKind::Variant)) {
                    set_error(error, "C++ aggregate reference kind does not match its layout"); return false;
                }
            }
            return true;
        };
        for (const auto& row : batch) {
            if (row.kind > AggregateKind::Variant ||
                (row.kind == AggregateKind::Array && row.members.size() != 1) ||
                (row.kind != AggregateKind::Array && row.fixed_length) ||
                (row.kind == AggregateKind::Variant ? !row.members.empty() : !row.alternatives.empty())) {
                set_error(error, "C++ aggregate layout has an invalid kind or element count"); return nullptr;
            }
            for (const auto type : row.members) if (!valid_type(type)) return nullptr;
            std::unordered_set<std::int64_t> tags;
            for (const auto& alternative : row.alternatives) {
                if (!tags.insert(alternative.tag).second) {
                    set_error(error, "C++ variant layout has duplicate discriminants"); return nullptr;
                }
                if (alternative.payload && !valid_type(*alternative.payload)) return nullptr;
            }
        }
        auto state = std::make_unique<PreparedAggregateLayouts::State>(*impl_);
        state->tail.assign(batch.begin(), batch.end());
        state->ids.reserve(batch.size());
        for (std::size_t index = 0; index < batch.size(); ++index)
            state->ids.push_back(static_cast<std::uint32_t>(impl_->layouts.size() + index + 1));
        if (count > impl_->layouts.capacity()) {
            const auto grown = impl_->layouts.capacity() <= maximum / 2
                ? impl_->layouts.capacity() * 2 : maximum;
            impl_->layouts.reserve(std::max(count, grown));
        }
        auto prepared = std::unique_ptr<PreparedAggregateLayouts>(
            new PreparedAggregateLayouts(std::move(state)));
        impl_->preparing_layouts = true;
        return prepared;
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while preparing C++ aggregate layouts");
        return nullptr;
    }
}

std::optional<std::vector<std::uint32_t>> ValueStore::register_aggregate_layouts(
    std::span<const AggregateLayout> batch, std::string& error) {
    auto prepared = prepare_aggregate_layouts(batch, error);
    if (!prepared) return std::nullopt;
    try {
        const auto ids = prepared->identities();
        std::vector<std::uint32_t> result(ids.begin(), ids.end());
        prepared->commit();
        return result;
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while registering C++ aggregate layouts");
        return std::nullopt;
    }
}

std::optional<VjValue> ValueStore::make_typed_array(std::uint32_t layout,
    std::span<const VjValue> values, std::string& error) {
    if (!impl_ || layout == 0 || layout > impl_->layouts.size() ||
        impl_->layouts[layout - 1].kind != AggregateKind::Array) {
        set_error(error, "C++ typed array requires a registered Array layout");
        return std::nullopt;
    }
    const auto& descriptor = impl_->layouts[layout - 1];
    if (descriptor.fixed_length && values.size() != *descriptor.fixed_length) {
        set_error(error, "C++ fixed array construction length mismatch");
        return std::nullopt;
    }
    const auto element = descriptor.members[0];
    for (const auto value : values)
        if (!impl_->matches_value(value, element, error)) return std::nullopt;
    try {
        auto storage = std::make_shared<ArrayData>();
        for (const auto value : values) {
            const auto copied = impl_->copy(value, error);
            if (!copied) return std::nullopt;
            storage->push_back(*copied);
        }
        return impl_->allocate(HeapKind::Array, std::move(storage), layout);
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while creating a C++ typed array");
        return std::nullopt;
    }
}

std::optional<std::uint32_t> ValueStore::array_layout(VjValue array, std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const auto* entry = impl_->resolve(array, error);
    if (!entry || entry->kind != HeapKind::Array || entry->array_layout == 0) {
        if (entry) set_error(error, "C++ value is not a typed array");
        return std::nullopt;
    }
    return entry->array_layout;
}

std::optional<std::uint32_t> ValueStore::aggregate_layout(VjValue value, std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const auto* entry = impl_->resolve(value, error);
    if (!entry) return std::nullopt;
    if (entry->kind == HeapKind::Array && entry->array_layout != 0) return entry->array_layout;
    if (entry->kind == HeapKind::Record) return std::get<std::shared_ptr<RecordData>>(entry->data)->layout;
    if (entry->kind == HeapKind::Variant) return std::get<VariantData>(entry->data).layout;
    set_error(error, "C++ value has no checked aggregate layout");
    return std::nullopt;
}

std::optional<VjValue> ValueStore::make_variant(std::uint32_t layout,
    std::int64_t tag, std::optional<VjValue> payload, std::string& error) {
    if (!impl_ || layout == 0 || layout > impl_->layouts.size() ||
        impl_->layouts[layout-1].kind != AggregateKind::Variant) {
        set_error(error, "C++ variant construction requires a registered schema"); return std::nullopt;
    }
    const auto& alternatives = impl_->layouts[layout-1].alternatives;
    const auto alternative = std::find_if(alternatives.begin(), alternatives.end(),
        [tag](const auto& item){ return item.tag == tag; });
    if (alternative == alternatives.end() || alternative->payload.has_value() != payload.has_value()) {
        set_error(error, "C++ variant tag or payload presence does not match its schema"); return std::nullopt;
    }
    if (payload && !impl_->matches_value(*payload, *alternative->payload, error)) return std::nullopt;
    try {
        if (payload) { payload = impl_->copy(*payload, error); if (!payload) return std::nullopt; }
        return impl_->allocate(HeapKind::Variant, VariantData{layout,tag,payload});
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory constructing a C++ variant"); return std::nullopt;
    }
}
std::optional<std::int64_t> ValueStore::variant_tag(VjValue value,
    std::uint32_t layout, std::string& error) const {
    if (!impl_) { set_error(error, "C++ value store has been moved from"); return std::nullopt; }
    const auto* entry = impl_->resolve(value,error); if (!entry) return std::nullopt;
    if (entry->kind != HeapKind::Variant || std::get<VariantData>(entry->data).layout != layout) {
        set_error(error, "C++ value does not match its variant schema"); return std::nullopt;
    }
    return std::get<VariantData>(entry->data).tag;
}
std::optional<VjValue> ValueStore::variant_payload(VjValue value,
    std::uint32_t layout, std::int64_t expected_tag, std::string& error) {
    const auto tag = variant_tag(value,layout,error); if (!tag) return std::nullopt;
    const auto* entry = impl_->resolve(value,error);
    const auto payload = std::get<VariantData>(entry->data).payload;
    if (*tag != expected_tag || !payload) {
        set_error(error, "C++ variant payload extraction requires its active payload tag"); return std::nullopt;
    }
    return impl_->copy(*payload,error);
}

std::optional<VjValue> ValueStore::make_record(
    std::uint32_t layout, std::span<const VjValue> fields, std::string& error) {
    if (!impl_ || layout == 0 || layout > impl_->layouts.size() ||
        impl_->layouts[layout - 1].kind != AggregateKind::Record) {
        set_error(error, "C++ record construction requires a registered record layout: " + std::to_string(layout));
        return std::nullopt;
    }
    const auto& types = impl_->layouts[layout - 1].members;
    if (fields.size() != types.size()) {
        set_error(error, "C++ record construction requires every declared field");
        return std::nullopt;
    }
    for (std::size_t index = 0; index < fields.size(); ++index)
        if (!impl_->matches_value(fields[index], types[index], error)) return std::nullopt;
    try {
        auto storage = std::make_shared<RecordData>();
        storage->layout = layout;
        storage->fields.reserve(fields.size());
        for (const auto field : fields) {
            const auto copied = impl_->copy(field, error);
            if (!copied) return std::nullopt;
            storage->fields.push_back(*copied);
        }
        return impl_->allocate(HeapKind::Record, std::move(storage));
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while constructing a C++ record");
        return std::nullopt;
    }
}

std::optional<VjValue> ValueStore::record_get(
    VjValue record, std::uint32_t layout, std::size_t field, std::string& error) {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const auto* entry = impl_->resolve_record(record, layout, field, error);
    if (!entry) return std::nullopt;
    return impl_->copy(std::get<std::shared_ptr<RecordData>>(entry->data)->fields[field], error);
}

std::optional<VjValue> ValueStore::inspect_record_field(
    VjValue record, std::uint32_t layout, std::size_t field, std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const auto* entry = impl_->resolve_record(record, layout, field, error);
    if (!entry) return std::nullopt;
    return std::get<std::shared_ptr<RecordData>>(entry->data)->fields[field];
}

std::optional<VjValue> ValueStore::inspect_array_element(
    VjValue array, std::size_t index, std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const auto* entry = impl_->resolve(array, error);
    if (!entry) return std::nullopt;
    if (entry->kind != HeapKind::Array) {
        set_error(error, "C++ value is not an array");
        return std::nullopt;
    }
    const auto& values = *std::get<std::shared_ptr<ArrayData>>(entry->data);
    if (index >= values.size()) {
        set_error(error, "C++ array index is out of bounds");
        return std::nullopt;
    }
    return values[index];
}

std::optional<std::uint32_t> ValueStore::record_layout(VjValue record, std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const auto* entry = impl_->resolve(record, error);
    if (!entry) return std::nullopt;
    if (entry->kind != HeapKind::Record) {
        set_error(error, "C++ value is not a record");
        return std::nullopt;
    }
    return std::get<std::shared_ptr<RecordData>>(entry->data)->layout;
}

std::optional<VjValue> ValueStore::make_native_record(
    std::uint32_t layout, std::span<const VjValue> fields,
    std::shared_ptr<NativeResource> resource, std::string& error) {
    if (!resource || resource->kind() == 0) {
        set_error(error, "C++ native record requires a typed resource");
        return std::nullopt;
    }
    auto record = make_record(layout, fields, error);
    if (!record) return std::nullopt;
    auto* entry = impl_->resolve(*record, error);
    if (!entry) return std::nullopt;
    std::get<std::shared_ptr<RecordData>>(entry->data)->resource = std::move(resource);
    return record;
}

std::shared_ptr<NativeResource> ValueStore::native_resource(
    VjValue record, std::uint32_t kind, std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return {};
    }
    const auto* entry = impl_->resolve(record, error);
    if (!entry) return {};
    if (entry->kind == HeapKind::Record) {
        auto resource = std::get<std::shared_ptr<RecordData>>(entry->data)->resource;
        if (resource && kind != 0 && resource->kind() == kind) return resource;
    }
    set_error(error, "C++ record has no matching native capability");
    return {};
}

bool ValueStore::record_set(VjValue& record, std::uint32_t layout,
                           std::size_t field, VjValue value, std::string& error) {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return false;
    }
    auto* entry = impl_->resolve_record(record, layout, field, error);
    if (!entry || !impl_->matches_value(value, impl_->layouts[layout - 1].members[field], error))
        return false;
    if (std::get<std::shared_ptr<RecordData>>(entry->data)->resource) {
        set_error(error, "C++ native capability records are immutable");
        return false;
    }
    const auto copied = impl_->copy(value, error);
    if (!copied) return false;
    try {
        auto storage = std::make_shared<RecordData>(*std::get<std::shared_ptr<RecordData>>(entry->data));
        storage->fields[field] = *copied;
        record = impl_->allocate(HeapKind::Record, std::move(storage));
        return true;
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while updating a C++ record");
        return false;
    }
}

std::optional<VjValue> ValueStore::copy_value(VjValue value, std::string& error) {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    return impl_->copy(value, error);
}

std::optional<std::size_t> ValueStore::array_length(VjValue array,
                                                    std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const HeapEntry* entry = impl_->resolve(array, error);
    if (!entry) return std::nullopt;
    if (entry->kind != HeapKind::Array) {
        set_error(error, "C++ value is not an array");
        return std::nullopt;
    }
    return std::get<std::shared_ptr<ArrayData>>(entry->data)->size();
}

std::optional<VjValue> ValueStore::array_get(VjValue array, std::size_t index,
                                             std::string& error) {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    HeapEntry* entry = impl_->resolve(array, error);
    if (!entry) return std::nullopt;
    if (entry->kind != HeapKind::Array) {
        set_error(error, "C++ value is not an array");
        return std::nullopt;
    }
    const auto& values = *std::get<std::shared_ptr<ArrayData>>(entry->data);
    if (index >= values.size()) {
        set_error(error, "C++ array index is out of bounds");
        return std::nullopt;
    }
    return impl_->copy(values[index], error);
}

bool ValueStore::array_append(VjValue& array, VjValue value, std::string& error) {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return false;
    }
    HeapEntry* entry = impl_->resolve(array, error);
    if (!entry) return false;
    if (entry->kind != HeapKind::Array) {
        set_error(error, "C++ value is not an array");
        return false;
    }
    if (entry->array_layout != 0 && impl_->layouts[entry->array_layout - 1].fixed_length) {
        set_error(error, "C++ fixed array cannot change length");
        return false;
    }
    if (entry->array_layout != 0 && !impl_->matches_value(value,
        impl_->layouts[entry->array_layout - 1].members[0], error)) return false;
    auto copied = impl_->copy(value, error);
    if (!copied) return false;
    try {
        const auto layout = entry->array_layout;
        auto storage = std::make_shared<ArrayData>(*std::get<std::shared_ptr<ArrayData>>(entry->data));
        storage->push_back(*copied);
        array = impl_->allocate(HeapKind::Array, std::move(storage), layout);
        return true;
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while appending to a C++ array");
        return false;
    } catch (const std::length_error&) {
        set_error(error, "C++ array exceeds storage limits");
        return false;
    }
}

bool ValueStore::array_extend(VjValue& array, VjValue source, std::string& error) {
    if (!impl_) { set_error(error, "C++ value store has been moved from"); return false; }
    HeapEntry* destination = impl_->resolve(array, error);
    if (!destination) return false;
    HeapEntry* input = impl_->resolve(source, error);
    if (!input) return false;
    if (destination->kind != HeapKind::Array || input->kind != HeapKind::Array) {
        set_error(error, "C++ array extension requires array values"); return false;
    }
    if (destination->array_layout == 0 || input->array_layout != destination->array_layout) {
        set_error(error, "C++ array extension layout mismatch"); return false;
    }
    if (impl_->layouts[destination->array_layout - 1].fixed_length) {
        set_error(error, "C++ fixed array cannot change length"); return false;
    }
    try {
        auto storage = std::make_shared<ArrayData>(*std::get<std::shared_ptr<ArrayData>>(destination->data));
        std::vector<VjValue> values;
        std::get<std::shared_ptr<ArrayData>>(input->data)->append_to(values);
        for (const auto value : values) {
            auto copied = impl_->copy(value, error);
            if (!copied) return false;
            storage->push_back(*copied);
        }
        array = impl_->allocate(HeapKind::Array, std::move(storage), destination->array_layout);
        return true;
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while extending a C++ typed array"); return false;
    } catch (const std::length_error&) {
        set_error(error, "C++ array exceeds storage limits"); return false;
    }
}

bool ValueStore::array_set(VjValue& array, std::size_t index, VjValue value,
                           std::string& error) {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return false;
    }
    HeapEntry* entry = impl_->resolve(array, error);
    if (!entry) return false;
    if (entry->kind != HeapKind::Array) {
        set_error(error, "C++ value is not an array");
        return false;
    }
    if (index >= std::get<std::shared_ptr<ArrayData>>(entry->data)->size()) {
        set_error(error, "C++ array index is out of bounds");
        return false;
    }
    if (entry->array_layout != 0 && !impl_->matches_value(value,
        impl_->layouts[entry->array_layout - 1].members[0], error)) return false;
    auto copied = impl_->copy(value, error);
    if (!copied) return false;
    try {
        const auto layout = entry->array_layout;
        auto storage = std::make_shared<ArrayData>(*std::get<std::shared_ptr<ArrayData>>(entry->data));
        storage->set(index, *copied);
        array = impl_->allocate(HeapKind::Array, std::move(storage), layout);
        return true;
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while updating a C++ array");
        return false;
    }
}

std::optional<VjValue> ValueStore::object_get(VjValue object, std::string_view key,
                                              std::string& error) {
    HeapEntry* entry = impl_->resolve(object, error);
    if (!entry) return std::nullopt;
    if (entry->kind != HeapKind::Object) {
        set_error(error, "C++ value is not an object");
        return std::nullopt;
    }
    try {
        const auto& values = *std::get<std::shared_ptr<ObjectData>>(entry->data);
        const auto found = values.find(std::string(key));
        if (found == values.end()) {
            set_error(error, "C++ object field does not exist");
            return std::nullopt;
        }
        return impl_->copy(found->second, error);
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while looking up a C++ object field");
        return std::nullopt;
    }
}

bool ValueStore::object_set(VjValue& object, std::string_view key, VjValue value,
                            std::string& error) {
    HeapEntry* entry = impl_->resolve(object, error);
    if (!entry) return false;
    if (entry->kind != HeapKind::Object) {
        set_error(error, "C++ value is not an object");
        return false;
    }
    auto copied = impl_->copy(value, error);
    if (!copied) return false;
    try {
        auto storage = std::make_shared<ObjectData>(*std::get<std::shared_ptr<ObjectData>>(entry->data));
        storage->insert_or_assign(std::string(key), *copied);
        object = impl_->allocate(HeapKind::Object, std::move(storage));
        return true;
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while updating a C++ object");
        return false;
    }
}

std::optional<std::string_view> ValueStore::string_view(VjValue value,
                                                        std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const HeapEntry* entry = impl_->resolve(value, error);
    if (!entry) return std::nullopt;
    if (entry->kind != HeapKind::String) {
        set_error(error, "C++ value is not a string");
        return std::nullopt;
    }
    const std::string& text = std::get<std::string>(entry->data);
    return std::string_view(text.data(), text.size());
}

std::optional<VjValue> ValueStore::concatenate_strings(VjValue left, VjValue right,
                                                      std::string& error) {
    const auto left_text = string_view(left, error);
    if (!left_text) return std::nullopt;
    const auto right_text = string_view(right, error);
    if (!right_text) return std::nullopt;
    try {
        std::string combined;
        if (left_text->size() > combined.max_size() ||
            right_text->size() > combined.max_size() - left_text->size()) {
            set_error(error, "C++ string concatenation exceeds the string length limit");
            return std::nullopt;
        }
        combined.reserve(left_text->size() + right_text->size());
        combined.append(*left_text);
        combined.append(*right_text);
        // Materialize before publishing: allocation may relocate heap entries.
        return impl_->allocate(HeapKind::String, std::move(combined));
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while concatenating C++ strings");
        return std::nullopt;
    } catch (const std::length_error&) {
        set_error(error, "C++ string concatenation exceeds the string length limit");
        return std::nullopt;
    }
}

std::optional<bool> ValueStore::strings_equal(VjValue left, VjValue right,
                                              std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return std::nullopt;
    }
    const auto left_text = string_view(left, error);
    if (!left_text) return std::nullopt;
    const auto right_text = string_view(right, error);
    if (!right_text) return std::nullopt;
    return *left_text == *right_text;
}

bool ValueStore::trace_reachable(std::span<const VjValue> roots,
    std::vector<VjValue>& reachable, std::string& error) const {
    const RootSource source{nullptr, &roots, enumerate_root_span};
    return trace_root_sources(&source, reachable, error);
}

bool ValueStore::trace_root_sources(const RootSource* roots,
    std::vector<VjValue>& reachable, std::string& error) const {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return false;
    }
    try {
        std::vector<VjValue> worklist;
        if (!materialize_root_sources(roots, worklist, error)) return false;
        std::vector<VjValue> traced;
        std::vector<bool> visited(impl_->entries.size(), false);
        while (!worklist.empty()) {
            const VjValue value = worklist.back();
            worklist.pop_back();
            if (value.tag != VJ_VALUE_HEAP_HANDLE) {
                traced.push_back(value);
                continue;
            }
            if (value.auxiliary != impl_->owner_id || value.payload == 0) continue;
            const std::uint32_t index = handle_index(value.payload);
            if (index >= impl_->entries.size()) continue;
            const HeapEntry& entry = impl_->entries[index];
            if (!entry.live || entry.generation != handle_generation(value.payload) || visited[index]) continue;
            visited[index] = true;
            traced.push_back(value);
            if (entry.kind == HeapKind::Array) {
                std::get<std::shared_ptr<ArrayData>>(entry.data)->append_to(worklist);
            } else if (entry.kind == HeapKind::Record) {
                const auto& values = std::get<std::shared_ptr<RecordData>>(entry.data)->fields;
                worklist.insert(worklist.end(), values.begin(), values.end());
            } else if (entry.kind == HeapKind::Variant) {
                const auto payload = std::get<VariantData>(entry.data).payload;
                if (payload) worklist.push_back(*payload);
            } else if (entry.kind == HeapKind::Object) {
                const auto& values = *std::get<std::shared_ptr<ObjectData>>(entry.data);
                for (const auto& [key, child] : values) {
                    static_cast<void>(key);
                    worklist.push_back(child);
                }
            }
        }
        reachable.swap(traced);
        return true;
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while tracing C++ value-store roots");
        return false;
    }
}

bool ValueStore::prepare_collection(std::string& error) {
    if (!impl_) {
        set_error(error, "C++ value store has been moved from");
        return false;
    }
    try {
        // Every entry can appear at most once in the recycling list.
        impl_->free_entries.reserve(impl_->entries.size());
        return true;
    } catch (const std::bad_alloc&) {
        set_error(error, "out of memory while preparing C++ value-store collection");
        return false;
    }
}

bool ValueStore::sweep_traced(std::span<const VjValue> reachable) noexcept {
    if (!impl_ || impl_->free_entries.capacity() < impl_->entries.size()) return false;
    for (const VjValue value : reachable) {
        if (value.tag != VJ_VALUE_HEAP_HANDLE) continue;
        if (value.auxiliary != impl_->owner_id || value.payload == 0) return false;
        const auto index = handle_index(value.payload);
        if (index >= impl_->entries.size()) return false;
        const auto& entry = impl_->entries[index];
        if (!entry.live || entry.generation != handle_generation(value.payload)) return false;
    }
    for (const VjValue value : reachable) {
        if (value.tag == VJ_VALUE_HEAP_HANDLE)
            impl_->entries[handle_index(value.payload)].marked = true;
    }
    for (std::uint32_t index = 0; index < impl_->entries.size(); ++index) {
        HeapEntry& entry = impl_->entries[index];
        if (entry.live && !entry.marked) {
            entry.data = std::string{};
            entry.live = false;
            if (impl_->live_allocations != 0) --impl_->live_allocations;
            if (detail::advance_value_store_generation(entry.generation, entry.retired)) {
                impl_->free_entries.push_back(index);
            }
        }
        entry.marked = false;
    }
    return true;
}

bool ValueStore::collect(std::span<const VjValue> roots, std::string& error) {
    std::vector<VjValue> reachable;
    if (!trace_reachable(roots, reachable, error) || !prepare_collection(error)) return false;
    if (!sweep_traced(reachable)) {
        set_error(error, "C++ value-store traced set changed before collection");
        return false;
    }
    return true;
}

} // namespace vj::engine::cpp
