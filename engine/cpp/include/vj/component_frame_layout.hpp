#pragma once

#include "vj/checked_value_layout.hpp"
#include <memory>
#include <atomic>
#include <cstdio>
#include <array>

namespace vj::engine::cpp {

// Immutable function-frame metadata, shared by all its activations and call
// sites. Admission owns type-word resolution; frame creation only allocates its
// component storage. Layout identity is scoped by this retained shape owner.
class ComponentFrameLayout final {
public:
    inline static std::atomic<const ComponentFrameLayout*> diagnostic_frames[128]{};
    inline static std::array<std::array<ValueRange, 512>, 128> diagnostic_ranges{};
    inline static std::array<std::size_t, 128> diagnostic_sizes{};
    inline static std::atomic<unsigned> diagnostic_count{0};
    static void diagnostic_track(const ComponentFrameLayout* value) {
        const auto index=diagnostic_count.fetch_add(1,std::memory_order_relaxed);
        if(index<128) {
            diagnostic_sizes[index]=std::min<std::size_t>(value->ranges_.values.size(),512);
            std::copy_n(value->ranges_.values.begin(),diagnostic_sizes[index],diagnostic_ranges[index].begin());
            diagnostic_frames[index].store(value,std::memory_order_release);
            diagnostic_value_ranges[index].store(const_cast<ValueRange*>(value->ranges_.values.data()),std::memory_order_release);
        }
    }
    static void diagnostic_diff(const ComponentFrameLayout* value) {
        for(unsigned index=0;index<128;++index) {
            if(diagnostic_frames[index].load(std::memory_order_acquire)!=value) continue;
            unsigned changes=0;
            for(std::size_t slot=0;slot<diagnostic_sizes[index];++slot) {
                const auto before=diagnostic_ranges[index][slot], after=value->ranges_.values[slot];
                if(before.shape!=after.shape || before.offset!=after.offset) {
                    std::fprintf(stderr,"literal-range-change slot=%zu before=%u/%u after=%u/%u\n",
                        slot,before.shape,before.offset,after.shape,after.offset);
                    ++changes;
                }
            }
            std::fprintf(stderr,"literal-range-change-count=%u\n",changes);
        }
    }
    ~ComponentFrameLayout() {
        for(auto& frame:diagnostic_frames)
            if(frame.load(std::memory_order_acquire)==this) {
                std::fprintf(stderr,"literal-frame-destroyed frame=%p ranges=%p shape=%u\n",static_cast<const void*>(this),
                    static_cast<const void*>(ranges_.values.data()),ranges_.values.size()>42 ? ranges_.values[42].shape : UINT32_MAX);
                frame.store(nullptr,std::memory_order_release);
            }
    }
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    struct Storage {
        std::size_t component_words,values,flag_words,traversal_words,total_words;
        std::size_t binding_offset,binding_words;
    };
public:
    static_assert(sizeof(std::size_t)>=8,"frame storage admission requires a 64-bit target");
private:
    std::shared_ptr<const CheckedValueLayouts> owner_;
    ValueFrameLayout ranges_;
    CandidateVector<std::uint32_t> binding_indices_;
    CandidateVector<std::uint32_t> reference_values_;
    Storage storage_;
    static Storage storage_for(const CheckedValueLayouts& owner,const ValueFrameLayout& ranges,std::size_t bindings){
        std::uint32_t depth=0;
        for(const auto range:ranges.values)if(range.shape!=UINT32_MAX)
            depth=std::max(depth,owner.layouts()[range.shape].traversal_depth);
        const auto words=std::size_t(ranges.words),values=ranges.values.size();
        const auto flags=(2*values+sizeof(std::uint64_t)-1)/sizeof(std::uint64_t);
        const auto traversal=2*std::size_t(depth);
        const auto binding_offset=2*words+flags+traversal;
        return {words,values,flags,traversal,std::max(std::size_t{1},binding_offset+bindings),binding_offset,bindings};
    }
public:
    ComponentFrameLayout(std::shared_ptr<const CheckedValueLayouts> owner, ValueFrameLayout ranges,
        CandidateVector<std::uint32_t> indices,std::size_t bindings,
        std::shared_ptr<ComponentCandidateMemory> memory)
        : owner_(std::move(owner)), ranges_(std::move(ranges)),binding_indices_(std::move(indices)),
          reference_values_(ComponentCandidateAllocator<std::uint32_t>{memory}),
          storage_(storage_for(*owner_,ranges_,bindings)) {
        reference_values_.reserve(ranges_.values.size());
        for(std::uint32_t value=0;value<ranges_.values.size();++value){
            const auto shape=ranges_.values[value].shape;
            if(shape!=UINT32_MAX && owner_->layouts()[shape].contains_references)
                reference_values_.push_back(value);
        }
    }
    [[nodiscard]] static std::shared_ptr<const ComponentFrameLayout> freeze(
        std::shared_ptr<const CheckedValueLayouts> owner,
        std::span<const std::uint32_t> type_words, std::uint32_t max_words, std::string& error,
        std::span<const std::uint32_t> shared_values={},
        std::shared_ptr<ComponentCandidateMemory> candidate_memory={}) {
        error.clear();
        if (!owner || type_words.size() > UINT32_MAX) {
            error = "frame layout requires a retained shape owner and bounded state table"; return {};
        }
        const auto memory = candidate_memory ? std::move(candidate_memory) : owner->candidate_memory();
        auto ranges = owner->frame_from_type_words(type_words, max_words, error, memory);
        if (!ranges) return {};
        // max_words bounds value payload plus shared-cell payloads. Flags and
        // traversal scratch are separately derived from bounded type metadata.
        if(shared_values.size()>max_words-ranges->words){
            error="frame shared bindings exceed its payload budget";return {};
        }
        CandidateVector<std::uint32_t> indices{ComponentCandidateAllocator<std::uint32_t>{memory}};
        if(!shared_values.empty())indices.assign(type_words.size(),UINT32_MAX);
        for(std::size_t index=0;index<shared_values.size();++index){
            const auto value=shared_values[index];
            if(value>=type_words.size() || !type_words[value] || indices[value]!=UINT32_MAX){
                error="frame shared binding requires a unique admitted value";return {};
            }
            indices[value]=static_cast<std::uint32_t>(index);
        }
        auto layout = component_candidate_make_shared<ComponentFrameLayout>(memory,
            std::move(owner),std::move(*ranges),std::move(indices),shared_values.size(),memory);
        return layout;
    }
    [[nodiscard]] static std::shared_ptr<const ComponentFrameLayout> restore_authenticated(
        std::shared_ptr<const CheckedValueLayouts> owner, ValueFrameLayout ranges,
        std::vector<std::uint32_t> binding_indices, std::uint32_t max_words, std::string& error) {
        error.clear();
        if (!owner || ranges.words > max_words || ranges.values.size() > UINT32_MAX ||
            binding_indices.size() != ranges.values.size()) {
            error = "authenticated frame image has invalid bounds";
            return {};
        }
        std::size_t binding_count = 0;
        std::vector<std::uint8_t> seen;
        for (const auto binding : binding_indices)
            if (binding != UINT32_MAX) {
                if (binding >= binding_indices.size()) {
                    error = "authenticated frame image binding is outside its frame";
                    return {};
                }
                if (binding >= seen.size()) seen.resize(binding + 1, 0);
                if (seen[binding]) {
                    error = "authenticated frame image contains duplicate bindings";
                    return {};
                }
                seen[binding] = 1;
                binding_count = std::max(binding_count, static_cast<std::size_t>(binding) + 1);
            }
        std::vector<std::pair<std::uint32_t, std::uint32_t>> occupied;
        occupied.reserve(ranges.values.size());
        for (const auto range : ranges.values) {
            if (range.shape == UINT32_MAX) continue;
            if (range.shape >= owner->layouts().size() ||
                range.offset > ranges.words ||
                owner->layouts()[range.shape].words > ranges.words - range.offset) {
                error = "authenticated frame image value range is invalid";
                return {};
            }
            const auto end = range.offset + owner->layouts()[range.shape].words;
            occupied.emplace_back(range.offset, end);
        }
        // Serialized ranges are untrusted input. Validate overlap in
        // O(n log n) rather than comparing every range with all previous
        // ranges; large frames must not turn artifact startup into a quadratic
        // validation pass.
        std::sort(occupied.begin(), occupied.end(),
            [](const auto left, const auto right) {
                return left.first < right.first ||
                    (left.first == right.first && left.second < right.second);
            });
        for (std::size_t index = 1; index < occupied.size(); ++index)
            if (occupied[index - 1].second > occupied[index].first) {
                error = "authenticated frame image value ranges overlap";
                return {};
            }
        if (binding_count > max_words - ranges.words) {
            error = "authenticated frame image bindings exceed its payload budget";
            return {};
        }
        CandidateVector<std::uint32_t> admitted_indices{
            binding_indices.begin(), binding_indices.end(), ComponentCandidateAllocator<std::uint32_t>{}};
        auto layout = component_candidate_make_shared<ComponentFrameLayout>({},
            std::move(owner), std::move(ranges), std::move(admitted_indices), binding_count,
            std::shared_ptr<ComponentCandidateMemory>{});
        return layout;
    }
    [[nodiscard]] const auto& owner() const noexcept { return owner_; }
    [[nodiscard]] std::shared_ptr<ComponentCandidateMemory> candidate_memory() const noexcept {
        return binding_indices_.get_allocator().memory();
    }
    [[nodiscard]] const Storage& storage() const noexcept { return storage_; }
    [[nodiscard]] const ValueFrameLayout& ranges() const noexcept { return ranges_; }
    [[nodiscard]] std::span<const std::uint32_t> reference_values() const noexcept { return reference_values_; }
    [[nodiscard]] std::uint32_t binding_index(std::uint32_t value) const noexcept {
        return value<binding_indices_.size()?binding_indices_[value]:UINT32_MAX;
    }
    [[nodiscard]] std::span<const std::uint32_t> binding_indices() const noexcept {
        return binding_indices_;
    }
};

} // namespace vj::engine::cpp
