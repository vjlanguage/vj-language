#pragma once

#include "vj/checked_program_tables.hpp"
#include "vj/checked_cfg_admission.hpp"
#include "vj/checked_type_graph_linker.hpp"
#include "vj/checked_linked_program.hpp"
#include "vj/checked_module_initialization_binding.hpp"
#include "vj/checked_cfg_type_transfer.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/language_runtime.hpp"
#include <limits>
#include <memory_resource>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace vj::engine::cpp {

// Relocates self-contained package tables into one executable catalogue. This
// is a linker, not a second semantic checker: every package must already have
// passed owned-table admission. References that are package-local are rebased
// transactionally; host identities remain host identities.
class CheckedProgramTablesLinker final {
    static bool add_u32(std::uint32_t value, std::uint32_t base,
        std::uint32_t& out) noexcept {
        if (value > std::numeric_limits<std::uint32_t>::max() - base) return false;
        out = value + base; return true;
    }

    static std::optional<std::uint32_t> relocate_type_word(
        const CheckedTypeGraph& source, const CheckedTypeGraph& linked,
        std::span<const std::uint32_t> raw_remap, std::uint32_t word) {
        if (!word) return 0u;
        const auto node = source.canonical_node(word);
        if (!node || *node >= raw_remap.size()) return std::nullopt;
        return linked.identity(raw_remap[*node]);
    }

    static std::optional<std::uint32_t> relocate_interface_identity(
        const CheckedTypeGraph& source, const CheckedTypeGraph& linked,
        std::span<const std::uint32_t> raw_remap, std::uint32_t word) {
        if (!word || word - 1 >= raw_remap.size() || word - 1 >= source.nodes().size())
            return std::nullopt;
        const auto node = word - 1;
        if (!checked_type_node_is_interface_nominal(source.nodes()[node]))
            return std::nullopt;
        return linked.identity(raw_remap[node]);
    }

public:
    using CandidateGlobalMap = std::vector<std::uint32_t,
        ComponentCandidateAllocator<std::uint32_t>>;
    using CandidateGlobalMaps = std::vector<CandidateGlobalMap,
        ComponentCandidateAllocator<CandidateGlobalMap>>;

    // Explicit rows borrow caller-owned immutable metadata for this synchronous
    // link. A storage chunk may span packages; symbols are never table offsets.
    struct StorageInput final {
        const CheckedProgramTables* tables = nullptr;
        std::span<const CheckedFunctionId> function_identities;
        const CheckedStorageTypeRows* admitted_storage_types = nullptr;
        const CheckedTypeTransferResult* admitted_types = nullptr;
        const CheckedTypePathRelocations* type_path_relocations = nullptr;
    };

    struct FunctionRelocationBases final {
        std::uint32_t function = 0;
        std::uint32_t global = 0;
        std::uint32_t capture = 0;
        std::size_t literal = 0;
        std::shared_ptr<const CandidateGlobalMap> global_map;
    };

    struct DeferredBodyPublication final {
        CheckedFunctionTables body;
        CheckedProgramLiterals literals;
        std::vector<VjCppScalarCfgCapture> captures;
        std::vector<std::uint32_t> capture_types;

        [[nodiscard]] bool coherent() const noexcept {
            return captures.size() == capture_types.size();
        }
    };

    // Relocate storage references in one private body. Type/layout words stay
    // in the source domain until relocate_function_types. This primitive handles
    // deferred bodies; full package linking still owns cross-package type
    // remapping and admission. It deliberately copies the body and never
    // mutates the private lowering result.
    [[nodiscard]] static std::optional<CheckedFunctionTables> relocate_function(
        const CheckedFunctionTables& source,
        std::size_t source_literal_count,
        const FunctionRelocationBases& bases,
        std::string& error,
        std::size_t source_capture_count = 0,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {}) {
        error.clear();
        CheckedFunctionTables result = memory ? source.clone_into(memory) : source;
        for (auto& instruction : result.instructions) {
            if (instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT) {
                if (instruction.immediate < 0 ||
                    static_cast<std::uint64_t>(instruction.immediate) >= source_literal_count ||
                    bases.literal > static_cast<std::size_t>(INT64_MAX) -
                        static_cast<std::uint64_t>(instruction.immediate)) {
                    error = "deferred body relocation found an invalid string literal identity";
                    return std::nullopt;
                }
                instruction.immediate += static_cast<std::int64_t>(bases.literal);
            }
            if (instruction.opcode == VJ_CPP_OPCODE_FUNCTION_ID) {
                std::uint32_t relocated = 0;
                if (instruction.immediate < 0 ||
                    static_cast<std::uint64_t>(instruction.immediate) > UINT32_MAX ||
                    !add_u32(static_cast<std::uint32_t>(instruction.immediate),
                        bases.function, relocated)) {
                    error = "deferred body relocation found an invalid function identity";
                    return std::nullopt;
                }
                instruction.immediate = relocated;
            }
            if (instruction.opcode == VJ_CPP_OPCODE_FUNCTION_ID ||
                instruction.opcode == VJ_CPP_OPCODE_CALL_DIRECT ||
                instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
                if (!add_u32(instruction.target_function, bases.function, instruction.target_function)) {
                    error = "deferred body relocation found a function target overflow";
                    return std::nullopt;
                }
            }
            if (instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
                if (instruction.reserved > source_capture_count ||
                    instruction.reserved2 > source_capture_count - instruction.reserved) {
                    error = "deferred body relocation found an invalid capture range";
                    return std::nullopt;
                }
                if (!add_u32(instruction.reserved, bases.capture, instruction.reserved)) {
                    error = "deferred body relocation found a capture range overflow";
                    return std::nullopt;
                }
            }
            if (instruction.opcode == VJ_CPP_OPCODE_LOAD_GLOBAL ||
                instruction.opcode == VJ_CPP_OPCODE_STORE_GLOBAL) {
                if (bases.global_map) {
                    if (instruction.local_slot >= bases.global_map->size()) {
                        error = "deferred body relocation has no exact global binding"; return std::nullopt;
                    }
                    instruction.local_slot = (*bases.global_map)[instruction.local_slot];
                } else if (!add_u32(instruction.local_slot, bases.global, instruction.local_slot)) {
                    error = "deferred body relocation found a global index overflow"; return std::nullopt;
                }
            }
        }
        return result;
    }

    // Relocate a body and its private pools as one publication unit. The
    // returned literal/capture arrays are the exact resources referenced by
    // the relocated instruction indices; callers may append them to the
    // generation owner in one transaction.
    [[nodiscard]] static std::optional<DeferredBodyPublication> relocate_deferred_body(
        const CheckedFunctionTables& source,
        const CheckedProgramLiterals& literals,
        std::span<const VjCppScalarCfgCapture> captures,
        std::span<const std::uint32_t> capture_types,
        const FunctionRelocationBases& bases,
        std::string& error) {
        error.clear();
        if (captures.size() != capture_types.size()) {
            error = "deferred body relocation has mismatched capture resources";
            return std::nullopt;
        }
        auto body = relocate_function(source, literals.strings().size(), bases, error,
            captures.size());
        if (!body) return std::nullopt;
        DeferredBodyPublication result;
        result.body = std::move(*body);
        for (const auto& literal : literals.strings())
            if (!result.literals.append(literal, error)) return std::nullopt;
        result.captures.assign(captures.begin(), captures.end());
        result.capture_types.assign(capture_types.begin(), capture_types.end());
        return result;
    }

    // Both eager and deferred linking mutate only a private body candidate.
    // Checked roots and aggregate layouts are separate identity domains.
    [[nodiscard]] static bool relocate_function_types(CheckedFunctionTables& function,
        const CheckedTypeGraph& source,const CheckedTypeGraph& destination,
        std::span<const std::uint32_t> raw_remap,
        const CheckedAggregateLayoutPlan& source_layouts,
        const CheckedAggregateLayoutPlan& destination_layouts,std::string& error) {
        const auto relocate_word=[&](std::uint32_t& word) {
            const auto mapped=relocate_type_word(source,destination,raw_remap,word);
            if (!mapped) { error="function relocation found an invalid canonical type root";return false; }
            word=*mapped;return true;
        };
        for (std::size_t index = 0; index < function.value_type_roots.size(); ++index) {
            auto& root = function.value_type_roots[index];
            if (!relocate_word(root)) {
                error = "function relocation found invalid canonical value type root at slot " +
                    std::to_string(index) + " (identity " + std::to_string(root) + ")";
                return false;
            }
        }
        for (std::size_t index = 0; index < function.local_type_roots.size(); ++index) {
            auto& root = function.local_type_roots[index];
            if (!relocate_word(root)) {
                error = "function relocation found invalid canonical local type root at slot " +
                    std::to_string(index) + " (identity " + std::to_string(root) + ")";
                return false;
            }
        }
        for (std::size_t index = 0; index < function.blocks.size(); ++index) {
            auto& root = function.blocks[index].terminator.result_type_index;
            if (!relocate_word(root)) {
                error = "function relocation found invalid canonical terminator type root at block " +
                    std::to_string(index) + " (identity " + std::to_string(root) + ")";
                return false;
            }
        }
        const auto relocate_layout=[&](std::uint32_t& layout) {
            const auto node=source_layouts.canonical_node(layout);
            const auto mapped=node && *node<raw_remap.size()
                ? destination_layouts.layout(raw_remap[*node]) : std::nullopt;
            if (!mapped) { error="function relocation found an invalid aggregate layout";return false; }
            layout=*mapped;return true;
        };
        for (std::size_t index = 0; index < function.instructions.size(); ++index) {
            auto& instruction = function.instructions[index];
            if (instruction.opcode == VJ_CPP_OPCODE_CATCH_VALUE) {
                auto diagnostic = static_cast<std::uint32_t>(instruction.immediate);
                if (!relocate_word(diagnostic)) {
                    error = "function relocation found invalid canonical catch type root at instruction " +
                        std::to_string(index) + " (identity " + std::to_string(diagnostic) + ")";
                    return false;
                }
                instruction.immediate = diagnostic;
            }
            if ((instruction.opcode==VJ_CPP_OPCODE_RECORD_PRIMITIVE ||
                 instruction.opcode==VJ_CPP_OPCODE_ARRAY_PRIMITIVE) &&
                !relocate_layout(instruction.local_slot)) return false;
            if (instruction.opcode!=VJ_CPP_OPCODE_CALL_HOST) continue;
            if (instruction.host_module_index == any_runtime_module) {
                if (!relocate_word(instruction.host_result_type_index)) {
                    error = "function relocation found invalid canonical host result type root at instruction " +
                        std::to_string(index) + " (module " + std::to_string(instruction.host_module_index) +
                        ", identity " + std::to_string(instruction.host_result_type_index) + ")";
                    return false;
                }
                continue;
            }
            if (instruction.host_module_index == interface_runtime_module) {
                const auto mapped = relocate_interface_identity(source, destination, raw_remap,
                    instruction.host_result_type_index);
                if (!mapped) {
                    error = "function relocation found an invalid interface type identity at instruction " +
                        std::to_string(index) + " (identity " +
                        std::to_string(instruction.host_result_type_index) + ")";
                    return false;
                }
                instruction.host_result_type_index = *mapped;
                continue;
            }
            if (instruction.host_module_index==optional_runtime_module) {
                if (instruction.host_result_type_index>6) {
                    auto layout=instruction.host_result_type_index-6;
                    if (!relocate_layout(layout)) return false;
                    if (layout>UINT32_MAX-6) {error="optional array layout relocation overflows its tag";return false;}
                    instruction.host_result_type_index=layout+6;
                }
                continue;
            }
            const auto* contract=vj_compiler_host_contract(
                static_cast<VJCompilerHostIdentity>(instruction.host_function_ordinal));
            const auto* result_type=contract && contract->module==instruction.host_module_index
                ? vj_compiler_host_type_node(contract->result) : nullptr;
            if (((result_type && (result_type->kind==VJCompilerHostTypeKind::Nominal ||
                result_type->kind==VJCompilerHostTypeKind::Enum || result_type->kind==VJCompilerHostTypeKind::Array)) ||
                instruction.host_module_index==variant_runtime_module) &&
                !relocate_layout(instruction.host_result_type_index)) return false;
        }
        return true;
    }

    [[nodiscard]] static std::optional<CheckedProgramTables> link(
        std::span<const CheckedProgramTables* const> packages, std::string& error,
        CheckedTypeGraphRemaps* remaps_out = nullptr,
        CandidateGlobalMaps* global_maps_out = nullptr,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {},
        std::span<const CheckedTypePathRelocations* const> path_relocations = {}) {
        error.clear();
        if (packages.empty()) { error = "program table link requires at least one storage chunk"; return std::nullopt; }

        const auto candidate_memory_owner = candidate_memory;
        auto* candidate_resource = candidate_memory_owner
            ? static_cast<std::pmr::memory_resource*>(candidate_memory_owner.get())
            : std::pmr::get_default_resource();
        std::pmr::vector<const CheckedTypeGraph*> graphs{candidate_resource};
        graphs.reserve(packages.size());
        for (const auto* package : packages) {
            if (!package) { error = "program table link contains a null package"; return std::nullopt; }
            if (package->checked_types_.nodes().empty() ||
                package->function_signatures_.size() != package->functions_.size() ||
                package->function_results_.size() != package->functions_.size() ||
                package->function_names_.size() != package->functions_.size() ||
                package->global_types_.size() != package->globals_.size() ||
                package->capture_types_.size() != package->captures_.size() ||
                (package->entry_ != UINT32_MAX && package->entry_ >= package->functions_.size())) {
                error = "program table link received an inadmissible package catalogue";
                return std::nullopt;
            }
            graphs.push_back(&package->checked_types_);
        }
        auto linked_graph = CheckedTypeGraphLinker::link(
            graphs, error, candidate_memory, path_relocations);
        if (!linked_graph) return std::nullopt;
        CheckedProgramTables result{std::move(candidate_memory)};
        result.checked_types_ = std::move(linked_graph->graph);
        std::pmr::vector<CheckedAggregateLayoutPlan> source_layouts{candidate_resource};
        source_layouts.reserve(packages.size());
        for (const auto* package : packages) {
            auto layout = CheckedAggregateLayoutPlan::capture(
                package->checked_types_, error, candidate_memory_owner);
            if (!layout) return std::nullopt;
            source_layouts.push_back(std::move(*layout));
        }
        // Host nominal identities are process-wide declarations. Each
        // package captures its own source graph and therefore assigns a
        // different local declaration number to the same host shape. Compare
        // the anchored shape while ignoring that package-local number; the
        // identity key remains the authority for deciding which declarations
        // are allowed to meet.
        using SeenTypePairs = std::pmr::unordered_set<std::uint64_t>;
        const auto same_host_shape = [&](auto&& self, std::uint32_t left,
                                         std::uint32_t right,
                                         SeenTypePairs& seen) -> bool {
            if (left >= result.checked_types_.nodes().size() ||
                right >= result.checked_types_.nodes().size()) return false;
            const auto key = (static_cast<std::uint64_t>(left) << 32) | right;
            if (!seen.insert(key).second) return true;
            const auto& a = result.checked_types_.nodes()[left];
            const auto& b = result.checked_types_.nodes()[right];
            if (a.kind != b.kind || a.metadata_kind != b.metadata_kind ||
                a.visibility != b.visibility || a.is_variant != b.is_variant ||
                a.variadic != b.variadic || a.array_fixed_length != b.array_fixed_length ||
                a.array_length != b.array_length || a.children.size() != b.children.size() ||
                a.field_names != b.field_names || a.variant_tags != b.variant_tags ||
                a.nominal_arguments.size() != b.nominal_arguments.size()) return false;
            for (std::size_t i = 0; i < a.children.size(); ++i)
                if (!self(self, a.children[i], b.children[i], seen)) return false;
            for (std::size_t i = 0; i < a.nominal_arguments.size(); ++i)
                if (!self(self, a.nominal_arguments[i], b.nominal_arguments[i], seen)) return false;
            return true;
        };

        for (std::size_t package_index = 0; package_index < packages.size(); ++package_index) {
            const auto& source = *packages[package_index];
            const auto& raw_remap = linked_graph->remaps[package_index];
            for (const auto& [identity, index] : source.host_nominals_) {
                if (index >= raw_remap.size()) {
                    error = "program table link found an invalid host nominal anchor";
                    return std::nullopt;
                }
                const auto relocated = raw_remap[index];
                if (const auto found = result.host_nominals_.find(identity); found != result.host_nominals_.end()) {
                    SeenTypePairs seen{candidate_resource};
                    if (!same_host_shape(same_host_shape, found->second, relocated, seen) ||
                        !result.checked_types_.merge_representatives(found->second, relocated)) {
                        error = "program table link found conflicting host nominal anchors";
                        return std::nullopt;
                    }
                } else result.host_nominals_.emplace(identity, relocated);
            }
        }
        auto linked_layout = CheckedAggregateLayoutPlan::capture(
            result.checked_types_, error, candidate_memory_owner);
        if (!linked_layout) return std::nullopt;

        std::uint32_t function_base = 0, global_base = 0, capture_base = 0;
        for (std::size_t package_index = 0; package_index < packages.size(); ++package_index) {
            const auto& source = *packages[package_index];
            const auto& raw_remap = linked_graph->remaps[package_index];
            const auto relocate_word = [&](std::uint32_t word) -> std::optional<std::uint32_t> {
                return relocate_type_word(source.checked_types_, result.checked_types_, raw_remap, word);
            };
            const auto relocate_index = [&](std::uint32_t index) -> std::optional<std::uint32_t> {
                return index < raw_remap.size() ? std::optional<std::uint32_t>(raw_remap[index]) : std::nullopt;
            };
            for (const auto& [identity, index] : source.host_signatures_) {
                const auto relocated = relocate_index(index);
                if (!relocated) { error = "program table link found an invalid host signature"; return std::nullopt; }
                if (const auto found = result.host_signatures_.find(identity); found != result.host_signatures_.end()) {
                    SeenTypePairs seen{candidate_resource};
                    if (!same_host_shape(same_host_shape, found->second, *relocated, seen)) {
                        error = "program table link found conflicting host signatures for identity " +
                            std::to_string(identity); return std::nullopt;
                    }
                } else result.host_signatures_.emplace(identity, *relocated);
            }
            for (auto word : source.function_signatures_) {
                const auto relocated = relocate_word(word);
                if (!relocated) { error = "program table link found an invalid function signature"; return std::nullopt; }
                result.function_signatures_.push_back(*relocated);
            }
            for (auto word : source.function_results_) {
                const auto relocated = relocate_word(word);
                if (!relocated) { error = "program table link found an invalid function result"; return std::nullopt; }
                result.function_results_.push_back(*relocated);
            }
            result.function_names_.reserve(result.function_names_.size() + source.function_names_.size());
            for (const auto& name : source.function_names_)
                CheckedProgramTables::append_candidate_string(result.function_names_, name);
            if (source.function_source_offsets_.size() != source.function_names_.size())
                result.function_source_offsets_.insert(result.function_source_offsets_.end(), source.function_names_.size(), UINT64_MAX);
            else
                result.function_source_offsets_.insert(result.function_source_offsets_.end(), source.function_source_offsets_.begin(), source.function_source_offsets_.end());
            result.function_source_paths_.reserve(result.function_source_paths_.size() + source.function_names_.size());
            if (source.function_source_paths_.size() != source.function_names_.size()) {
                for (std::size_t index = 0; index < source.function_names_.size(); ++index)
                    CheckedProgramTables::append_candidate_string(result.function_source_paths_, {});
            } else {
                for (const auto& path : source.function_source_paths_)
                    CheckedProgramTables::append_candidate_string(result.function_source_paths_, path);
            }

            for (std::size_t index = 0; index < source.globals_.size(); ++index) {
                auto global = source.globals_[index];
                const auto type = relocate_word(source.global_types_[index]);
                if (!type) { error = "program table link found an invalid global type"; return std::nullopt; }
                result.globals_.push_back(global); result.global_types_.push_back(*type);
            }
            for (auto initializer : source.initializers_) {
                std::uint32_t relocated = 0;
                if (!add_u32(initializer, function_base, relocated)) { error = "program table link initializer index overflow"; return std::nullopt; }
                result.initializers_.push_back(relocated);
            }
            for (std::size_t index = 0; index < source.captures_.size(); ++index) {
                const auto type = relocate_word(source.capture_types_[index]);
                if (!type) { error = "program table link found an invalid capture type"; return std::nullopt; }
                result.captures_.push_back(source.captures_[index]); result.capture_types_.push_back(*type);
            }
            const auto literal_base = result.literals_.strings().size();
            for (const auto& literal : source.literals_.strings())
                if (!result.literals_.append(literal, error)) return std::nullopt;

            for (std::size_t function_index = 0; function_index < source.functions_.size(); ++function_index) {
                const auto& input = source.functions_[function_index];
                auto function = input;
                if (!relocate_function_types(function,source.checked_types_,result.checked_types_,raw_remap,
                        source_layouts[package_index],*linked_layout,error)) {
                    const auto detail = error;
                    error = "function table " + std::to_string(function_base + function_index);
                    if (function_index < source.function_names_.size()) {
                        const auto& name = source.function_names_[function_index];
                        error += " (";
                        error.append(name.data(), name.size());
                        error += ")";
                    }
                    error += ": ";
                    error += detail;
                    return std::nullopt;
                }
                for (auto& instruction : function.instructions) {
                    if (instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT) {
                        if (instruction.immediate < 0 ||
                            static_cast<std::uint64_t>(instruction.immediate) >= source.literals_.strings().size() ||
                            literal_base > static_cast<std::size_t>(INT64_MAX) -
                                static_cast<std::uint64_t>(instruction.immediate)) {
                            error = "program table link found an invalid string literal identity";
                            return std::nullopt;
                        }
                        instruction.immediate += static_cast<std::int64_t>(literal_base);
                    }
                    if (instruction.opcode == VJ_CPP_OPCODE_FUNCTION_ID) {
                        if (instruction.immediate < 0 || static_cast<std::uint64_t>(instruction.immediate) > UINT32_MAX) {
                            error = "program table link found an invalid function identity"; return std::nullopt;
                        }
                        std::uint32_t relocated = 0;
                        if (!add_u32(static_cast<std::uint32_t>(instruction.immediate), function_base, relocated)) {
                            error = "program table link function identity overflow"; return std::nullopt;
                        }
                        instruction.immediate = relocated;
                        if (!add_u32(instruction.target_function, function_base, instruction.target_function)) {
                            error = "program table link function target overflow"; return std::nullopt;
                        }
                    }
                    if (instruction.opcode == VJ_CPP_OPCODE_CALL_DIRECT || instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
                        if (!add_u32(instruction.target_function, function_base, instruction.target_function)) {
                            error = "program table link function target overflow"; return std::nullopt;
                        }
                    }
                    if (instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
                        if (!add_u32(instruction.reserved, capture_base, instruction.reserved)) {
                            error = "program table link capture range overflow"; return std::nullopt;
                        }
                    }
                    if (instruction.opcode == VJ_CPP_OPCODE_LOAD_GLOBAL || instruction.opcode == VJ_CPP_OPCODE_STORE_GLOBAL) {
                        if (instruction.local_slot >= source.globals_.size() ||
                            !add_u32(instruction.local_slot, global_base, instruction.local_slot)) {
                            error = "program table link global index overflow"; return std::nullopt;
                        }
                    }
                }
                result.functions_.push_back(std::move(function));
            }
            std::uint32_t relocated_entry = 0;
            if (source.entry_ == UINT32_MAX) relocated_entry = UINT32_MAX;
            else if (!add_u32(source.entry_, function_base, relocated_entry)) { error = "program table link entry overflow"; return std::nullopt; }
            if (package_index == 0) result.entry_ = relocated_entry;
            if (!add_u32(static_cast<std::uint32_t>(source.functions_.size()), function_base, function_base) ||
                !add_u32(static_cast<std::uint32_t>(source.globals_.size()), global_base, global_base) ||
                !add_u32(static_cast<std::uint32_t>(source.captures_.size()), capture_base, capture_base)) {
                error = "program table link catalogue size overflow"; return std::nullopt;
            }
        }
        // Local import rows are checked type views, never runtime allocations.
        // Resolve every view before mutating the private execution projection.
        const bool logical_globals = std::any_of(packages.begin(), packages.end(),
            [](const auto* package) { return !package->global_bindings_.empty(); });
        CandidateGlobalMap global_map{ComponentCandidateAllocator<std::uint32_t>{candidate_memory}};
        global_map.resize(result.globals_.size());
        CandidateGlobalMaps input_maps{
            ComponentCandidateAllocator<CandidateGlobalMap>{candidate_memory}};
        input_maps.reserve(packages.size());
        for (std::size_t input = 0; input < packages.size(); ++input)
            input_maps.emplace_back(ComponentCandidateAllocator<std::uint32_t>{candidate_memory});
        if (logical_globals) {
            struct Definition final { std::uint32_t old_slot; std::uint32_t physical; };
            std::pmr::unordered_map<CheckedGlobalId, Definition, CheckedGlobalIdHash>
                definitions{candidate_resource};
            const auto candidate_memory_owner = result.function_signatures_.get_allocator().memory();
            auto* candidate_resource = candidate_memory_owner
                ? static_cast<std::pmr::memory_resource*>(candidate_memory_owner.get())
                : std::pmr::get_default_resource();
            CheckedProgramTables::CandidateVector<VjCppScalarCfgGlobal> globals{
                ComponentCandidateAllocator<VjCppScalarCfgGlobal>{candidate_memory_owner}};
            CheckedProgramTables::CandidateVector<std::uint32_t> types{
                ComponentCandidateAllocator<std::uint32_t>{candidate_memory_owner}};
            CheckedProgramTables::CandidateVector<CheckedGlobalBinding> bindings{
                ComponentCandidateAllocator<CheckedGlobalBinding>{candidate_memory_owner}};
            std::uint32_t old_base = 0;
            for (const auto* package : packages) {
                if (package->global_bindings_.size() != package->globals_.size()) {
                    error = "global linking requires complete logical binding rows"; return std::nullopt;
                }
                std::pmr::unordered_set<CheckedGlobalId, CheckedGlobalIdHash>
                    views{candidate_resource};
                for (std::uint32_t local = 0; local < package->globals_.size(); ++local) {
                    const auto& binding = package->global_bindings_[local];
                    if (binding.role > CheckedGlobalRole::Import || !views.insert(binding.id).second) {
                        error = "global linking has an invalid or repeated local declaration"; return std::nullopt;
                    }
                    if (binding.role == CheckedGlobalRole::Import) continue;
                    const auto physical = static_cast<std::uint32_t>(globals.size());
                    if (!definitions.emplace(binding.id, Definition{old_base + local, physical}).second) {
                        error = "global linking has duplicate storage definitions"; return std::nullopt;
                    }
                    globals.push_back(result.globals_[old_base + local]);
                    types.push_back(result.global_types_[old_base + local]);
                    bindings.push_back(binding);
                }
                old_base += static_cast<std::uint32_t>(package->globals_.size());
            }
            old_base = 0;
            for (std::size_t input = 0; input < packages.size(); ++input) {
                const auto& package = *packages[input];
                auto& map = input_maps[input]; map.reserve(package.globals_.size());
                for (std::uint32_t local = 0; local < package.globals_.size(); ++local) {
                    const auto target = definitions.find(package.global_bindings_[local].id);
                    if (target == definitions.end()) {
                        error = "global linking has an unowned import"; return std::nullopt;
                    }
                    const auto source_type = result.global_types_[old_base + local];
                    const auto target_type = result.global_types_[target->second.old_slot];
                    if (!source_type || !target_type ||
                        !result.checked_types_.equivalent(source_type - 1, target_type - 1) ||
                        result.globals_[old_base + local].scalar_type != result.globals_[target->second.old_slot].scalar_type) {
                        error = "global import differs from its canonical definition type"; return std::nullopt;
                    }
                    global_map[old_base + local] = target->second.physical;
                    map.push_back(target->second.physical);
                }
                old_base += static_cast<std::uint32_t>(package.globals_.size());
            }
            result.globals_ = std::move(globals);
            result.global_types_ = std::move(types);
            result.global_bindings_ = std::move(bindings);
        } else {
            std::uint32_t physical = 0;
            for (std::size_t input = 0; input < packages.size(); ++input)
                for (std::size_t local = 0; local < packages[input]->globals_.size(); ++local) {
                    global_map[physical] = physical; input_maps[input].push_back(physical); ++physical;
                }
        }
        for (auto& body : result.functions_) for (auto& operation : body.instructions)
            if (operation.opcode == VJ_CPP_OPCODE_LOAD_GLOBAL || operation.opcode == VJ_CPP_OPCODE_STORE_GLOBAL) {
                if (operation.local_slot >= global_map.size()) {
                    error = "global instruction has no construction binding"; return std::nullopt;
                }
                operation.local_slot = global_map[operation.local_slot];
            }
        // All allocations and validation precede the no-throw output moves.
        if (remaps_out) *remaps_out = std::move(linked_graph->remaps);
        if (global_maps_out) *global_maps_out = std::move(input_maps);
        return result;
    }

    // Link a package closure and apply authenticated stable relocations. The
    // ordinary link() overload only rebases package-local references; this
    // overload is the boundary for imports whose target lives in another
    // package. Stable function symbols are mapped to the concatenated table
    // only after every package catalogue has passed structural admission.
    [[nodiscard]] static std::optional<CheckedProgramTables> link_closure(
        std::span<const StorageInput> inputs,
        const CheckedLinkedProgramMetadata& metadata, std::string& error,
        FunctionRows* admitted_functions = nullptr,
        CheckedTypeTransferResult* admitted_types = nullptr,
        CheckedTypeGraphRemaps* storage_type_remaps = nullptr,
        CandidateGlobalMaps* storage_global_maps = nullptr,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {}) {
        error.clear();
        if (inputs.empty()) { error = "program closure link requires at least one storage chunk"; return std::nullopt; }
        auto* candidate_resource = candidate_memory
            ? static_cast<std::pmr::memory_resource*>(candidate_memory.get())
            : std::pmr::get_default_resource();
        std::pmr::vector<const CheckedProgramTables*> tables{candidate_resource};
        tables.reserve(inputs.size());
        struct Location { std::uint32_t physical; std::size_t storage; std::uint32_t local; };
        std::pmr::unordered_map<CheckedFunctionId, Location, CheckedFunctionIdHash>
            functions{candidate_resource};
        std::pmr::unordered_set<const CheckedProgramTables*> owners{candidate_resource};
        std::pmr::unordered_set<CheckedPackageId, CheckedPackageIdHash>
            packages{candidate_resource};
        std::uint32_t base = 0;
        for (std::size_t index = 0; index < inputs.size(); ++index) {
            const auto& input = inputs[index];
            if (!input.tables || !owners.insert(input.tables).second ||
                input.function_identities.size() != input.tables->functions_.size() ||
                input.function_identities.empty() || input.function_identities.size() > UINT32_MAX - base) {
                error = "program closure storage has missing, duplicated or incomplete binding rows";
                return std::nullopt;
            }
            std::pmr::unordered_set<CheckedPackageId, CheckedPackageIdHash>
                input_packages{candidate_resource};
            for (std::uint32_t local = 0; local < input.function_identities.size(); ++local) {
                const auto& id = input.function_identities[local];
                if (!metadata.contains_body(id) ||
                    !functions.emplace(id, Location{base + local, index, local}).second) {
                    error = "program closure storage has an unauthenticated or duplicate function ID";
                    return std::nullopt;
                }
                packages.insert(id.package);
                input_packages.insert(id.package);
            }
            for (const auto& binding : input.tables->global_bindings_) {
                if (binding.role == CheckedGlobalRole::Definition &&
                    !input_packages.contains(binding.id.package)) {
                    error = "program closure global definition has no admitted package owner";
                    return std::nullopt;
                }
            }
            base += static_cast<std::uint32_t>(input.function_identities.size());
            tables.push_back(input.tables);
        }
        const auto& initialization=metadata.module_initialization();
        if (initialization && !initialization->matches_metadata(metadata,error)) return {};
        if (functions.size() != metadata.bodies().size() ||
            (!initialization && packages.size() != metadata.packages().size())) {
            error = "program closure storage binding rows do not cover its logical catalog";
            return std::nullopt;
        }
        // When no relocated certificates are requested, the caller is using
        // this routine as a raw link step and will run one final admission on
        // the complete linked table.  Do not force every package to expose a
        // pre-admitted certificate in that mode; this permits a source owner
        // and installed dependency owner to enter one publication transaction.
        const bool require_certificates = admitted_functions || admitted_types;
        CheckedTypeGraphRemaps remaps{
            ComponentCandidateAllocator<CheckedTypeGraphRemapRow>{candidate_memory}};
        CandidateGlobalMaps global_maps{
            ComponentCandidateAllocator<CandidateGlobalMap>{candidate_memory}};
        std::pmr::vector<const CheckedTypePathRelocations*> path_relocations{candidate_resource};
        path_relocations.reserve(inputs.size());
        for (const auto& input : inputs)
            path_relocations.push_back(input.type_path_relocations);
        auto linked = link(tables, error, &remaps, &global_maps, candidate_memory,
            path_relocations);
        if (!linked) return std::nullopt;
        for (const auto& relocation : metadata.relocations()) {
            const auto caller = functions.find(relocation.caller);
            const auto target = functions.find(relocation.target);
            if (caller == functions.end() || target == functions.end() ||
                caller->second.physical >= linked->functions_.size() ||
                relocation.caller_instruction >= linked->functions_[caller->second.physical].instructions.size()) {
                const auto caller_instruction_count = caller != functions.end() &&
                    caller->second.physical < linked->functions_.size()
                    ? linked->functions_[caller->second.physical].instructions.size() : 0;
                error = "program closure link relocation references an unknown function or instruction (caller=" +
                    std::to_string(relocation.caller.symbol) + ", target=" +
                    std::to_string(relocation.target.symbol) + ", instruction=" +
                    std::to_string(relocation.caller_instruction) + ", linkedFunctions=" +
                    std::to_string(linked->functions_.size()) + ", callerIndex=" +
                    (caller == functions.end() ? std::string("missing") : std::to_string(caller->second.physical)) +
                    ", callerInstructions=" + std::to_string(caller_instruction_count) + ")";
                return std::nullopt;
            }
            const auto& target_location = target->second;
            if (tables[target_location.storage]->function_signatures_[target_location.local] != relocation.signature_word) {
                error = "program closure relocation has an invalid storage-local signature";
                return std::nullopt;
            }
            auto& instruction = linked->functions_[caller->second.physical].instructions[relocation.caller_instruction];
            if (relocation.kind == CheckedFunctionReferenceKind::FunctionValue) {
                const auto& body = linked->functions_[caller->second.physical];
                const auto root = instruction.result < body.value_type_roots.size()
                    ? body.value_type_roots[instruction.result] : 0u;
                const auto signature = linked->function_signatures_[target->second.physical];
                if (instruction.opcode != VJ_CPP_OPCODE_FUNCTION_ID ||
                    instruction.result_type != VJ_CPP_SCALAR_FUNCTION || !root || !signature ||
                    !linked->checked_types_.relocatable_equivalent(root - 1, signature - 1) ||
                    relocation.asynchronous != (linked->functions_[target->second.physical].descriptor.asynchronous != 0)) {
                    error = "program closure function-value relocation violates its canonical target shape";
                    return std::nullopt;
                }
                instruction.target_function = target->second.physical; instruction.immediate = target->second.physical;
                continue;
            }
            if (instruction.opcode != VJ_CPP_OPCODE_CALL_DIRECT ||
                instruction.call_argument_count != relocation.argument_count ||
                linked->function_signatures_[target->second.physical] == 0) {
                error = "program closure link relocation does not match its checked call shape";
                return std::nullopt;
            }
            // Install the package-local target even when the detailed caller
            // certificate is deferred to final linked admission.
            instruction.target_function = target->second.physical;
            const auto* caller_certificate_ptr =
                inputs[caller->second.storage].admitted_storage_types;
            if (!caller_certificate_ptr) {
                if (require_certificates) {
                    error = "program closure link requires caller certificates for imported call validation";
                    return std::nullopt;
                }
                // The final linked-program admission owns complete caller and
                // target type validation in this mode.  The linker has still
                // checked identity, target shape, result kind, and relocation
                // bounds above; it must not duplicate source admission here.
                continue;
            }
            const auto& caller_certificate = *caller_certificate_ptr;
            const auto caller_local = static_cast<std::size_t>(caller->second.local);
            if (caller_certificate.size() != tables[caller->second.storage]->functions_.size() ||
                caller_local >= caller_certificate.size() ||
                instruction.first_call_argument > linked->functions_[caller->second.physical].call_arguments.size() ||
                instruction.call_argument_count > linked->functions_[caller->second.physical].call_arguments.size() -
                    instruction.first_call_argument) {
                error = "program closure link relocation has an invalid caller argument range";
                return std::nullopt;
            }
            const auto& target_table = linked->functions_[target->second.physical];
            const auto& caller_table = linked->functions_[caller->second.physical];
            if (target_table.parameters.size() != relocation.argument_count ||
                relocation.asynchronous != (target_table.descriptor.asynchronous != 0) ||
                instruction.result_type != (target_table.descriptor.asynchronous
                    ? VJ_CPP_SCALAR_TASK : target_table.descriptor.result_type)) {
                error = "program closure link relocation violates target result or asynchronous contract";
                return std::nullopt;
            }
            for (std::size_t argument = 0; argument < target_table.parameters.size(); ++argument) {
                const auto value = caller_table.call_arguments[
                    instruction.first_call_argument + argument].value;
                if (value >= caller_certificate[caller_local].size() ||
                    caller_certificate[caller_local][value] !=
                        static_cast<ScalarType>(target_table.parameters[argument].scalar_type)) {
                    error = "program closure link relocation violates target parameter type";
                    return std::nullopt;
                }
                const auto caller_root = value < caller_table.value_type_roots.size()
                    ? caller_table.value_type_roots[value] : 0u;
                const auto target_slot = target_table.parameters[argument].local_slot;
                const auto target_root = target_slot < target_table.local_type_roots.size()
                    ? target_table.local_type_roots[target_slot] : 0u;
                if ((caller_root == 0) != (target_root == 0) ||
                    (caller_root != 0 && !linked->checked_types_.relocatable_equivalent(
                        caller_root - 1, target_root - 1))) {
                    error = "program closure link relocation violates target canonical parameter type";
                    return std::nullopt;
                }
            }
        }
        // No unresolved compiler token can authorize a function constant.
        for (const auto& function : linked->functions_)
            for (const auto& instruction : function.instructions)
                if (instruction.opcode == VJ_CPP_OPCODE_FUNCTION_ID &&
                    (instruction.target_function >= linked->functions_.size() ||
                     instruction.immediate != instruction.target_function)) {
                    error = "program closure function value has no explicit authenticated relocation";
                    return std::nullopt;
                }
        if (admitted_functions || admitted_types) {
            if (!admitted_functions || !admitted_types) {
                error = "linked admission relocation requires both function and type certificates";
                return std::nullopt;
            }
            admitted_functions->clear();
            admitted_types->values.clear();
            admitted_types->locals.clear();
            admitted_types->unresolved = 0;
            std::uint32_t function_base = 0;
            for (std::size_t package_index = 0; package_index < inputs.size(); ++package_index) {
                const auto& input = inputs[package_index];
                if (!input.admitted_storage_types || !input.admitted_types ||
                    input.admitted_storage_types->size() != input.tables->functions_.size() ||
                    input.admitted_types->values.size() != input.tables->functions_.size() ||
                    input.admitted_types->locals.size() != input.tables->functions_.size() ||
                    package_index >= remaps.size()) {
                    error = "linked admission relocation is missing a package certificate";
                    return std::nullopt;
                }
                const auto& source = *input.tables;
                const auto& remap = remaps[package_index];
                const auto relocate_word = [&](std::uint32_t word) -> std::optional<std::uint32_t> {
                    return relocate_type_word(source.checked_types_, linked->checked_types_, remap, word);
                };
                for (std::size_t local = 0; local < input.admitted_storage_types->size(); ++local) {
                    const auto& body = linked->functions_[function_base + local];
                    const auto view = body.view();
                    Function::CandidateVector<ScalarType> storage{
                        ComponentCandidateAllocator<ScalarType>{candidate_memory}};
                    auto function = admit_cfg_function(&view, error, storage, true,
                        linked->captures_.data(), static_cast<std::uint32_t>(linked->captures_.size()), true,
                        nullptr, nullptr, candidate_memory);
                    if (!function) return std::nullopt;
                    const auto& admitted_storage = (*input.admitted_storage_types)[local];
                    if (storage.size() != admitted_storage.size() ||
                        !std::equal(storage.begin(), storage.end(), admitted_storage.begin())) {
                        error = "linked canonical body differs from admitted scalar storage facts";
                        return std::nullopt;
                    }
                    function->value_types = std::move(storage);
                    admitted_functions->push_back(std::move(*function));
                }
                for (const auto& values : input.admitted_types->values) {
                    CheckedTypeTransferResult::Row relocated{
                        ComponentCandidateAllocator<std::uint32_t>{admitted_types->memory_owner}};
                    relocated.reserve(values.size());
                    for (const auto word : values) {
                        const auto mapped = relocate_word(word);
                        if (!mapped) {
                            error = "linked admission relocation found an invalid value type identity";
                            return std::nullopt;
                        }
                        relocated.push_back(*mapped);
                    }
                    admitted_types->values.push_back(std::move(relocated));
                }
                for (const auto& locals : input.admitted_types->locals) {
                    CheckedTypeTransferResult::Row relocated{
                        ComponentCandidateAllocator<std::uint32_t>{admitted_types->memory_owner}};
                    relocated.reserve(locals.size());
                    for (const auto word : locals) {
                        const auto mapped = relocate_word(word);
                        if (!mapped) {
                            error = "linked admission relocation found an invalid local type identity";
                            return std::nullopt;
                        }
                        relocated.push_back(*mapped);
                    }
                    admitted_types->locals.push_back(std::move(relocated));
                }
                admitted_types->unresolved += input.admitted_types->unresolved;
                function_base += static_cast<std::uint32_t>(source.functions_.size());
            }
        }
        if (storage_type_remaps) *storage_type_remaps = std::move(remaps);
        if (storage_global_maps) *storage_global_maps = std::move(global_maps);
        return linked;
    }
};
} // namespace vj::engine::cpp
