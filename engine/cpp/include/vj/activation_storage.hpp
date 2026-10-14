#pragma once

#include <cstdint>
#include <memory_resource>
#include <span>
#include <type_traits>
#include <vector>

namespace vj::engine::cpp {

// A frame's views borrow this one allocation until its owner is destroyed.
class ActivationStorage {
    static_assert(sizeof(std::size_t) >= 8, "C++ execution requires a 64-bit target");
    static_assert(std::is_same_v<std::uint8_t, unsigned char>);
    std::size_t value_count_;
    std::size_t local_count_;
    std::pmr::vector<std::uint64_t> words_;

public:
    ActivationStorage(std::pmr::memory_resource* memory, std::uint32_t values,
                      std::uint32_t locals)
        : value_count_(values), local_count_(locals),
          words_(value_count_ + 2 * local_count_ +
                 (value_count_ + local_count_ + sizeof(std::uint64_t) - 1) /
                     sizeof(std::uint64_t), 0, memory) {}
    ActivationStorage(const ActivationStorage&) = delete;
    ActivationStorage& operator=(const ActivationStorage&) = delete;
    ActivationStorage(ActivationStorage&&) noexcept = default;
    ActivationStorage& operator=(ActivationStorage&&) = delete;

    std::span<std::uint64_t> slots() { return {words_.data(), value_count_}; }
    std::span<std::uint64_t> locals() {
        return local_count_ ? std::span(words_.data() + value_count_, local_count_)
                            : std::span<std::uint64_t>{};
    }
    std::span<std::uint64_t> cells() {
        return local_count_ ? std::span(words_.data() + value_count_ + local_count_, local_count_)
                            : std::span<std::uint64_t>{};
    }
    std::span<std::uint8_t> initialized_slots() {
        return value_count_ ? std::span(reinterpret_cast<std::uint8_t*>(
            words_.data() + value_count_ + 2 * local_count_), value_count_)
                            : std::span<std::uint8_t>{};
    }
    std::span<std::uint8_t> initialized_locals() {
        return local_count_ ? std::span(reinterpret_cast<std::uint8_t*>(
            words_.data() + value_count_ + 2 * local_count_) + value_count_, local_count_)
                            : std::span<std::uint8_t>{};
    }
};

} // namespace vj::engine::cpp
