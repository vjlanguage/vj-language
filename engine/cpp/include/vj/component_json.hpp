#pragma once

#include "vj/component_heap.hpp"
#include "vj/value_construction.hpp"
#include <array>
#include <unordered_set>

struct yyjson_val;

namespace vj::engine::cpp {

class ComponentJson final {
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::uint32_t value_ = 0, field_ = 0;
    std::array<std::uint32_t, 7> payloads_{};
    std::array<std::int64_t, 7> tags_{};
    std::uint32_t key_offset_ = 0, value_offset_ = 0;
    const std::thread::id thread_ = std::this_thread::get_id();
    bool busy_ = false;
    ComponentJson(std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references)
        : heap_(std::move(heap)), references_(std::move(references)) {}
    bool enter(std::string& error) const;
    bool decode(yyjson_val* input, std::span<std::uint64_t> output, unsigned depth, std::string& error);
    bool encode(std::span<const std::uint64_t> value, std::string& output, unsigned depth, std::string& error) const;
    bool encode_dynamic(std::uint32_t shape, std::span<const std::uint64_t> value,
        std::string& output, unsigned depth, std::unordered_set<std::uint64_t>& active,
        bool& cycle, bool& unsupported, std::string& error) const;
    bool callable_dynamic(std::uint32_t shape, std::span<const std::uint64_t> value,
        bool& callable, unsigned depth, std::string& error) const;
public:
    enum class BoundedParseResult : unsigned { Completed, InsufficientCapacity, Failed };
    ComponentJson(const ComponentJson&) = delete;
    ComponentJson& operator=(const ComponentJson&) = delete;
    // Anchors are selected by compiler admission. Schema checks grant no nominal authority.
    static std::unique_ptr<ComponentJson> bind(std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,
        std::uint32_t value_word, std::uint32_t field_word, std::string& error);
    static std::unique_ptr<ComponentJson> bind_dynamic(std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,
        std::uint32_t value_word, std::uint32_t field_word, std::string& error);
    bool parse(std::string_view text, ValueConstruction& output, std::string& error);
    BoundedParseResult parse_bounded(std::string_view text, ValueConstruction& output, std::string& error);
    bool stringify(std::span<const std::uint64_t> value, std::string& output, std::string& error);
    bool stringify_dynamic(std::uint32_t shape, std::span<const std::uint64_t> value,
        std::string& output, std::string& error, bool* cyclic = nullptr,
        bool* unsupported = nullptr);
    static bool clone_dynamic(const std::shared_ptr<ComponentHeap>& heap,
        std::uint32_t shape, std::span<const std::uint64_t> value,
        std::vector<std::uint64_t>& output, bool& supported, std::string& error);
    static std::optional<VjValue> parse_dynamic_snapshot(const std::shared_ptr<ComponentHeap>& heap,
        std::uint32_t any_word, std::string_view text, std::string& error);
    static std::optional<VjValue> read_object_field(const std::shared_ptr<ComponentHeap>& heap,
        std::uint32_t any_word, std::uint32_t object_word, VjValue object,
        std::string_view key, std::string& error);
    static bool write_object_field(const std::shared_ptr<ComponentHeap>& heap, std::uint32_t any_word,
        std::uint32_t object_word, VjValue object, std::string_view key, VjValue value, std::string& error);
    static std::optional<VjValue> merge_object_snapshots(const std::shared_ptr<ComponentHeap>& heap,
        std::uint32_t any_word, VjValue base, VjValue override_value, std::string& error);
    static bool equal_dynamic(const std::shared_ptr<ComponentHeap>& heap, std::uint32_t any_word,
        VjValue left, VjValue right, bool& equal, std::string& error);
    static bool is_valid(std::string_view text, bool& output, std::string& error);
    std::uint32_t value_word() const noexcept { return value_ + 1; }
};

} // namespace vj::engine::cpp
