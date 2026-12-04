#ifndef VJ_CPP_CHECKED_PROGRAM_LITERALS_HPP
#define VJ_CPP_CHECKED_PROGRAM_LITERALS_HPP

#include "vj/checked_function_tables.hpp"
#include "vj/component_candidate_allocator.hpp"
#include "vj/value_store.hpp"
#include "vj/utf8_scalars.hpp"

#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace vj::engine::cpp {

// Compilation-owned bytes. STRING_CONSTANT immediates in checked tables are
// indices into this pool, never process-local ValueStore handles.
class CheckedProgramLiterals final {
public:
    using String = std::basic_string<char, std::char_traits<char>, ComponentCandidateAllocator<char>>;
    using Strings = std::vector<String, ComponentCandidateAllocator<String>>;

private:
    std::shared_ptr<ComponentCandidateMemory> memory_;
    Strings strings_;

public:
    CheckedProgramLiterals() = default;
    explicit CheckedProgramLiterals(std::shared_ptr<ComponentCandidateMemory> memory)
        : memory_(std::move(memory)),
          strings_(ComponentCandidateAllocator<String>{memory_}) {}
    CheckedProgramLiterals(const CheckedProgramLiterals& other)
        : CheckedProgramLiterals(other.memory_) {
        std::string error;
        if (!append_from(other.strings(), error)) throw std::length_error(error);
    }
    CheckedProgramLiterals& operator=(const CheckedProgramLiterals& other) {
        if (this == &other) return *this;
        CheckedProgramLiterals replacement{memory_};
        std::string error;
        if (!replacement.append_from(other.strings(), error)) throw std::length_error(error);
        strings_.swap(replacement.strings_);
        return *this;
    }
    CheckedProgramLiterals(CheckedProgramLiterals&& other) noexcept
        : memory_(other.memory_), strings_(std::move(other.strings_)) {}
    CheckedProgramLiterals& operator=(CheckedProgramLiterals&& other) noexcept {
        if (this == &other) return *this;
        strings_ = std::move(other.strings_);
        memory_ = other.memory_;
        return *this;
    }

    [[nodiscard]] CheckedProgramLiterals clone_into(
        const std::shared_ptr<ComponentCandidateMemory>& memory) const {
        CheckedProgramLiterals result{memory};
        std::string error;
        if (!result.append_from(strings(), error)) throw std::length_error(error);
        return result;
    }
    void rebind_private_allocator(const std::shared_ptr<ComponentCandidateMemory>& memory) {
        Strings replacement{ComponentCandidateAllocator<String>{memory}};
        replacement.reserve(strings_.capacity());
        for (auto& value : strings_) replacement.push_back(std::move(value));
        strings_.swap(replacement);
        memory_ = memory;
    }
    [[nodiscard]] CheckedProgramLiterals prefix(std::size_t count) const {
        if (count > strings_.size()) throw std::out_of_range("literal prefix exceeds pool size");
        CheckedProgramLiterals result{memory_};
        std::string error;
        if (!result.append_from(strings().first(count), error)) throw std::length_error(error);
        return result;
    }

    [[nodiscard]] std::optional<std::uint32_t> append(
        std::string_view bytes, std::string& error) {
        if (!utf8_scalar_count(bytes)) {
            error = "checked String literal requires valid UTF-8";
            return std::nullopt;
        }
        if (strings_.size() >= UINT32_MAX) {
            error = "checked program literal table exceeds the identity limit";
            return std::nullopt;
        }
        const auto identity = static_cast<std::uint32_t>(strings_.size());
        strings_.emplace_back(bytes, ComponentCandidateAllocator<char>{memory_});
        return identity;
    }
    [[nodiscard]] std::span<const String> strings() const noexcept {
        return strings_;
    }
    template<class SourceString>
    bool append_from(std::span<const SourceString> source, std::string& error) {
        if (source.size() > UINT32_MAX - strings_.size()) {
            error = "checked program literal table exceeds the identity limit";
            return false;
        }
        for (const auto& bytes : source)
            if (!utf8_scalar_count(bytes)) {
                error = "checked String literal requires valid UTF-8";
                return false;
            }
        // Copy only the added pool before changing this owner. Staging also
        // permits a source span borrowed from this pool across reserve().
        Strings added{ComponentCandidateAllocator<String>{memory_}};
        added.reserve(source.size());
        for (const auto& bytes : source)
            added.emplace_back(std::string_view{bytes}, ComponentCandidateAllocator<char>{memory_});
        strings_.reserve(strings_.size() + added.size());
        for (auto& bytes : added)
            strings_.push_back(std::move(bytes));
        return true;
    }
    template<class SourceString, class Allocator>
    bool append_from(const std::vector<SourceString, Allocator>& source, std::string& error) {
        return append_from(std::span<const SourceString>{source}, error);
    }

};

// Pure pool-reference admission, shared by program publication and binding.
[[nodiscard]] inline bool validate_string_literal_references(const CheckedProgramLiterals& literals,
    std::span<const CheckedFunctionTables> functions, std::string& error) {
    error.clear();
    for (const auto& function : functions)
        for (const auto& instruction : function.instructions)
            if (instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT &&
                (instruction.result_type != VJ_CPP_SCALAR_STRING || instruction.immediate < 0 ||
                 static_cast<std::uint64_t>(instruction.immediate) >= literals.strings().size())) {
                error = "checked string constant has an invalid literal identity or type";
                return false;
            }
    return true;
}

// Derived execution storage. Checked tables remain unchanged; only instruction
// arrays containing literals need replacement. ABI views borrow this stable
// owner and must be reacquired after moving it. The ValueStore outlives it.
class BoundProgramLiterals final {
public:
    [[nodiscard]] static std::optional<BoundProgramLiterals> bind(
        const CheckedProgramLiterals& literals,
        std::span<const CheckedFunctionTables> functions, ValueStore& values,
        std::string& error) {
        error.clear();
        const auto strings = literals.strings();
        if (!validate_string_literal_references(literals, functions, error)) return std::nullopt;
        BoundProgramLiterals result;
        result.roots_.reserve(strings.size());
        for (const auto& bytes : strings) {
            const auto value = values.make_string(bytes, error);
            if (!value) return std::nullopt;
            result.roots_.push_back(*value);
        }
        result.instructions_.resize(functions.size());
        for (std::size_t index = 0; index < functions.size(); ++index) {
            const auto& source = functions[index].instructions;
            bool has_literals = false;
            for (const auto& instruction : source)
                has_literals |= instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT;
            if (!has_literals) continue;
            auto& instructions = result.instructions_[index];
            instructions.assign(source.begin(), source.end());
            for (auto& instruction : instructions)
                if (instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT)
                    instruction.immediate = std::bit_cast<std::int64_t>(
                        result.roots_[static_cast<std::size_t>(instruction.immediate)].payload);
        }
        return result;
    }

    [[nodiscard]] std::span<const VjValue> roots() const noexcept { return roots_; }
    [[nodiscard]] std::span<const VjCppScalarCfgInstruction> instructions(
        std::size_t function) const noexcept { return instructions_[function]; }

private:
    std::vector<VjValue> roots_;
    std::vector<std::vector<VjCppScalarCfgInstruction>> instructions_;
};

} // namespace vj::engine::cpp
#endif
