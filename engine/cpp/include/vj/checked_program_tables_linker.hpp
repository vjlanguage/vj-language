#pragma once

#include "vj/checked_program_tables.hpp"
#include "vj/checked_type_graph_linker.hpp"
#include "vj/checked_linked_program.hpp"
#include "vj/checked_cfg_type_transfer.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/language_runtime.hpp"
#include <limits>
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
        const std::vector<std::uint32_t>& raw_remap, std::uint32_t word) {
        if (!word) return 0u;
        for (std::size_t index = 0; index < source.nodes().size(); ++index) {
            const auto identity = source.identity(static_cast<std::uint32_t>(index));
            if (!identity || *identity != word) continue;
            const auto linked_identity = linked.identity(raw_remap[index]);
            if (linked_identity) return *linked_identity;
            return std::nullopt;
        }
        return std::nullopt;
    }

public:
    struct PackageInput final {
        CheckedPackageId identity;
        const CheckedProgramTables* tables = nullptr;
        const std::vector<Function>* admitted_functions = nullptr;
        const CheckedTypeTransferResult* admitted_types = nullptr;
    };

    struct FunctionRelocationBases final {
        std::uint32_t function = 0;
        std::uint32_t global = 0;
        std::uint32_t capture = 0;
        std::size_t literal = 0;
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

    // Relocate one body whose type/layout identities already belong to the
    // destination package graph. This is the narrow publication primitive for
    // deferred bodies; full package linking still owns cross-package type
    // remapping and admission. It deliberately copies the body and never
    // mutates the private lowering result.
    [[nodiscard]] static std::optional<CheckedFunctionTables> relocate_function(
        const CheckedFunctionTables& source,
        std::size_t source_literal_count,
        const FunctionRelocationBases& bases,
        std::string& error,
        std::size_t source_capture_count = 0) {
        error.clear();
        CheckedFunctionTables result = source;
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
            if (instruction.opcode == VJ_CPP_OPCODE_CALL_DIRECT ||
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
            if ((instruction.opcode == VJ_CPP_OPCODE_LOAD_GLOBAL ||
                 instruction.opcode == VJ_CPP_OPCODE_STORE_GLOBAL) &&
                !add_u32(instruction.local_slot, bases.global, instruction.local_slot)) {
                error = "deferred body relocation found a global index overflow";
                return std::nullopt;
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

    [[nodiscard]] static std::optional<CheckedProgramTables> link(
        std::span<const CheckedProgramTables* const> packages, std::string& error,
        std::vector<std::vector<std::uint32_t>>* remaps_out = nullptr) {
        error.clear();
        if (packages.empty()) { error = "program table link requires at least one package"; return std::nullopt; }

        std::vector<const CheckedTypeGraph*> graphs;
        graphs.reserve(packages.size());
        for (const auto* package : packages) {
            if (!package) { error = "program table link contains a null package"; return std::nullopt; }
            if (package->checked_types_.nodes().empty() ||
                package->function_signatures_.size() != package->functions_.size() ||
                package->function_results_.size() != package->functions_.size() ||
                package->function_names_.size() != package->functions_.size() ||
                package->global_types_.size() != package->globals_.size() ||
                package->capture_types_.size() != package->captures_.size() ||
                package->entry_ >= package->functions_.size()) {
                error = "program table link received an inadmissible package catalogue";
                return std::nullopt;
            }
            graphs.push_back(&package->checked_types_);
        }
        auto linked_graph = CheckedTypeGraphLinker::link(graphs, error);
        if (!linked_graph) return std::nullopt;
        if (remaps_out) *remaps_out = linked_graph->remaps;
        CheckedProgramTables result;
        result.checked_types_ = std::move(linked_graph->graph);
        std::vector<CheckedAggregateLayoutPlan> source_layouts;
        source_layouts.reserve(packages.size());
        for (const auto* package : packages) {
            auto layout = CheckedAggregateLayoutPlan::capture(package->checked_types_, error);
            if (!layout) return std::nullopt;
            source_layouts.push_back(std::move(*layout));
        }
        auto linked_layout = CheckedAggregateLayoutPlan::capture(result.checked_types_, error);
        if (!linked_layout) return std::nullopt;

        // Host nominal identities are process-wide declarations. Each
        // package captures its own source graph and therefore assigns a
        // different local declaration number to the same host shape. Compare
        // the anchored shape while ignoring that package-local number; the
        // identity key remains the authority for deciding which declarations
        // are allowed to meet.
        const auto same_host_shape = [&](auto&& self, std::uint32_t left,
                                         std::uint32_t right,
                                         std::unordered_set<std::uint64_t>& seen) -> bool {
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
            for (const auto& [identity, index] : source.host_nominals_) {
                const auto relocated = relocate_index(index);
                if (!relocated) { error = "program table link found an invalid host nominal anchor"; return std::nullopt; }
                if (const auto found = result.host_nominals_.find(identity); found != result.host_nominals_.end()) {
                    std::unordered_set<std::uint64_t> seen;
                    if (!same_host_shape(same_host_shape, found->second, *relocated, seen)) {
                        error = "program table link found conflicting host nominal anchors"; return std::nullopt;
                    }
                } else result.host_nominals_.emplace(identity, *relocated);
            }
            for (const auto& [identity, index] : source.host_signatures_) {
                const auto relocated = relocate_index(index);
                if (!relocated) { error = "program table link found an invalid host signature"; return std::nullopt; }
                if (const auto found = result.host_signatures_.find(identity); found != result.host_signatures_.end()) {
                    if (!result.checked_types_.equivalent(found->second, *relocated)) {
                        error = "program table link found conflicting host signatures"; return std::nullopt;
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
            result.function_names_.insert(result.function_names_.end(), source.function_names_.begin(), source.function_names_.end());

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

            for (const auto& input : source.functions_) {
                auto function = input;
                function.descriptor = input.descriptor;
                function.parameters = input.parameters;
                function.blocks = input.blocks;
                function.instructions = input.instructions;
                function.phi_inputs = input.phi_inputs;
                function.call_arguments = input.call_arguments;
                for (auto& word : function.value_type_roots) {
                    const auto relocated = relocate_word(word);
                    if (!relocated) { error = "program table link found an invalid value type root"; return std::nullopt; }
                    word = *relocated;
                }
                for (auto& word : function.local_type_roots) {
                    const auto relocated = relocate_word(word);
                    if (!relocated) { error = "program table link found an invalid local type root"; return std::nullopt; }
                    word = *relocated;
                }
                for (auto& block : function.blocks) {
                    const auto relocated = relocate_word(block.terminator.result_type_index);
                    if (!relocated) { error = "program table link found an invalid terminator type"; return std::nullopt; }
                    block.terminator.result_type_index = *relocated;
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
                    const auto relocate_layout = [&](std::uint32_t local_layout) -> std::optional<std::uint32_t> {
                        const auto identities = source_layouts[package_index].identities();
                        std::optional<std::uint32_t> local_node;
                        for (std::uint32_t node = 0; node < identities.size(); ++node)
                            if (identities[node] == local_layout) { local_node = node; break; }
                        if (!local_node) return std::nullopt;
                        return linked_layout->layout(raw_remap[*local_node]);
                    };
                    if (instruction.opcode == VJ_CPP_OPCODE_RECORD_PRIMITIVE ||
                        instruction.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE) {
                        const auto relocated = relocate_layout(instruction.local_slot);
                        if (!relocated) {
                            error = "program table link could not relocate aggregate primitive layout";
                            return std::nullopt;
                        }
                        instruction.local_slot = *relocated;
                    }
                    if (instruction.opcode == VJ_CPP_OPCODE_CALL_HOST) {
                        const auto* contract = vj_compiler_host_contract(
                            static_cast<VJCompilerHostIdentity>(instruction.host_function_ordinal));
                        const auto* result_type = contract
                            ? vj_compiler_host_type_node(contract->result) : nullptr;
                        if ((result_type && (result_type->kind == VJCompilerHostTypeKind::Nominal ||
                            result_type->kind == VJCompilerHostTypeKind::Enum ||
                            result_type->kind == VJCompilerHostTypeKind::Array)) ||
                            instruction.host_module_index == variant_runtime_module) {
                            const auto linked = relocate_layout(instruction.host_result_type_index);
                            if (!linked) {
                                error = "program table link could not relocate aggregate host layout";
                                return std::nullopt;
                            }
                            instruction.host_result_type_index = *linked;
                        }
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
                        if (!add_u32(instruction.local_slot, global_base, instruction.local_slot)) {
                            error = "program table link global index overflow"; return std::nullopt;
                        }
                    }
                }
                result.functions_.push_back(std::move(function));
            }
            std::uint32_t relocated_entry = 0;
            if (!add_u32(source.entry_, function_base, relocated_entry)) { error = "program table link entry overflow"; return std::nullopt; }
            if (package_index == 0) result.entry_ = relocated_entry;
            if (!add_u32(static_cast<std::uint32_t>(source.functions_.size()), function_base, function_base) ||
                !add_u32(static_cast<std::uint32_t>(source.globals_.size()), global_base, global_base) ||
                !add_u32(static_cast<std::uint32_t>(source.captures_.size()), capture_base, capture_base)) {
                error = "program table link catalogue size overflow"; return std::nullopt;
            }
        }
        return result;
    }

    // Link a package closure and apply authenticated stable relocations. The
    // ordinary link() overload only rebases package-local references; this
    // overload is the boundary for imports whose target lives in another
    // package. Stable function symbols are mapped to the concatenated table
    // only after every package catalogue has passed structural admission.
    [[nodiscard]] static std::optional<CheckedProgramTables> link_closure(
        std::span<const PackageInput> inputs,
        const CheckedLinkedProgramMetadata& metadata, std::string& error,
        std::vector<Function>* admitted_functions = nullptr,
        CheckedTypeTransferResult* admitted_types = nullptr) {
        error.clear();
        if (inputs.empty()) { error = "program closure link requires at least one package"; return std::nullopt; }
        std::vector<const CheckedProgramTables*> tables;
        tables.reserve(inputs.size());
        std::unordered_map<CheckedPackageId, std::size_t, CheckedPackageIdHash> package_indices;
        for (std::size_t index = 0; index < inputs.size(); ++index) {
            if (!inputs[index].tables || !package_indices.emplace(inputs[index].identity, index).second ||
                !metadata.contains_package(inputs[index].identity)) {
                error = "program closure link has a missing or duplicate package owner";
                return std::nullopt;
            }
            tables.push_back(inputs[index].tables);
        }
        if (metadata.packages().size() != inputs.size()) {
            error = "program closure link metadata and table package counts differ";
            return std::nullopt;
        }
        // When no relocated certificates are requested, the caller is using
        // this routine as a raw link step and will run one final admission on
        // the complete linked table.  Do not force every package to expose a
        // pre-admitted certificate in that mode; this permits a source owner
        // and installed dependency owner to enter one publication transaction.
        const bool require_certificates = admitted_functions || admitted_types;
        std::vector<std::vector<std::uint32_t>> remaps;
        auto linked = link(tables, error, &remaps);
        if (!linked) return std::nullopt;
        std::unordered_map<CheckedFunctionId, std::uint32_t, CheckedFunctionIdHash> functions;
        std::uint32_t base = 0;
        for (const auto& input : inputs) {
            if (input.tables->functions_.size() > UINT32_MAX - base) {
                error = "program closure link function identity space overflow";
                return std::nullopt;
            }
            for (std::size_t symbol = 0; symbol < input.tables->functions_.size(); ++symbol) {
                CheckedFunctionId id{input.identity, symbol};
                if (!metadata.contains_body(id) ||
                    !functions.emplace(id, base + static_cast<std::uint32_t>(symbol)).second) {
                    error = "program closure link has an unauthenticated or duplicate function body";
                    return std::nullopt;
                }
            }
            base += static_cast<std::uint32_t>(input.tables->functions_.size());
        }
        for (const auto& relocation : metadata.relocations()) {
            const auto caller = functions.find(relocation.caller);
            const auto target = functions.find(relocation.target);
            if (caller == functions.end() || target == functions.end() ||
                caller->second >= linked->functions_.size() ||
                relocation.caller_instruction >= linked->functions_[caller->second].instructions.size()) {
                const auto caller_instruction_count = caller != functions.end() &&
                    caller->second < linked->functions_.size()
                    ? linked->functions_[caller->second].instructions.size() : 0;
                error = "program closure link relocation references an unknown function or instruction (caller=" +
                    std::to_string(relocation.caller.symbol) + ", target=" +
                    std::to_string(relocation.target.symbol) + ", instruction=" +
                    std::to_string(relocation.caller_instruction) + ", linkedFunctions=" +
                    std::to_string(linked->functions_.size()) + ", callerIndex=" +
                    (caller == functions.end() ? std::string("missing") : std::to_string(caller->second)) +
                    ", callerInstructions=" + std::to_string(caller_instruction_count) + ")";
                return std::nullopt;
            }
            const auto target_package = package_indices.find(relocation.target.package);
            if (target_package == package_indices.end() ||
                relocation.target.symbol >= tables[target_package->second]->function_signatures_.size() ||
                tables[target_package->second]->function_signatures_[relocation.target.symbol] != relocation.signature_word) {
                error = "program closure link relocation has an invalid package-local signature";
                return std::nullopt;
            }
            auto& instruction = linked->functions_[caller->second].instructions[relocation.caller_instruction];
            if (instruction.opcode != VJ_CPP_OPCODE_CALL_DIRECT ||
                instruction.call_argument_count != relocation.argument_count ||
                linked->function_signatures_[target->second] == 0) {
                error = "program closure link relocation does not match its checked call shape";
                return std::nullopt;
            }
            // Install the package-local target even when the detailed caller
            // certificate is deferred to final linked admission.
            instruction.target_function = target->second;
            const auto* caller_certificate_ptr =
                inputs[package_indices.at(relocation.caller.package)].admitted_functions;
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
            const auto caller_local = static_cast<std::size_t>(relocation.caller.symbol);
            if (caller_certificate.size() != tables[package_indices.at(relocation.caller.package)]->functions_.size() ||
                caller_local >= caller_certificate.size() ||
                instruction.first_call_argument > linked->functions_[caller->second].call_arguments.size() ||
                instruction.call_argument_count > linked->functions_[caller->second].call_arguments.size() -
                    instruction.first_call_argument) {
                error = "program closure link relocation has an invalid caller argument range";
                return std::nullopt;
            }
            const auto& target_table = linked->functions_[target->second];
            const auto& caller_table = linked->functions_[caller->second];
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
                if (value >= caller_certificate[caller_local].value_types.size() ||
                    caller_certificate[caller_local].value_types[value] !=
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
                    (caller_root != 0 && !linked->checked_types_.equivalent(
                        caller_root - 1, target_root - 1))) {
                    error = "program closure link relocation violates target canonical parameter type";
                    return std::nullopt;
                }
            }
        }
        // Source lowering uses a disjoint external identity range while the
        // dependency package is still separate. Resolve those function-value
        // identities after the package-local catalogue has been assigned its
        // final linked indices. Calls are handled by authenticated
        // relocations above; function values need the same treatment.
        {
            constexpr std::uint32_t external_base = 1u << 24;
            for (auto& function : linked->functions_) {
                for (auto& instruction : function.instructions) {
                    if (instruction.opcode != VJ_CPP_OPCODE_FUNCTION_ID ||
                        instruction.target_function < external_base) continue;
                    if (inputs.size() != 2) {
                        error = "program closure link cannot infer the owner of an external function value";
                        return std::nullopt;
                    }
                    const auto dependency_identity = inputs[1].identity;
                    const auto local = instruction.target_function - external_base;
                    const auto found = functions.find(CheckedFunctionId{dependency_identity, local});
                    if (found == functions.end()) {
                        error = "program closure link function value references an unknown dependency body";
                        return std::nullopt;
                    }
                    const auto value_root = instruction.result < function.value_type_roots.size()
                        ? function.value_type_roots[instruction.result] : 0u;
                    const auto signature = linked->function_signatures_[found->second];
                    if (!value_root || !signature || !linked->checked_types_.equivalent(
                            value_root - 1, signature - 1)) {
                        error = "program closure link function value has an unauthenticated canonical signature";
                        return std::nullopt;
                    }
                    instruction.target_function = found->second;
                    instruction.immediate = found->second;
                }
            }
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
                if (!input.admitted_functions || !input.admitted_types ||
                    input.admitted_functions->size() != input.tables->functions_.size() ||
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
                for (std::size_t local = 0; local < input.admitted_functions->size(); ++local) {
                    auto function = (*input.admitted_functions)[local];
                    std::size_t instruction = 0;
                    for (std::size_t block_index = 0; block_index < function.blocks.size(); ++block_index) {
                        auto& block = function.blocks[block_index];
                        for (auto& operation : block.instructions) {
                            if (instruction >= linked->functions_[function_base + local].instructions.size()) {
                                error = "linked admission relocation function instruction count differs";
                                return std::nullopt;
                            }
                            const auto& linked_operation =
                                linked->functions_[function_base + local].instructions[instruction++];
                            operation.opcode = static_cast<Opcode>(linked_operation.opcode);
                            operation.result = linked_operation.result;
                            operation.result_type = static_cast<ScalarType>(linked_operation.result_type);
                            operation.left = linked_operation.left;
                            operation.right = linked_operation.right;
                            operation.local_slot = linked_operation.local_slot;
                            operation.target_function = linked_operation.target_function;
                            operation.immediate = linked_operation.immediate;
                            operation.host_module_index = linked_operation.host_module_index;
                            operation.host_function_ordinal = linked_operation.host_function_ordinal;
                            operation.host_result_type_index = linked_operation.host_result_type_index;
                            operation.source_module_index = linked_operation.source_module_index;
                            operation.source_start = linked_operation.source_start;
                            operation.source_end = linked_operation.source_end;
                        }
                        if (block_index >= source.functions_[local].blocks.size()) {
                            error = "linked admission relocation block count differs";
                            return std::nullopt;
                        }
                        const auto relocated = relocate_word(
                            source.functions_[local].blocks[block_index].terminator.result_type_index);
                        if (!relocated) {
                            error = "linked admission relocation found an invalid terminator type identity";
                            return std::nullopt;
                        }
                        block.terminator.result_type_index = *relocated;
                    }
                    admitted_functions->push_back(std::move(function));
                }
                for (const auto& values : input.admitted_types->values) {
                    std::vector<std::uint32_t> relocated;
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
                    std::vector<std::uint32_t> relocated;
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
        return linked;
    }
};
} // namespace vj::engine::cpp
