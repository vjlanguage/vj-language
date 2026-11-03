#ifndef VJ_CPP_ROOT_LIVE_SET_HPP
#define VJ_CPP_ROOT_LIVE_SET_HPP

#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <span>
#include <vector>
#include "vj/component_candidate_allocator.hpp"

namespace vj::engine::cpp {

// Owned membership bits for fixed-size compiler dataflow sets.
class RootLiveSet final {
public:
    explicit RootLiveSet(std::size_t size, int initial = 0)
        : RootLiveSet(size, initial, {}) {}
    RootLiveSet(std::size_t size, int initial,
        std::shared_ptr<ComponentCandidateMemory> memory)
        : size_(size), words_(ComponentCandidateAllocator<std::uint64_t>{memory}) {
        words_.assign(size / 64 + (size % 64 != 0), initial ? UINT64_MAX : 0);
        if (initial && size % 64) words_.back() &= (std::uint64_t{1} << (size % 64)) - 1;
    }
    RootLiveSet(std::size_t size, std::span<std::uint64_t> scratch)
        : RootLiveSet(size, scratch, {}) {}
    RootLiveSet(std::size_t size, std::span<std::uint64_t> scratch,
        std::shared_ptr<ComponentCandidateMemory> memory)
        : size_(size), words_(ComponentCandidateAllocator<std::uint64_t>{std::move(memory)}),
          scratch_(scratch), borrowed_(true) {
        assert(scratch.size() >= word_count());
        reset();
    }
    RootLiveSet(const RootLiveSet& other)
        : size_(other.size_), words_(other.words_.get_allocator()) {
        words_.assign(other.word_span().begin(), other.word_span().end());
    }
    RootLiveSet& operator=(const RootLiveSet& other) {
        if (this == &other) return *this;
        if (size_ != other.size_ || borrowed_) {
            size_ = other.size_;
            words_.assign(other.word_span().begin(), other.word_span().end());
            scratch_ = {};
            borrowed_ = false;
        } else {
            words_.assign(other.word_span().begin(), other.word_span().end());
        }
        return *this;
    }
    RootLiveSet(RootLiveSet&& other) noexcept
        : size_(other.size_), words_(std::move(other.words_)), scratch_(other.scratch_), borrowed_(other.borrowed_) {
        other.size_ = 0;
        other.scratch_ = {};
        other.borrowed_ = false;
    }
    RootLiveSet& operator=(RootLiveSet&& other) noexcept {
        if (this == &other) return *this;
        size_ = other.size_;
        if (other.borrowed_) {
            words_.clear();
            scratch_ = other.scratch_;
            borrowed_ = true;
        } else {
            words_ = std::move(other.words_);
            scratch_ = {};
            borrowed_ = false;
        }
        other.size_ = 0;
        other.scratch_ = {};
        other.borrowed_ = false;
        return *this;
    }
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] bool operator[](std::size_t index) const noexcept {
        assert(index < size_);
        return (word_span()[index / 64] & (std::uint64_t{1} << (index % 64))) != 0;
    }
    class Reference final {
    public:
        Reference(std::uint64_t& word, std::uint64_t mask) : word_(word), mask_(mask) {}
        operator bool() const noexcept { return (word_ & mask_) != 0; }
        Reference& operator=(bool value) noexcept {
            if (value) word_ |= mask_; else word_ &= ~mask_;
            return *this;
        }
        Reference& operator=(const Reference& other) noexcept {
            return *this = static_cast<bool>(other);
        }
    private:
        std::uint64_t& word_;
        std::uint64_t mask_;
    };
    Reference operator[](std::size_t index) noexcept {
        assert(index < size_);
        return Reference(word_span()[index / 64], std::uint64_t{1} << (index % 64));
    }
    void merge(const RootLiveSet& other) noexcept {
        assert(size_ == other.size_);
        for (std::size_t i = 0; i < word_count(); ++i) word_span()[i] |= other.word_span()[i];
    }
    void reset() noexcept {
        std::fill(word_span().begin(), word_span().end(), std::uint64_t{0});
    }
    void set_all() noexcept {
        std::fill(word_span().begin(), word_span().end(), UINT64_MAX);
        if (size_ % 64 && !word_span().empty())
            word_span().back() &= (std::uint64_t{1} << (size_ % 64)) - 1;
    }
    void assign_from(const RootLiveSet& other) noexcept {
        assert(size_ == other.size_);
        std::copy(other.word_span().begin(), other.word_span().end(), word_span().begin());
    }
    void transfer(const RootLiveSet& uses, const RootLiveSet& out,
                  const RootLiveSet& definitions) noexcept {
        assert(size_ == uses.size_ && size_ == out.size_ && size_ == definitions.size_);
        for (std::size_t i = 0; i < word_count(); ++i)
            word_span()[i] = uses.word_span()[i] | (out.word_span()[i] & ~definitions.word_span()[i]);
    }
    template<class Visitor>
    void for_each_set(Visitor&& visitor) const {
        for (std::size_t i = 0; i < word_count(); ++i) {
            auto word = word_span()[i];
            while (word) {
                const auto index = i * 64 + std::countr_zero(word);
                visitor(index);
                word &= word - 1;
            }
        }
    }
    bool operator==(const RootLiveSet& other) const noexcept {
        return size_ == other.size_ && std::equal(word_span().begin(), word_span().end(), other.word_span().begin());
    }
private:
    std::size_t size_;
    std::vector<std::uint64_t, ComponentCandidateAllocator<std::uint64_t>> words_;
    std::span<std::uint64_t> scratch_;
    bool borrowed_ = false;
    [[nodiscard]] std::size_t word_count() const noexcept {
        return size_ / 64 + (size_ % 64 != 0);
    }
    [[nodiscard]] std::span<std::uint64_t> word_span() noexcept {
        return borrowed_ ? scratch_.first(word_count()) : std::span<std::uint64_t>(words_);
    }
    [[nodiscard]] std::span<const std::uint64_t> word_span() const noexcept {
        return borrowed_ ? std::span<const std::uint64_t>(scratch_.first(word_count())) : std::span<const std::uint64_t>(words_);
    }
};

} // namespace vj::engine::cpp
#endif
