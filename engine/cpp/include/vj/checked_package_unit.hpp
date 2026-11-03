#ifndef VJ_CHECKED_PACKAGE_UNIT_HPP
#define VJ_CHECKED_PACKAGE_UNIT_HPP

#include "vj/checked_source_program.hpp"
#include "vj/component_candidate_allocator.hpp"

#include <memory>
#include <new>
#include <optional>
#include <algorithm>
#include <span>
#include <string>
#include <vector>
#include <unordered_set>

namespace vj::engine::cpp {

// A package capability retains immutable checked table storage. A linked
// generation may share that storage among logical package views; local symbols
// select exact physical slots without copying or mutating executable bodies.
class CheckedPackageUnit final {
public:
    struct Binding final { std::uint64_t symbol; std::uint32_t slot; };
    struct GlobalBinding final { CheckedGlobalBinding binding; std::uint32_t slot; };
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
private:
    CheckedPackageId identity_{};
    std::shared_ptr<const CheckedSourceProgram> program_;
    CandidateVector<Binding> functions_;
    CandidateVector<GlobalBinding> globals_;

    CheckedPackageUnit(CheckedPackageId identity,
        std::shared_ptr<const CheckedSourceProgram> program,
        CandidateVector<Binding> functions, CandidateVector<GlobalBinding> globals)
        : identity_(identity), program_(std::move(program)),
          functions_(std::move(functions)), globals_(std::move(globals)) {}

public:
    // A linked artifact already contains one authenticated flattened program.
    // Build an exact symbol-to-slot view without copying runtime bodies.
    // Package functions may be interleaved with other owners in physical storage.
    static std::shared_ptr<const CheckedPackageUnit> create_view(
        CheckedPackageId identity,
        std::shared_ptr<const CheckedSourceProgram> program,
        CandidateVector<Binding> bindings, std::string& error,
        CandidateVector<CheckedGlobalBinding> globals = {},
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        error.clear();
        if (!program || !program->body_owner_complete() || bindings.empty() ||
            bindings.size() > program->functions().size()) {
            error = "package view requires a complete authenticated body owner";
            return {};
        }
        if (bindings.get_allocator().memory().get() != memory.get() ||
            globals.get_allocator().memory().get() != memory.get()) {
            error = "package view rows do not use their component allocation owner";
            return {};
        }
        std::sort(bindings.begin(),bindings.end(),[](const auto& a,const auto& b) {return a.symbol<b.symbol;});
        std::unordered_set<std::uint32_t, std::hash<std::uint32_t>, std::equal_to<std::uint32_t>,
            ComponentCandidateAllocator<std::uint32_t>> seen(0, std::hash<std::uint32_t>{},
                std::equal_to<std::uint32_t>{},
                ComponentCandidateAllocator<std::uint32_t>{memory});
        seen.reserve(bindings.size());
        for (std::size_t i=0;i<bindings.size();++i)
            if (bindings[i].slot>=program->functions().size() || !seen.insert(bindings[i].slot).second ||
                (i && bindings[i-1].symbol==bindings[i].symbol)) {
                error="package view symbol or physical slot is invalid or duplicated";return {};
            }
        std::unordered_set<CheckedGlobalId, CheckedGlobalIdHash, std::equal_to<CheckedGlobalId>,
            ComponentCandidateAllocator<CheckedGlobalId>> global_ids(0, CheckedGlobalIdHash{},
                std::equal_to<CheckedGlobalId>{},
                ComponentCandidateAllocator<CheckedGlobalId>{memory});
        global_ids.reserve(globals.size());
        CandidateVector<GlobalBinding> global_slots{
            ComponentCandidateAllocator<GlobalBinding>{memory}};
        global_slots.reserve(globals.size());
        for (const auto& global : globals) {
            if (global.role != CheckedGlobalRole::Definition || global.id.package != identity ||
                !global_ids.insert(global.id).second) {
                error = "package view global definitions are invalid or duplicated";
                return {};
            }
            const auto& rows = program->owned_tables().global_bindings_;
            const auto found = std::find(rows.begin(), rows.end(), global);
            if (found == rows.end()) {
                error = "package view global definition is absent from linked storage";
                return {};
            }
            global_slots.push_back({global, static_cast<std::uint32_t>(found - rows.begin())});
        }
        std::sort(global_slots.begin(), global_slots.end(), [](const auto& a, const auto& b) {
            return a.binding.id.symbol < b.binding.id.symbol;
        });
        if (!memory) return std::shared_ptr<const CheckedPackageUnit>(
            new CheckedPackageUnit(identity, std::move(program), std::move(bindings),
                std::move(global_slots)));
        void* storage = memory->allocate(sizeof(CheckedPackageUnit), alignof(CheckedPackageUnit));
        CheckedPackageUnit* unit = nullptr;
        try {
            unit = ::new (storage) CheckedPackageUnit(identity, std::move(program),
                std::move(bindings), std::move(global_slots));
        } catch (...) {
            memory->deallocate(storage, sizeof(CheckedPackageUnit), alignof(CheckedPackageUnit));
            throw;
        }
        const auto destroy = [memory](const CheckedPackageUnit* value) noexcept {
            auto* mutable_value = const_cast<CheckedPackageUnit*>(value);
            mutable_value->~CheckedPackageUnit();
            memory->deallocate(mutable_value, sizeof(CheckedPackageUnit), alignof(CheckedPackageUnit));
        };
        return std::shared_ptr<const CheckedPackageUnit>(unit, destroy,
            ComponentCandidateAllocator<std::byte>{memory});
    }

    [[nodiscard]] const CheckedPackageId& identity() const noexcept { return identity_; }
    [[nodiscard]] const std::shared_ptr<const CheckedSourceProgram>& program() const noexcept {
        return program_;
    }
    [[nodiscard]] std::size_t function_count() const noexcept {
        return functions_.size();
    }
    [[nodiscard]] std::span<const Binding> bindings() const noexcept {return functions_;}
    [[nodiscard]] std::span<const GlobalBinding> global_definitions() const noexcept { return globals_; }
    [[nodiscard]] std::optional<std::uint32_t> global_physical_slot(const CheckedGlobalId& id) const noexcept {
        const auto found = std::lower_bound(globals_.begin(), globals_.end(), id.symbol,
            [](const auto& item, std::uint64_t symbol) { return item.binding.id.symbol < symbol; });
        if (found == globals_.end() || found->binding.id != id) return {};
        return found->slot;
    }
    [[nodiscard]] std::optional<std::uint32_t> physical_slot(std::uint64_t symbol) const noexcept {
        const auto found=std::lower_bound(functions_.begin(),functions_.end(),symbol,
            [](const auto& item,std::uint64_t value) {return item.symbol<value;});
        if (found==functions_.end() || found->symbol!=symbol) return {};
        return found->slot;
    }
    [[nodiscard]] bool contains_symbol(std::uint64_t symbol) const noexcept {
        return physical_slot(symbol).has_value();
    }
    [[nodiscard]] std::optional<std::uint32_t> signature_word(std::uint64_t symbol) const noexcept {
        const auto index=physical_slot(symbol);
        const auto& signatures=program_->owned_tables().function_signatures_;
        if (!index || *index>=signatures.size()) return {};
        return signatures[*index];
    }
    [[nodiscard]] std::optional<bool> asynchronous(std::uint64_t symbol) const noexcept {
        const auto index=physical_slot(symbol);if (!index) return {};
        return program_->functions()[*index].descriptor.asynchronous!=0;
    }
};

} // namespace vj::engine::cpp

#endif
