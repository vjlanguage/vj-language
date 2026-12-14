#pragma once
#include "vj/thread_identity.hpp"

#include "vj/component_value_walk.hpp"
#include "vj/component_frame.hpp"
#include "vj/root_source.hpp"
#include "vj/value_store.hpp"
#include "vj/utf8_scalars.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include <memory>
#include <deque>
#include <type_traits>
#include <cstdlib>
#include <thread>
#include <variant>
#include <array>
#include <unordered_map>

namespace vj::engine::cpp {

// This policy belongs to trusted native publication, never source record fields.
struct ComponentNativePolicy {
    std::shared_ptr<void> context;
    bool (*validate)(void*, std::uint32_t, const std::shared_ptr<NativeResource>&, std::string&) = nullptr;
};

// Certifies only immutable, capture-free direct code leaves. This cannot trace
// closures/Tasks or stand in for their future managed-edge owner.
struct ComponentCodePolicy {
    std::shared_ptr<const void> context;
    bool (*validate_leaf)(const void*,VjValue,std::string&)=nullptr;
};

class ComponentCollector;
class ComponentJson;
class ComponentAggregateExecutor;

class ComponentHeap final {
public:
    struct ObjectField { std::string name; VjValue value; };
    enum class AllocationOrigin : std::uint8_t { Unknown, HttpInput, Json, Aggregate, HostResult, LiteralPool, StringRuntime, AggregateBuild, AggregateUpdate, AggregateAppend, Count };
    class AllocationOriginScope final {
        ComponentHeap* heap_;
        AllocationOrigin previous_;
    public:
        AllocationOriginScope(ComponentHeap& heap, AllocationOrigin origin) noexcept
            : heap_(&heap), previous_(heap.allocation_origin_) { heap.allocation_origin_ = origin; }
        AllocationOriginScope(const AllocationOriginScope&) = delete;
        AllocationOriginScope& operator=(const AllocationOriginScope&) = delete;
        ~AllocationOriginScope() { heap_->allocation_origin_ = previous_; }
    };
public:
    class StringView final {
        friend class ComponentHeap;
        std::shared_ptr<const std::string> storage_;
        std::string_view text_;
        std::size_t scalars_;
        std::size_t offset_;
        StringView(std::shared_ptr<const std::string> storage,std::size_t offset,
            std::size_t length,std::size_t scalars)
            : storage_(std::move(storage)),
              text_(storage_ ? std::string_view(*storage_).substr(offset,length) : std::string_view{}),
              scalars_(scalars),offset_(offset){}
    public:
        StringView(const StringView& other)
            : storage_(other.storage_),
              text_(storage_ ? std::string_view(*storage_).substr(other.offset_,other.text_.size()) : std::string_view{}),
              scalars_(other.scalars_),offset_(other.offset_){}
        StringView(StringView&& other) noexcept
            : storage_(std::move(other.storage_)),
              text_(storage_ ? std::string_view(*storage_).substr(other.offset_,other.text_.size()) : std::string_view{}),
              scalars_(other.scalars_),offset_(other.offset_) {
            other.text_ = {};
            other.scalars_ = 0;
            other.offset_ = 0;
        }
        StringView& operator=(const StringView& other) {
            if(this==&other)return *this;
            storage_=other.storage_;offset_=other.offset_;scalars_=other.scalars_;
            text_=storage_ ? std::string_view(*storage_).substr(offset_,other.text_.size()) : std::string_view{};
            return *this;
        }
        StringView& operator=(StringView&& other) noexcept {
            if(this==&other)return *this;
            storage_=std::move(other.storage_);offset_=other.offset_;scalars_=other.scalars_;
            text_=storage_ ? std::string_view(*storage_).substr(offset_,other.text_.size()) : std::string_view{};
            other.text_={};other.scalars_=0;other.offset_=0;
            return *this;
        }
        static std::size_t width(unsigned char first) noexcept{return first<0x80?1:first<0xe0?2:first<0xf0?3:4;}
    public:
        std::string_view text() const noexcept{return text_;}
        bool covers_backing() const noexcept { return storage_ && text_.size()==storage_->size(); }
        std::shared_ptr<const char> share_data() const noexcept {
            return {storage_, text_.data()};
        }
        std::size_t scalars() const noexcept{return scalars_;}
        template<class Consumer> bool each_scalar(Consumer&& consume) const {
            for(std::size_t at=0;at<text_.size();){const auto count=width(static_cast<unsigned char>(text_[at]));
                if(!consume(text_.substr(at,count)))return false;at+=count;}
            return true;
        }
        std::optional<std::string_view> slice(std::uint64_t start,std::uint64_t end,std::string& error) const {
            if(start>end || end>scalars_ || end>INT64_MAX){error="String slice requires ordered in-range nonnegative scalar positions";return {};}
            if(scalars_==text_.size())return text_.substr(static_cast<std::size_t>(start),static_cast<std::size_t>(end-start));
            std::size_t byte=0,begin=0;
            for(std::size_t scalar=0;scalar<end;++scalar){if(scalar==start)begin=byte;byte+=width(static_cast<unsigned char>(text_[byte]));}
            if(start==end)begin=byte;return text_.substr(begin,byte-begin);
        }
        std::optional<std::size_t> scalar_position(std::size_t byte,std::string& error) const {
            if(byte>text_.size() || (byte<text_.size() && (static_cast<unsigned char>(text_[byte])&0xc0)==0x80)){
                error="String position is not a scalar boundary";return {};
            }
            if(scalars_==text_.size())return byte;
            std::size_t count=0;for(std::size_t at=0;at<byte;at+=width(static_cast<unsigned char>(text_[at])))++count;return count;
        }
        std::optional<std::size_t> byte_position(std::size_t scalar,std::string& error) const {
            if (scalar > scalars_) { error="String scalar position is outside the string"; return {}; }
            if (scalars_ == text_.size()) return scalar;
            std::size_t byte=0;
            for (std::size_t index=0; index<scalar; ++index)
                byte += width(static_cast<unsigned char>(text_[byte]));
            return byte;
        }
    };
private:
    friend class ComponentCollector;
    friend class ComponentJson;
    friend class ComponentAggregateExecutor;
    // Strings own immutable backing storage separately from their logical
    // range.  A scalar slice therefore publishes a small handle while keeping
    // the original bytes alive; it does not copy the selected substring.
    struct String {
        std::shared_ptr<const std::string> storage;
        std::size_t offset;
        std::size_t length;
        std::size_t scalars;
    };
    // Ordinary arrays are immutable. Chunks are shared between versions so
    // append/update does not copy the complete logical array.  A chunk is
    // aligned to element boundaries, which keeps element reads and GC walks
    // bounded even when an element spans multiple component words.
    static constexpr std::size_t array_chunk_elements = 64;
    struct ArrayChunk { std::size_t elements; std::vector<std::uint64_t> words; };
    using ArrayChunkPtr = std::shared_ptr<ArrayChunk>;
    using ArrayChunks = std::vector<ArrayChunkPtr>;
    using ArrayIndexPtr = std::shared_ptr<ArrayChunks>;
    using ArrayStorage = std::variant<ArrayChunkPtr, ArrayIndexPtr>;
    struct Array {
        std::size_t count;
        std::size_t stride;
        ArrayStorage storage;

        const ArrayChunkPtr& chunk(std::size_t index) const {
            if (const auto* indexed = std::get_if<ArrayIndexPtr>(&storage))
                return (*indexed)->at(index);
            return std::get<ArrayChunkPtr>(storage);
        }

        std::size_t chunk_elements(std::size_t index) const {
            return std::min(array_chunk_elements, count - index * array_chunk_elements);
        }

        ArrayChunk copy_visible_chunk(std::size_t index, std::size_t capacity) const {
            const auto elements = chunk_elements(index);
            const auto& words = chunk(index)->words;
            ArrayChunk copy{elements, {}};
            copy.words.reserve(capacity * stride);
            copy.words.insert(copy.words.end(), words.begin(), words.begin() + elements * stride);
            return copy;
        }

        ArrayChunks copy_chunk_index() const {
            if (const auto* indexed = std::get_if<ArrayIndexPtr>(&storage))
                return **indexed;
            if (count == 0) return {};
            return {std::get<ArrayChunkPtr>(storage)};
        }
    };
    struct BoxedAny {
        std::uint32_t dynamic_shape;
        std::vector<std::uint64_t> words;
    };
    struct BoxedInterface {
        std::uint32_t concrete_shape;
        std::vector<std::uint64_t> words;
        std::vector<std::uint32_t> methods;
    };
    struct DynamicObject { std::vector<ObjectField> fields; };
    using Data = std::variant<String, std::vector<std::uint8_t>, Array, BoxedAny, BoxedInterface,
        std::shared_ptr<NativeResource>, DynamicObject>;
    struct DynamicField { std::string name; VjValue value; };
    struct Entry { std::uint32_t shape; Data data; std::vector<DynamicField> dynamic_fields; };
    static_assert(std::is_nothrow_move_constructible_v<Data>);
    struct Slot { std::uint32_t generation = 1; std::optional<Entry> entry; };
    ArenaIdentity arena_;
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    ComponentNativePolicy native_;
    ComponentCodePolicy code_;
    std::weak_ptr<const ComponentReferenceOwner> references_;
    bool references_bound_ = false;
    std::uint32_t max_entries_;
    std::size_t max_words_;
    // Growing the slot table preserves addresses of existing entries.
    std::deque<Slot> slots_;
    std::vector<std::uint32_t> free_;
    std::vector<std::uint64_t> scratch_;
    mutable std::vector<std::uint64_t> array_scratch_;
    // Collector-owned scratch retains capacity between quiescent collections.
    // The component runtime is single-owner and collection holds busy guards.
    std::vector<VjValue> collection_pending_;
    std::vector<std::uint8_t> collection_heap_marked_;
    std::thread::id thread_ = current_thread_id();
    bool busy_ = false;
    std::uint64_t allocation_debt_ = 0;
    std::uint64_t string_allocations_ = 0;
    std::uint64_t bytes_allocations_ = 0;
    std::uint64_t array_allocations_ = 0;
    std::uint64_t resource_allocations_ = 0;
    static constexpr std::array<std::string_view, 12> http_header_names_{
        "accept", "accept-encoding", "authorization", "connection", "content-length",
        "content-type", "cookie", "host", "origin", "user-agent", "x-correlation-id", "x-request-id",
    };
    std::array<std::optional<VjValue>, http_header_names_.size()> http_header_name_index_;
    AllocationOrigin allocation_origin_ = AllocationOrigin::Unknown;
    std::array<std::uint64_t, static_cast<std::size_t>(AllocationOrigin::Count)> origin_allocations_{};
    std::uint32_t aggregate_build_hot_function_ = UINT32_MAX;
    std::uint32_t aggregate_append_hot_function_ = UINT32_MAX;
    std::uint64_t aggregate_build_hot_count_ = 0;
    std::uint64_t aggregate_append_hot_count_ = 0;
    std::unordered_map<std::uint32_t, std::uint64_t> aggregate_build_functions_;
    std::unordered_map<std::uint32_t, std::uint64_t> aggregate_append_functions_;

    struct Busy { bool& flag; explicit Busy(bool& value) : flag(value) { flag = true; } ~Busy() { flag = false; } };
    bool enter(std::string& error) const {
        if (thread_ != current_thread_id() || busy_) {
            error = "typed heap requires its idle execution owner"; return false;
        }
        return true;
    }
    std::optional<std::uint32_t> shape(std::uint32_t word, std::string& error) const {
        if (!word || shapes_->graph().identity(word - 1) != std::optional<std::uint32_t>(word)) {
            error = "typed heap shape word is not canonical"; return {};
        }
        return word - 1;
    }
    const Entry* resolve(VjValue value, std::string& error) const {
        const auto index = static_cast<std::uint32_t>(value.payload);
        if (thread_ != current_thread_id() || value.tag != VJ_VALUE_HEAP_HANDLE ||
            value.auxiliary != arena_.id() || !index || index > slots_.size()) {
            error = "typed heap reference has a foreign owner or invalid slot"; return nullptr;
        }
        const auto& slot = slots_[index - 1];
        if (!slot.entry || slot.generation != static_cast<std::uint32_t>(value.payload >> 32)) {
            error = "typed heap reference is stale"; return nullptr;
        }
        return &*slot.entry;
    }
    const Entry* resolve_checked(std::uint32_t id, VjValue value, std::string& error) const {
        if (id >= shapes_->layouts().size() || shapes_->layouts()[id].kind != ValueLayoutKind::Reference) {
            error = "typed heap reference requires an admitted reference shape";
            return nullptr;
        }
        const auto* entry = resolve(value, error);
        if (!entry) {
            error += " [shape=" + std::to_string(id) + ", kind=" +
                std::to_string(static_cast<unsigned>(shapes_->graph().nodes()[id].kind)) + "]";
            return nullptr;
        }
        if (entry->shape != id &&
            !shapes_->graph().structurally_equivalent(id, entry->shape) &&
            !shapes_->graph().relocatable_equivalent(id, entry->shape)) {
            error = "typed heap reference shape differs (expected=" + std::to_string(id) +
                ", actual=" + std::to_string(entry->shape) +
                ", expected-kind=" + std::to_string(static_cast<unsigned>(shapes_->graph().nodes()[id].kind)) +
                ", actual-kind=" + std::to_string(static_cast<unsigned>(shapes_->graph().nodes()[entry->shape].kind)) + ")";
            return nullptr;
        }
        return entry;
    }
    VjValue reference(std::uint64_t payload) const noexcept { return {VJ_VALUE_HEAP_HANDLE, arena_.id(), payload}; }
    std::optional<VjValue> publish(std::uint32_t id, Data data, std::string& error) {
        std::uint32_t index;
        if (free_.empty()) {
            if (slots_.size() >= max_entries_) { error = "typed heap entry limit reached"; return {}; }
            index = static_cast<std::uint32_t>(slots_.size());
            slots_.emplace_back();
        } else { index = free_.back(); free_.pop_back(); }
        auto& slot = slots_[index];
        slot.entry.emplace(id, std::move(data));
        // Return the exact generation installed with the new entry.
        const auto payload = (std::uint64_t(slot.generation) << 32) | (std::uint64_t(index) + 1);
        if(allocation_debt_!=UINT64_MAX)++allocation_debt_;
        if (vj::runtime::startup_trace_process_enabled()) {
            auto& origin_count = origin_allocations_[static_cast<std::size_t>(allocation_origin_)];
            if (origin_count != UINT64_MAX) ++origin_count;
            if (std::holds_alternative<String>(slot.entry->data)) {
                if (string_allocations_ != UINT64_MAX) ++string_allocations_;
            } else if (std::holds_alternative<std::vector<std::uint8_t>>(slot.entry->data)) {
                if (bytes_allocations_ != UINT64_MAX) ++bytes_allocations_;
            } else if (std::holds_alternative<Array>(slot.entry->data)) {
                if (array_allocations_ != UINT64_MAX) ++array_allocations_;
            } else if (std::holds_alternative<std::shared_ptr<NativeResource>>(slot.entry->data) &&
                       resource_allocations_ != UINT64_MAX) {
                ++resource_allocations_;
            }
        }
        return reference(payload);
    }
    std::optional<std::size_t> array_components(std::uint32_t id, std::size_t count, std::string& error) const {
        const auto& node = shapes_->graph().nodes()[id];
        if (node.kind != IR_TYPE_ARRAY) { error = "typed array requires Array shape"; return {}; }
        const auto stride = shapes_->layouts()[node.children[0]].words;
        if ((node.array_fixed_length && node.array_length != count) || count > max_words_ ||
            (stride && count > max_words_ / stride)) {
            error = "typed array count, stride or component limit differs"; return {};
        }
        return count * stride;
    }
    bool validate_edge(std::uint32_t shape, IRTypeKind kind, std::uint64_t payload, std::string& error) const {
        if (kind != IR_TYPE_TASK && kind != IR_TYPE_FUNCTION) return validate(shape, reference(payload), error);
        auto authority = references_.lock();
        if (!authority) { error = "typed heap Task/function edges require joint tracing ownership"; return false; }
        const VjValue value = kind == IR_TYPE_TASK
            ? VjValue{VJ_VALUE_TASK_HANDLE, authority->task_arena, payload}
            : VjValue{VJ_VALUE_FUNCTION_ID, arena_.id(), payload};
        return authority->validate(authority->context.get(), *shapes_, shape, value, error);
    }
    ArrayStorage build_array_chunks(std::size_t stride,
        std::size_t count, std::span<const std::uint64_t> words) const {
        if (count == 0) return ArrayChunkPtr{};
        if (count <= array_chunk_elements) {
            auto first = std::make_shared<ArrayChunk>();
            first->elements = count;
            first->words.assign(words.begin(), words.end());
            return ArrayChunkPtr(std::move(first));
        }
        auto chunks = std::make_shared<ArrayChunks>();
        chunks->reserve(1 + (count - 1) / array_chunk_elements);
        for (std::size_t first = 0; first < count; first += array_chunk_elements) {
            const auto elements = std::min(array_chunk_elements, count - first);
            auto chunk = std::make_shared<ArrayChunk>();
            chunk->elements = elements;
            chunk->words.assign(words.begin() + first * stride,
                words.begin() + (first + elements) * stride);
            chunks->push_back(std::move(chunk));
        }
        return chunks;
    }
    ArrayStorage build_array_chunks_owned(std::size_t stride,
        std::size_t count, std::vector<std::uint64_t>&& words) const {
        if (count == 0) return ArrayChunkPtr{};
        if (count <= array_chunk_elements) {
            auto chunk = std::make_shared<ArrayChunk>();
            chunk->elements = count;
            chunk->words = std::move(words);
            return ArrayChunkPtr(std::move(chunk));
        }
        return build_array_chunks(stride, count, words);
    }
    static std::span<const std::uint64_t> array_element_words(const Array& array, std::size_t index) {
        const auto chunk_index = index / array_chunk_elements;
        const auto local = index % array_chunk_elements;
        const auto& chunk = *array.chunk(chunk_index);
        return std::span<const std::uint64_t>(chunk.words).subspan(local * array.stride, array.stride);
    }
    std::optional<VjValue> publish_array(std::uint32_t id, std::size_t stride,
        std::size_t count, ArrayStorage storage, std::string& error) {
        return publish(id, Array{count, stride, std::move(storage)}, error);
    }
public:
    ComponentHeap(std::shared_ptr<const CheckedValueLayouts> shapes,
        std::uint32_t max_entries, std::size_t max_words, ComponentNativePolicy native = {}, ComponentCodePolicy code = {})
        : shapes_(std::move(shapes)), native_(std::move(native)), code_(std::move(code)), max_entries_(max_entries), max_words_(max_words) {
        if (!shapes_ || !max_entries_) throw std::invalid_argument("typed heap requires shapes and a positive entry limit");
        std::size_t depth = 0;
        for (const auto& layout : shapes_->layouts()) depth = std::max(depth, std::size_t(layout.traversal_depth));
        scratch_.resize(2 * depth);
    }
    ComponentHeap(const ComponentHeap&) = delete;
    ComponentHeap& operator=(const ComponentHeap&) = delete;
    ~ComponentHeap() { if (thread_ != current_thread_id()) std::terminate(); }
    std::uint32_t arena_id() const noexcept { return arena_.id(); }
    const auto& shapes() const noexcept { return shapes_; }
    bool belongs_to(const ComponentReferenceOwner& references) const noexcept{
        return thread_==current_thread_id() && !busy_ && references_bound_ && references_.lock().get()==&references;
    }

    bool uses_native_policy(const ComponentNativePolicy& policy) const noexcept{
        return thread_==current_thread_id() && !busy_ && native_.context.get()==policy.context.get() &&
            native_.validate==policy.validate;
    }

    bool bind_references(std::shared_ptr<const ComponentReferenceOwner> references, std::string& error) {
        error.clear(); if (!enter(error)) return false;
        if (references_bound_ || !references || references->value_arena != arena_.id() ||
            !references->task_arena || !references->context || !references->validate) {
            error = "typed heap authority binding requires its exact unbound owner"; return false;
        }
        references_ = references; references_bound_ = true; return true;
    }

    // Shape validation is noncollecting. Native-use admission is resource().
    bool validate(std::uint32_t id, VjValue value, std::string& error) const {
        return resolve_checked(id, value, error) != nullptr;
    }
    static constexpr auto http_header_name_count = http_header_names_.size();
    static std::optional<std::size_t> http_header_name_slot(std::string_view name) {
        const auto found = std::lower_bound(http_header_names_.begin(), http_header_names_.end(), name);
        if (found == http_header_names_.end() || *found != name) return {};
        return static_cast<std::size_t>(found - http_header_names_.begin());
    }

    std::optional<VjValue> make_http_header_name(std::uint32_t word, std::size_t slot, std::string& error) {
        error.clear();
        if (!enter(error)) return {};
        if (slot >= http_header_names_.size()) {
            error = "HTTP header name is outside the fixed dictionary";
            return {};
        }
        auto& cached = http_header_name_index_[slot];
        // The value and literal owners root their own handles. This lookup
        // index is weak so it never extends a header name's lifetime.
        if (cached) {
            const auto* entry = resolve(*cached, error);
            if (entry && word && entry->shape == word - 1) return cached;
        }
        cached = publish_string(word, http_header_names_[slot], error);
        return cached;
    }

    std::optional<VjValue> make_program_string(std::uint32_t word, std::string_view value, std::string& error) {
        const auto slot = http_header_name_slot(value);
        return slot ? make_http_header_name(word, *slot, error) : publish_string(word, value, error);
    }

    std::optional<VjValue> make_string(std::uint32_t word, std::string_view value, std::string& error) {
        return publish_string(word, value, error);
    }
    std::optional<VjValue> make_string_owned(std::uint32_t word, std::string&& value, std::string& error) {
        return publish_string(word, std::move(value), error);
    }
private:
    template<class Text>
    std::optional<VjValue> publish_string(std::uint32_t word, Text&& value, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error);
        if (!id) return {};
        const auto scalars=utf8_wtf8_count(value);
        if (shapes_->graph().nodes()[*id].kind != IR_TYPE_STRING || !scalars) {
            error = "typed string requires String shape and well-formed WTF-8"; return {};
        }
        const auto length = value.size();
        return publish(*id, String{std::make_shared<const std::string>(std::forward<Text>(value)),0,length,*scalars}, error);
    }
public:
    std::optional<VjValue> make_string_slice(std::uint32_t word, const StringView& input,
        std::uint64_t start, std::uint64_t end, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        if (shapes_->graph().nodes()[*id].kind != IR_TYPE_STRING || !input.storage_) {
            error = "typed string slice requires a String shape and owned backing"; return {};
        }
        const auto sliced = input.slice(start,end,error); if (!sliced) return {};
        const auto begin = input.offset_ + static_cast<std::size_t>(sliced->data() - input.text_.data());
        return publish(*id, String{input.storage_,begin,sliced->size(),static_cast<std::size_t>(end-start)},error);
    }
    std::optional<VjValue> make_string_scalar_at_byte(std::uint32_t word, const StringView& input,
        std::uint64_t position, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        if (shapes_->graph().nodes()[*id].kind != IR_TYPE_STRING || !input.storage_ ||
            position >= input.text_.size()) {
            error = "string scalar byte position is outside the string"; return {};
        }
        const auto offset = static_cast<std::size_t>(position);
        const auto first = static_cast<unsigned char>(input.text_[offset]);
        const auto width = StringView::width(first);
        if ((first & 0xc0U) == 0x80U || width > input.text_.size() - offset) {
            error = "string scalar byte position is not a scalar boundary"; return {};
        }
        return publish(*id, String{input.storage_, input.offset_ + offset, width, 1}, error);
    }
    std::optional<VjValue> make_bytes(std::uint32_t word, std::span<const std::uint8_t> value, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        if (shapes_->graph().nodes()[*id].kind != IR_TYPE_BYTES) { error = "typed bytes require Bytes shape"; return {}; }
        return publish(*id, std::vector<std::uint8_t>(value.begin(), value.end()), error);
    }
    std::optional<VjValue> make_any(std::uint32_t word, std::uint32_t dynamic_word,
        std::span<const std::uint64_t> value, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error), dynamic = shape(dynamic_word, error);
        if (!id || !dynamic) return {};
        if (shapes_->graph().nodes()[*id].kind != IR_TYPE_ANY ||
            value.size() != shapes_->layouts()[*dynamic].words || value.size() > max_words_) {
            error = "typed Any requires its admitted shape and complete dynamic value"; return {};
        }
        auto concrete = *dynamic;
        auto words = value;
        while (shapes_->graph().nodes()[concrete].kind == IR_TYPE_ANY) {
            if (words.size() != 1) { error = "typed Any contains an invalid nested value"; return {}; }
            const auto* entry = resolve_checked(concrete,
                {VJ_VALUE_HEAP_HANDLE, arena_id(), words[0]}, error);
            if (!entry) return {};
            const auto* nested = std::get_if<BoxedAny>(&entry->data);
            if (!nested) { error = "typed Any contains an invalid nested box"; return {}; }
            concrete = nested->dynamic_shape;
            words = nested->words;
        }
        BoxedAny pending{concrete, {words.begin(), words.end()}};
        if (!walk_component_value(*shapes_, concrete, pending.words, {}, true, scratch_,
            [&](std::uint32_t child, IRTypeKind kind, std::uint64_t payload) {
                return validate_edge(child, kind, payload, error);
            }, error)) return {};
        return publish(*id, std::move(pending), error);
    }
    std::optional<VjValue> make_dynamic_object(std::uint32_t word, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        if (shapes_->graph().nodes()[*id].kind != IR_TYPE_DYNAMIC_OBJECT) {
            error = "dynamic object requires its checked shape"; return {};
        }
        return publish(*id, DynamicObject{}, error);
    }
    bool set_dynamic_object_field(VjValue object, std::string_view name, VjValue value, std::string& error) {
        error.clear(); if (!enter(error)) return false; Busy guard(busy_);
        const auto* owner = resolve(object, error);
        const auto* child = resolve(value, error);
        if (!owner || !child) return false;
        if (!std::holds_alternative<DynamicObject>(owner->data) ||
            shapes_->graph().nodes()[child->shape].kind != IR_TYPE_ANY) {
            error = "dynamic object field requires a checked Any value"; return false;
        }
        auto& fields = std::get<DynamicObject>(slots_[static_cast<std::uint32_t>(object.payload) - 1].entry->data).fields;
        const auto found = std::find_if(fields.begin(), fields.end(),
            [name](const auto& field) { return field.name == name; });
        if (found == fields.end()) fields.push_back({std::string(name), value});
        else found->value = value;
        return true;
    }
    std::optional<VjValue> dynamic_object_field(VjValue object, std::string_view name, std::string& error) const {
        error.clear();
        const auto* owner = resolve(object, error); if (!owner) return {};
        const auto* data = std::get_if<DynamicObject>(&owner->data);
        if (!data) { error = "typed reference is not a dynamic object"; return {}; }
        const auto found = std::find_if(data->fields.begin(), data->fields.end(),
            [name](const auto& field) { return field.name == name; });
        return found == data->fields.end() ? std::optional<VjValue>{} : std::optional<VjValue>{found->value};
    }
    std::optional<std::span<const ObjectField>> dynamic_object_fields(VjValue object, std::string& error) const {
        error.clear();
        const auto* owner = resolve(object, error); if (!owner) return {};
        const auto* data = std::get_if<DynamicObject>(&owner->data);
        if (!data) { error = "typed reference is not a dynamic object"; return {}; }
        return std::span<const ObjectField>(data->fields);
    }
    bool remove_dynamic_object_field(VjValue object, std::string_view name, std::string& error) {
        error.clear(); if (!enter(error)) return false; Busy guard(busy_);
        const auto* owner = resolve(object, error); if (!owner) return false;
        if (!std::holds_alternative<DynamicObject>(owner->data)) {
            error = "typed reference is not a dynamic object"; return false;
        }
        auto& fields = std::get<DynamicObject>(slots_[static_cast<std::uint32_t>(object.payload) - 1].entry->data).fields;
        const auto found = std::find_if(fields.begin(), fields.end(),
            [name](const auto& field) { return field.name == name; });
        if (found == fields.end()) return false;
        fields.erase(found); return true;
    }
    std::optional<VjValue> make_interface(std::uint32_t interface_word, std::uint32_t concrete_word,
        std::span<const std::uint64_t> value, std::span<const std::uint32_t> methods,
        std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto interface = shape(interface_word, error), concrete = shape(concrete_word, error);
        if (!interface || !concrete) return {};
        const auto& interface_node = shapes_->graph().nodes()[*interface];
        if (!checked_type_node_is_interface_nominal(interface_node) ||
            shapes_->graph().nodes()[*concrete].kind != IR_TYPE_STRUCT ||
            value.size() != shapes_->layouts()[*concrete].words || value.size() > max_words_) {
            error = "typed interface requires an admitted interface, concrete record, and complete value";
            return {};
        }
        BoxedInterface pending{*concrete, {value.begin(), value.end()}, {methods.begin(), methods.end()}};
        if (!walk_component_value(*shapes_, *concrete, pending.words, {}, true, scratch_,
            [&](std::uint32_t child, IRTypeKind kind, std::uint64_t payload) {
                return validate_edge(child, kind, payload, error);
            }, error)) return {};
        return publish(*interface, std::move(pending), error);
    }
    struct AnyView {
        std::uint32_t dynamic_type_word;
        std::span<const std::uint64_t> words;
    };
    // As with ArrayView, the caller ends the borrow before collection.
    std::optional<AnyView> any_view(std::uint32_t expected_shape, VjValue value, std::string& error) const {
        error.clear();
        const auto* entry = resolve_checked(expected_shape, value, error); if (!entry) return {};
        const auto* boxed = std::get_if<BoxedAny>(&entry->data);
        if (!boxed) { error = "typed reference is not an Any box"; return {}; }
        return AnyView{*shapes_->graph().identity(boxed->dynamic_shape), boxed->words};
    }
    struct InterfaceView {
        std::uint32_t concrete_type_word;
        std::span<const std::uint64_t> words;
        std::span<const std::uint32_t> methods;
    };
    std::optional<InterfaceView> interface_view(std::uint32_t expected_shape, VjValue value,
        std::string& error) const {
        error.clear();
        const auto* entry = resolve_checked(expected_shape, value, error); if (!entry) return {};
        if (!checked_type_node_is_interface_nominal(shapes_->graph().nodes()[entry->shape])) {
            error = "typed reference is not an interface value"; return {};
        }
        const auto* boxed = std::get_if<BoxedInterface>(&entry->data);
        if (!boxed) { error = "typed interface value has no concrete implementation"; return {}; }
        const auto identity = shapes_->graph().identity(boxed->concrete_shape);
        if (!identity) { error = "typed interface concrete shape has no checked identity"; return {}; }
        return InterfaceView{*identity, boxed->words, boxed->methods};
    }
    // Let native producers check limits before allocating temporary element storage.
    std::optional<std::size_t> array_component_count(std::uint32_t word, std::size_t count, std::string& error) const {
        error.clear(); if (!enter(error)) return {};
        const auto id = shape(word, error); if (!id) return {};
        return array_components(*id, count, error);
    }
    std::optional<VjValue> make_array(std::uint32_t word, std::size_t count,
        std::span<const std::uint64_t> words, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        const auto total = array_components(*id, count, error); if (!total) return {};
        if (words.size() != *total) { error = "typed array component count differs"; return {}; }
        const auto element = shapes_->graph().nodes()[*id].children[0], stride = shapes_->layouts()[element].words;
        // Stage before validation; input may borrow another immutable entry.
        Array pending{count, stride, build_array_chunks(stride, count, words)};
        for (std::size_t i = 0; i < count; ++i)
            if (!walk_component_value(*shapes_, element, array_element_words(pending, i),
                {}, true, scratch_, [&](std::uint32_t child, IRTypeKind kind, std::uint64_t payload) {
                    return validate_edge(child, kind, payload, error);
                }, error)) return {};
        return publish(*id, std::move(pending), error);
    }
    // Transfer an already-owned decoded array without copying its component
    // storage. The same shape, traversal and reference checks as the borrowed
    // span overload remain mandatory before publication.
    std::optional<VjValue> make_array_owned(std::uint32_t word, std::size_t count,
        std::vector<std::uint64_t>&& words, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        const auto total = array_components(*id, count, error); if (!total) return {};
        if (words.size() != *total) { error = "typed array component count differs"; return {}; }
        const auto element = shapes_->graph().nodes()[*id].children[0], stride = shapes_->layouts()[element].words;
        Array pending{count, stride, build_array_chunks_owned(stride, count, std::move(words))};
        for (std::size_t i = 0; i < count; ++i)
            if (!walk_component_value(*shapes_, element, array_element_words(pending, i),
                {}, true, scratch_, [&](std::uint32_t child, IRTypeKind kind, std::uint64_t payload) {
                    return validate_edge(child, kind, payload, error);
                }, error)) return {};
        return publish(*id, std::move(pending), error);
    }

    // Persistent array mutation used by the aggregate executor. Existing
    // chunks remain shared; only the target chunk (and the chunk index vector)
    // are copied. The source remains a valid immutable value.
    std::optional<VjValue> make_array_update(std::uint32_t word, VjValue source,
        std::size_t index, std::span<const std::uint64_t> replacement,
        bool append, std::string& error) {
        return make_array_update_impl(word, source, index, replacement, append, false, error);
    }

    // Mutate the addressed array handle so its aliases observe the update.
    // Other persistent array values retain their own chunk index and prefix.
    std::optional<VjValue> update_shared_array(std::uint32_t word, VjValue source,
        std::size_t index, std::span<const std::uint64_t> replacement,
        bool append, std::string& error) {
        return make_array_update_impl(word, source, index, replacement, append, true, error);
    }

private:
    // The admitted operation must prove that no other live value can observe
    // the source slot. Chunk ownership cannot establish handle uniqueness.
    std::optional<VjValue> append_certified_local_array(std::uint32_t word, VjValue source,
        std::span<const std::uint64_t> replacement, std::string& error) {
        return make_array_update_impl(word, source, std::nullopt, replacement, true, true, error);
    }

    std::optional<VjValue> make_array_update_impl(std::uint32_t word, VjValue source,
        std::optional<std::size_t> position, std::span<const std::uint64_t> replacement,
        bool append, bool replace_source, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        const auto* source_entry = resolve(source, error); if (!source_entry) return {};
        const auto* array = std::get_if<Array>(&source_entry->data);
        if (!array || (replace_source ? *id != source_entry->shape
            : !shapes_->graph().structurally_equivalent(*id, source_entry->shape))) {
            error = "typed array mutation source shape differs"; return {};
        }
        const auto index = position.value_or(array->count);
        if ((!append && index >= array->count) || (append && index != array->count)) {
            error = "typed array mutation index is out of bounds"; return {};
        }
        const auto element = shapes_->graph().nodes()[*id].children[0];
        const auto stride = shapes_->layouts()[element].words;
        if (replacement.size() != stride) { error = "typed array replacement width differs"; return {}; }
        if (append && array->count == SIZE_MAX) { error = "typed array length overflow"; return {}; }
        const auto new_count = append ? array->count + 1 : array->count;
        if (!array_components(*id, new_count, error)) return {};
        if (!walk_component_value(*shapes_, element, replacement, {}, true, scratch_,
            [&](std::uint32_t child, IRTypeKind kind, std::uint64_t payload) {
                return validate_edge(child, kind, payload, error);
            }, error)) return {};
        const auto chunk_index = index / array_chunk_elements;
        const auto local = index % array_chunk_elements;
        const bool new_chunk = append && local == 0;
        ArrayChunkPtr changed;
        if (new_chunk) {
            changed = std::make_shared<ArrayChunk>();
            changed->elements = 1;
            changed->words.reserve(std::min<std::size_t>(array_chunk_elements, 8) * stride);
            changed->words.assign(replacement.begin(), replacement.end());
        } else {
            const auto& previous = array->chunk(chunk_index);
            if (append && previous->elements == local &&
                replacement.size() <= previous->words.capacity() - previous->words.size()) {
                // Spare capacity preserves all existing spans. Older array
                // values continue to expose only their own logical prefix.
                changed = previous;
                // The replacement may borrow an existing element of this
                // chunk. Read each word before appending it.
                for (const auto word : replacement) changed->words.push_back(word);
                ++changed->elements;
                if (replace_source) {
                    auto& entry = *slots_[static_cast<std::uint32_t>(source.payload) - 1].entry;
                    std::get<Array>(entry.data).count = new_count;
                    return source;
                }
            } else {
                const auto capacity = append ? std::min(array_chunk_elements, 2 * (local + 1))
                                             : array->chunk_elements(chunk_index);
                changed = std::make_shared<ArrayChunk>(array->copy_visible_chunk(chunk_index, capacity));
                if (append) {
                    changed->words.insert(changed->words.end(), replacement.begin(), replacement.end());
                    ++changed->elements;
                } else {
                    std::copy(replacement.begin(), replacement.end(), changed->words.begin() + local * stride);
                }
            }
        }
        if (replace_source) {
            auto& entry = *slots_[static_cast<std::uint32_t>(source.payload) - 1].entry;
            auto& owned = std::get<Array>(entry.data);
            if (auto* chunk_index_owner = std::get_if<ArrayIndexPtr>(&owned.storage);
                chunk_index_owner && chunk_index_owner->use_count() == 1) {
                if (new_chunk)
                    (*chunk_index_owner)->push_back(std::move(changed));
                else
                    (**chunk_index_owner)[chunk_index] = std::move(changed);
                owned.count = new_count;
                return source;
            }
        }
        ArrayStorage storage;
        if (new_count <= array_chunk_elements) {
            storage = std::move(changed);
        } else {
            auto chunks = std::make_shared<ArrayChunks>(array->copy_chunk_index());
            if (new_chunk)
                chunks->push_back(std::move(changed));
            else
                (*chunks)[chunk_index] = std::move(changed);
            storage = std::move(chunks);
        }
        if (replace_source) {
            // Allocation and reference validation have completed. Updating the
            // live slot commits a new logical prefix for the collector.
            static_assert(std::is_nothrow_move_assignable_v<Array>);
            auto& entry = *slots_[static_cast<std::uint32_t>(source.payload) - 1].entry;
            std::get<Array>(entry.data) = Array{new_count, stride, std::move(storage)};
            return source;
        }
        return publish_array(*id, stride, new_count, std::move(storage), error);
    }

public:
    std::optional<VjValue> make_array_extend(std::uint32_t word, VjValue source,
        VjValue extension, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        const auto* source_entry = resolve(source, error);
        const auto* extension_entry = resolve(extension, error);
        if (!source_entry || !extension_entry) return {};
        const auto* source_array = std::get_if<Array>(&source_entry->data);
        const auto* extension_array = std::get_if<Array>(&extension_entry->data);
        if (!source_array || !extension_array ||
            !shapes_->graph().structurally_equivalent(*id, source_entry->shape) ||
            !shapes_->graph().structurally_equivalent(*id, extension_entry->shape)) {
            error = "typed array extension source shape differs"; return {};
        }
        if (extension_array->count > SIZE_MAX - source_array->count) {
            error = "typed array extension length overflow"; return {};
        }
        const auto element = shapes_->graph().nodes()[*id].children[0];
        const auto stride = shapes_->layouts()[element].words;
        const auto new_count = source_array->count + extension_array->count;
        if (!array_components(*id, new_count, error)) return {};
        for (std::size_t i = 0; i < extension_array->count; ++i)
            if (!walk_component_value(*shapes_, element, array_element_words(*extension_array, i), {}, true,
                scratch_, [&](std::uint32_t child, IRTypeKind kind, std::uint64_t payload) {
                    return validate_edge(child, kind, payload, error);
                }, error)) return {};
        // Preserve the persistent representation, but append whole immutable
        // extension chunks whenever the source is already chunk-aligned.  The
        // old element-at-a-time loop copied the source tail once per element;
        // that made a policy-header extend O(n * chunk-size) in allocations
        // even though both operands already owned chunked storage.
        std::size_t extension_index = 0;
        auto fill_chunk = [&](ArrayChunk& destination) {
            while (extension_index < extension_array->count &&
                   destination.elements < array_chunk_elements) {
                const auto chunk_index = extension_index / array_chunk_elements;
                const auto local = extension_index % array_chunk_elements;
                const auto& extension_chunk = *extension_array->chunk(chunk_index);
                const auto take = std::min(array_chunk_elements - destination.elements,
                    extension_array->chunk_elements(chunk_index) - local);
                destination.words.insert(destination.words.end(),
                    extension_chunk.words.begin() + local * stride,
                    extension_chunk.words.begin() + (local + take) * stride);
                destination.elements += take;
                extension_index += take;
            }
        };
        if (extension_array->count == 0)
            return publish_array(*id, stride, new_count, source_array->storage, error);
        if (source_array->count == 0)
            return publish_array(*id, stride, new_count, extension_array->storage, error);
        if (new_count <= array_chunk_elements) {
            auto combined = std::make_shared<ArrayChunk>(source_array->copy_visible_chunk(0, new_count));
            fill_chunk(*combined);
            return publish_array(*id, stride, new_count, ArrayChunkPtr(std::move(combined)), error);
        }
        auto chunks = std::make_shared<ArrayChunks>(source_array->copy_chunk_index());
        if (source_array->count % array_chunk_elements != 0) {
            const auto tail = source_array->chunk_elements(chunks->size() - 1);
            const auto capacity = tail + std::min(array_chunk_elements - tail, extension_array->count);
            auto copied = std::make_shared<ArrayChunk>(
                source_array->copy_visible_chunk(chunks->size() - 1, capacity));
            fill_chunk(*copied);
            chunks->back() = std::move(copied);
        }
        while (extension_index < extension_array->count) {
            const auto chunk_index = extension_index / array_chunk_elements;
            if (extension_index % array_chunk_elements == 0) {
                // The extension chunk is immutable and independently rooted
                // by the new Array entry, so sharing it is safe.
                chunks->push_back(extension_array->chunk(chunk_index));
                extension_index += extension_array->chunk_elements(chunk_index);
            } else {
                auto copied = std::make_shared<ArrayChunk>();
                copied->words.reserve(std::min(array_chunk_elements,
                    extension_array->count - extension_index) * stride);
                fill_chunk(*copied);
                chunks->push_back(std::move(copied));
            }
        }
        return publish_array(*id, stride, new_count, std::move(chunks), error);
    }

private:
    // JSON decoding may construct nested entries in one pass, but publication
    // still has to certify every managed edge before the value can reach a
    // Task result or a frame. GC must never be the first owner check.
    std::optional<VjValue> make_array_owned_admitted(std::uint32_t word, std::size_t count,
        std::vector<std::uint64_t>&& words, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        const auto total = array_components(*id, count, error); if (!total) return {};
        if (words.size() != *total) { error = "typed array component count differs"; return {}; }
        const auto element = shapes_->graph().nodes()[*id].children[0];
        const auto stride = shapes_->layouts()[element].words;
        Array pending{count, stride, build_array_chunks(stride, count, words)};
        for (std::size_t i = 0; i < count; ++i)
            if (!walk_component_value(*shapes_, element,
                array_element_words(pending, i),
                {}, true, scratch_, [&](std::uint32_t child, IRTypeKind kind, std::uint64_t payload) {
                    return validate_edge(child, kind, payload, error);
                }, error)) return {};
        return publish(*id, std::move(pending), error);
    }
public:
    std::optional<VjValue> make_resource(std::uint32_t word, std::shared_ptr<NativeResource> value, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id) return {};
        const auto kind = shapes_->layouts()[*id].resource_kind;
        if (!kind || !value || value->kind() != kind || !native_.context || !native_.validate) {
            error = "typed resource requires its native construction policy and kind"; return {};
        }
        if (!native_.validate(native_.context.get(), kind, value, error)) return {};
        return publish(*id, std::move(value), error);
    }
    std::shared_ptr<NativeResource> resource(VjValue value, std::uint32_t word, std::string& error) {
        error.clear(); if (!enter(error)) return {}; Busy guard(busy_);
        const auto id = shape(word, error); if (!id || !validate(*id, value, error)) return {};
        const auto* entry = resolve(value, error);
        const auto* resource = std::get_if<std::shared_ptr<NativeResource>>(&entry->data);
        const auto kind = shapes_->layouts()[*id].resource_kind;
        if (!resource || !kind || (*resource)->kind() != kind || !native_.context || !native_.validate) {
            error = "typed resource borrow lacks its native policy"; return {};
        }
        if (!native_.validate(native_.context.get(), kind, *resource, error)) return {};
        return *resource;
    }
    bool set_json_dynamic_field(VjValue object, std::string_view name, VjValue value, std::string& error) {
        error.clear(); if (!enter(error)) return false; Busy guard(busy_);
        const auto* owner = resolve(object, error);
        const auto* child = resolve(value, error);
        if (!owner || !child) return false;
        if (shapes_->layouts()[owner->shape].resource_kind != static_cast<std::uint32_t>(VJCompilerHostType::JsonObject) ||
            shapes_->graph().nodes()[child->shape].kind != IR_TYPE_ANY) {
            error = "JSON dynamic field requires an object and checked Any value"; return false;
        }
        auto& fields = slots_[static_cast<std::uint32_t>(object.payload) - 1].entry->dynamic_fields;
        const auto found = std::find_if(fields.begin(), fields.end(),
            [name](const auto& field) { return field.name == name; });
        if (found != fields.end()) found->value = value;
        else fields.push_back({std::string(name), value});
        return true;
    }
    std::optional<VjValue> json_dynamic_field(VjValue object, std::string_view name, std::string& error) const {
        error.clear();
        const auto* owner = resolve(object, error);
        if (!owner) return std::nullopt;
        const auto found = std::find_if(owner->dynamic_fields.begin(), owner->dynamic_fields.end(),
            [name](const auto& field) { return field.name == name; });
        return found == owner->dynamic_fields.end() ? std::nullopt : std::optional<VjValue>(found->value);
    }
    bool remove_json_dynamic_field(VjValue object, std::string_view name, std::string& error) {
        error.clear(); if (!enter(error)) return false; Busy guard(busy_);
        if (!resolve(object, error)) return false;
        auto& fields = slots_[static_cast<std::uint32_t>(object.payload) - 1].entry->dynamic_fields;
        const auto found = std::find_if(fields.begin(), fields.end(),
            [name](const auto& field) { return field.name == name; });
        if (found == fields.end()) return false;
        fields.erase(found); return true;
    }
    // Rooted immutable views survive publication of new entries: Entry objects
    // stay at stable addresses even when the slot vector grows. Views must end
    // before collection or heap destruction; no operation mutates live backings.
    std::optional<StringView> string_info(VjValue value,std::string& error) const {
        error.clear();const auto* entry=resolve(value,error);if(!entry)return {};
        if(const auto* text=std::get_if<String>(&entry->data))return StringView(text->storage,text->offset,text->length,text->scalars);
        error="typed reference is not a String";return {};
    }
    std::optional<std::string_view> string(VjValue value, std::string& error,
        const char** terminated_backing=nullptr) const {
        error.clear();
        if(terminated_backing)*terminated_backing=nullptr;
        const auto* entry = resolve(value, error); if (!entry) return {};
        if (const auto* text = std::get_if<String>(&entry->data)) {
            const auto view=std::string_view(*text->storage).substr(text->offset,text->length);
            if(terminated_backing && text->offset+text->length==text->storage->size())
                *terminated_backing=view.data();
            return view;
        }
        error = "typed reference is not a String"; return {};
    }
    std::optional<std::span<const std::uint8_t>> bytes(VjValue value, std::string& error) const {
        error.clear();
        const auto* entry = resolve(value, error); if (!entry) return {};
        if (const auto* data = std::get_if<std::vector<std::uint8_t>>(&entry->data)) return std::span<const std::uint8_t>(*data);
        error = "typed reference is not Bytes"; return {};
    }
    std::optional<std::size_t> array_count(VjValue value, std::string& error) const {
        error.clear();
        const auto* entry = resolve(value, error); if (!entry) return {};
        if (const auto* array = std::get_if<Array>(&entry->data)) return array->count;
        error = "typed reference is not an Array"; return {};
    }
    class ArrayView final {
        friend class ComponentHeap;
        const Array* array_;
        explicit ArrayView(const Array& array) noexcept : array_(&array) {}
    public:
        std::size_t size() const noexcept { return array_->count; }
        std::optional<std::span<const std::uint64_t>> get(std::size_t index) const {
            if(index>=size())return {};
            return array_element_words(*array_,index);
        }
    };
    // Like other immutable heap views, the caller must end the borrow before collection.
    std::optional<ArrayView> array_view(std::uint32_t shape,VjValue value,std::string& error) const {
        error.clear();
        const auto* entry=resolve_checked(shape,value,error);if(!entry)return {};
        if(const auto* array=std::get_if<Array>(&entry->data))return ArrayView(*array);
        error="typed reference is not an Array";return {};
    }
    std::optional<std::span<const std::uint64_t>> array_element(VjValue value, std::size_t index, std::string& error) const {
        error.clear();
        const auto* entry = resolve(value, error); if (!entry) return {};
        const auto* array = std::get_if<Array>(&entry->data);
        if (!array || index >= array->count) { error = "typed array index is out of bounds"; return {}; }
        return array_element_words(*array, index);
    }
    std::optional<std::span<const std::uint64_t>> array_element(
        std::uint32_t expected_shape, VjValue value, std::uint64_t index, std::string& error) const {
        error.clear();
        const auto* entry = resolve_checked(expected_shape, value, error);
        if (!entry) return {};
        const auto* array = std::get_if<Array>(&entry->data);
        if (!array) {
            error = "typed reference is not an Array";
            return {};
        }
        if (index > INT64_MAX || index >= array->count) {
            error = "component array index requires a nonnegative in-bounds integer";
            return {};
        }
        return array_element_words(*array, static_cast<std::size_t>(index));
    }
    std::optional<std::span<const std::uint64_t>> array_words(VjValue value, std::string& error) const {
        error.clear();
        const auto* entry = resolve(value, error); if (!entry) return {};
        if (const auto* array = std::get_if<Array>(&entry->data)) {
            array_scratch_.clear();
            array_scratch_.reserve(array->count * array->stride);
            for (std::size_t first = 0; first < array->count; first += array_chunk_elements) {
                const auto index = first / array_chunk_elements;
                const auto& words = array->chunk(index)->words;
                array_scratch_.insert(array_scratch_.end(), words.begin(),
                    words.begin() + array->chunk_elements(index) * array->stride);
            }
            return std::span<const std::uint64_t>(array_scratch_);
        }
        error = "typed reference is not an Array"; return {};
    }
    bool collection_due(std::string& error, bool defer_soft_debt = false) const {
        error.clear();if(!enter(error))return false;
        if (std::getenv("VJ_COMPONENT_GC_STRESS")) return true;
        // Large product heaps must collect before their half-capacity limit:
        // association-heavy requests otherwise retain hundreds of thousands of
        // immutable string/array slots through one transaction. Use an eighth
        // capacity debt window so service workloads do not trigger a full root
        // traversal for every small allocation burst; the hard max_entries_
        // limit remains the allocation boundary. Keep small deterministic test
        // heaps on the original threshold.
        const auto budget = max_entries_ >= 65536
            ? std::max(std::uint32_t{1024}, max_entries_ / 8)
            : std::max(std::uint32_t{1}, max_entries_ / 2);
        if (defer_soft_debt) {
            const auto headroom = free_.size() + (std::size_t(max_entries_) - slots_.size());
            return allocation_debt_ >= std::uint64_t{2} * budget ||
                (allocation_debt_ != 0 && headroom <= budget);
        }
        return allocation_debt_>=budget;
    }
    std::uint64_t allocation_debt() const noexcept { return allocation_debt_; }
    std::uint64_t string_allocations() const noexcept { return string_allocations_; }
    std::uint64_t bytes_allocations() const noexcept { return bytes_allocations_; }
    std::uint64_t array_allocations() const noexcept { return array_allocations_; }
    std::uint64_t resource_allocations() const noexcept { return resource_allocations_; }
    AllocationOriginScope allocation_origin_scope(AllocationOrigin origin) noexcept {
        return AllocationOriginScope(*this, origin);
    }
    std::uint64_t origin_allocations(AllocationOrigin origin) const noexcept {
        return origin_allocations_[static_cast<std::size_t>(origin)];
    }
    void record_aggregate_function(AllocationOrigin origin, std::uint32_t function) noexcept {
        if (!vj::runtime::startup_trace_process_enabled()) return;
        if (origin == AllocationOrigin::AggregateBuild) {
            auto& count = aggregate_build_functions_[function];
            if (count != UINT64_MAX) ++count;
            if (count > aggregate_build_hot_count_) {
                aggregate_build_hot_count_ = count; aggregate_build_hot_function_ = function;
            }
        } else if (origin == AllocationOrigin::AggregateAppend) {
            auto& count = aggregate_append_functions_[function];
            if (count != UINT64_MAX) ++count;
            if (count > aggregate_append_hot_count_) {
                aggregate_append_hot_count_ = count; aggregate_append_hot_function_ = function;
            }
        }
    }
    std::uint32_t aggregate_build_hot_function() const noexcept { return aggregate_build_hot_function_; }
    std::uint32_t aggregate_append_hot_function() const noexcept { return aggregate_append_hot_function_; }
    std::uint64_t aggregate_build_hot_count() const noexcept { return aggregate_build_hot_count_; }
    std::uint64_t aggregate_append_hot_count() const noexcept { return aggregate_append_hot_count_; }
    bool allocation_blocked(std::string& error) const {
        error.clear();if(!enter(error))return false;
        return free_.empty() && slots_.size()>=max_entries_;
    }
    // A snapshot, not a reservation: the serialized owner must exclude
    // allocation, collection and reentry until its planned kernel completes.
    std::optional<std::size_t> available_entries(std::string& error) const {
        error.clear(); if (!enter(error)) return {};
        // Retired generation-exhausted slots are deliberately absent from free_.
        return free_.size() + (std::size_t(max_entries_) - slots_.size());
    }
    bool collect(const RootSource* roots, std::string& error);

};

} // namespace vj::engine::cpp

#include "vj/component_collection.hpp"
