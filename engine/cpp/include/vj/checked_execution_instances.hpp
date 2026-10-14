#pragma once

#include "vj/checked_instance_type_view.hpp"
#include "vj/checked_body_discovery.hpp"
#include "vj/checked_typed_body.hpp"
#include "vj/checked_compilation_graph.hpp"
#include "vj/checked_type_graph.hpp"
#include "vj/checked_source_type.hpp"
#include <cstring>
#include <chrono>
#include <filesystem>
#include <optional>
#include <mutex>
#include <unordered_set>

namespace vj::engine::cpp {

// Temporary compilation owner. Source sessions outlive this owner; no pointer
// from it survives publication of the owned executable tables.
class CheckedExecutionInstances final {
public:
    using PhaseEvent = void (*)(void*, const char*, double);
    using Counter = void (*)(void*, const char*, unsigned long long);
    struct Profile {
        PhaseEvent event = nullptr;
        void* context = nullptr;
        Counter counter = nullptr;
    };
    // External package identities occupy a disjoint, fixed range while source
    // instances are still being collected.  A moving base would invalidate
    // references published during body discovery.
    static constexpr std::uint32_t external_function_base = 1u << 24;
    enum class State { Discovered, Collecting, Ready, Failed };
    struct Function {
        const Symbol* definition;
        std::vector<CheckedInstanceTypeView::Argument> arguments;
        std::unique_ptr<CheckedInstanceTypeView> types;
        const Type* signature;
        CheckedBodyDiscovery body_discovery;
        State state = State::Discovered;
    };
    explicit CheckedExecutionInstances(const vj::semantic::CheckedCompilationGraph* sources,
                                       std::string& error, Profile profile)
        : sources_(sources), error_(&error), profile_(profile) {}
    explicit CheckedExecutionInstances(const vj::semantic::CheckedCompilationGraph* sources,
                                       std::string& error)
        : CheckedExecutionInstances(sources, error, Profile{nullptr, nullptr, nullptr}) {}
    // Long-lived lowering contexts cannot borrow the caller's diagnostic
    // string: a deferred body job may outlive the publication stack frame.
    // This owner therefore has its own diagnostic storage and exposes the
    // same collection machinery without retaining a dangling reference.
    explicit CheckedExecutionInstances(const vj::semantic::CheckedCompilationGraph* sources,
                                       Profile profile)
        : sources_(sources), owned_error_(std::make_shared<std::string>()),
          error_(owned_error_.get()), profile_(profile) {}
    ~CheckedExecutionInstances() {
        functions.clear();
        if (arena_) { type_context_destroy(&context_); arena_destroy(arena_); }
    }
    CheckedExecutionInstances(const CheckedExecutionInstances&) = delete;
    CheckedExecutionInstances& operator=(const CheckedExecutionInstances&) = delete;

    [[nodiscard]] const std::string& diagnostic() const noexcept { return *error_; }

    std::vector<std::unique_ptr<Function>> functions;
    CheckedInstanceTypeView globals;
    CheckedBodyDiscovery global_discovery;
    uint32_t entry = 0;

    bool collect(std::span<const Symbol* const> definitions, const Symbol& root,
                 std::span<const Symbol* const> global_definitions,
                 const std::unordered_map<const Symbol*, std::uint32_t>* external = nullptr,
                 bool include_all_functions = false) {
        external_ = external;
        entry_definition_ = &root;
        const auto definition_started = std::chrono::steady_clock::now();
        declarations_by_owner_.reserve(definitions.size());
        for (const auto* definition : definitions) {
            if (!definition || definition->kind != SYMBOL_FUNCTION || !definition->declaration ||
                definition->declaration->type != ASTDeclType::DECL_FUNCTION ||
                !definition->type || definition->type->kind != TypeKind::TYPE_FUNCTION)
                return fail("execution instance definition is incomplete");
            const auto [found, inserted] = definitions_.emplace(definition->declaration, definition);
            if (!inserted && !type_equal(found->second->type, definition->type))
                return fail("execution instance aliases disagree on their template signature");
            if (inserted) {
                const auto* owner = &definition->declaration->as.func;
                const auto [owner_found, owner_inserted] =
                    declarations_by_owner_.emplace(owner, definition->declaration);
                if (!owner_inserted && owner_found->second != definition->declaration)
                    return fail("execution instance owner declaration identity is duplicated");
            }
        }
        emit("cpp.lowering.instances.definition-registration", definition_started);
        const auto intern_started = std::chrono::steady_clock::now();
        const auto selected = intern(root, {}, nullptr);
        if (!selected) return false;
        entry = *selected;
        if (include_all_functions) {
            for (const auto* definition : definitions) {
                if (!definition || definition->type->kind != TypeKind::TYPE_FUNCTION ||
                    definition->type->as.function.type_param_count != 0) continue;
                // The checked package format intentionally has no erased-value
                // representation.  Do not let one dynamic stdlib helper make
                // the entire aggregate unpublishable; it remains an explicit
                // unresolved import until VJ gains a canonical Any layout.
                if (contains_erased_type(definition->type)) continue;
                if (!intern(*definition, {}, definition->type)) return false;
            }
        }
        emit("cpp.lowering.instances.intern", intern_started);
        const auto global_started = std::chrono::steady_clock::now();
        for (const auto* global : global_definitions) {
            if (!global || !global->declaration || global->declaration->type != ASTDeclType::DECL_VARIABLE ||
                !global->declaration->as.var.initializer ||
                !scan(global_discovery, globals, nullptr, global)) return false;
        }
        emit("cpp.lowering.instances.global-scan", global_started);
        const auto facts_started = std::chrono::steady_clock::now();
        // Semantic publication already knows the exact fact cardinality for
        // this immutable package. Reserve the owner indexes before ingesting
        // them so admission does not repeatedly rehash the global call map or
        // its per-owner vectors while lowering a large package.
        std::size_t checked_call_fact_count = 0;
        for (const auto& node : sources_->nodes())
            if (node.analyzer) checked_call_fact_count += node.analyzer->checked_call_facts.size();
        call_facts_.reserve(checked_call_fact_count);
        call_facts_by_owner_.reserve(definitions_.size());
        declarations_by_owner_.reserve(definitions_.size());
        body_summaries_.reserve(definitions_.size());
        for (const auto& node : sources_->nodes()) {
            if (!node.analyzer) continue;
            for (const auto& fact : node.analyzer->checked_call_facts) {
                if (!fact.expression || !fact.target || !fact.signature) {
                    return fail("checked callable fact is incomplete");
                }
                if (!fact.caller) continue;
                if (!call_facts_.emplace(CallFactKey{fact.expression, fact.caller}, &fact).second) {
                    return fail("checked callable fact is duplicated");
                }
                call_facts_by_owner_[fact.caller].push_back(&fact);
            }
            // Body facts are indexed by owner during semantic publication.
            // Do not rescan every module's fact vector here; that was the
            // repeated whole-program traversal this path is replacing.
        }
        if (sources_) {
            for (const auto* definition : definitions) {
                if (!definition || !definition->declaration) continue;
                const auto* owner = &definition->declaration->as.func;
                const auto* analyzer = sources_->declaration_owner(definition->declaration);
                if (!analyzer) continue;
                const auto summary = analyzer->checked_body_summaries.find(owner);
                if (summary != analyzer->checked_body_summaries.end()) {
                    body_summaries_.emplace(owner, summary->second);
                    auto& index = body_structure_indices_[owner];
                    index.reserve(summary->second.expression_structures.size());
                    for (std::size_t structure = 0;
                         structure < summary->second.expression_structures.size(); ++structure) {
                        const auto* expression = summary->second.expression_structures[structure].expression;
                        if (!expression || !index.emplace(expression, structure).second)
                            return fail("checked body summary has duplicate expression structure identity");
                    }
                    continue;
                }
            }
        }
        emit("cpp.lowering.instances.call-fact-index", facts_started);
        // Reserving an ID precedes scanning, so finite recursive uses reuse it.
        const auto body_started = std::chrono::steady_clock::now();
        for (size_t cursor = 0; cursor < functions.size(); ++cursor) {
            auto& function = *functions[cursor];
            function.state = State::Collecting;
            if (!scan(function.body_discovery, *function.types,
                      function.definition, nullptr)) {
                if (error().empty()) error() = "execution instance body discovery failed";
                if (function.definition && function.definition->name) {
                    error() += " [function=";
                    error() += function.definition->name;
                    error() += "]";
                }
                function.state = State::Failed;
                return false;
            }
            function.state = State::Ready;
        }
        emit("cpp.lowering.instances.body-scan", body_started);
        // Typed body products are immutable semantic outputs, but sealing is
        // an execution-product materialization step. Keep admission complete
        // without eagerly allocating every function's execution indexes.
        if (profile_.event || profile_.counter) {
            if (profile_.counter) {
                profile_.counter(profile_.context, "cpp.lowering.instances.summary-body-functions",
                    static_cast<unsigned long long>(summary_body_functions_));
            }
            double summary_scan_elapsed_ms = 0.0;
            for (const auto& function : functions) {
                summary_scan_elapsed_ms += function->body_discovery.summary_scan_elapsed_ms;
            }
            summary_scan_elapsed_ms += global_discovery.summary_scan_elapsed_ms;
            if (profile_.counter) {
                profile_.counter(profile_.context, "cpp.lowering.instances.call-fact-count",
                    static_cast<unsigned long long>(call_facts_.size()));
            }
            if (profile_.event) {
                profile_.event(profile_.context, "cpp.lowering.instances.summary-scan-ms", summary_scan_elapsed_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.call-fact-retention-ms",
                    call_fact_retention_ms_);
            }
        }
        return true;
    }

private:
    void emit(const char* phase, std::chrono::steady_clock::time_point started) const noexcept {
        if (!profile_.event || !phase) return;
        profile_.event(profile_.context, phase, std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count());
    }

    static bool contains_erased_type(const Type* source,
                                     std::unordered_set<const Type*>& seen) {
        if (!source) return true;
        const auto normalized = resolve_checked_source_type(source);
        source = normalized ? normalized->type : nullptr;
        if (!source || !seen.emplace(source).second) return false;
        switch (source->kind) {
            case TypeKind::TYPE_ANY:
            case TypeKind::TYPE_OBJECT:
            case TypeKind::TYPE_UNKNOWN:
            case TypeKind::TYPE_ERROR:
            case TypeKind::TYPE_VAR:
                return true;
            case TypeKind::TYPE_ARRAY:
                return contains_erased_type(source->as.array.element_type, seen);
            case TypeKind::TYPE_TASK:
                return contains_erased_type(source->as.task.result_type, seen);
            case TypeKind::TYPE_POINTER:
                return contains_erased_type(source->as.pointer.pointee_type, seen);
            case TypeKind::TYPE_REFERENCE:
                return contains_erased_type(source->as.reference.referenced_type, seen);
            case TypeKind::TYPE_ALIAS:
                return contains_erased_type(source->as.alias.aliased_type, seen);
            case TypeKind::TYPE_FUNCTION:
                if (contains_erased_type(source->as.function.return_type, seen)) return true;
                for (std::size_t i = 0; i < source->as.function.param_count; ++i)
                    if (contains_erased_type(source->as.function.param_types[i], seen)) return true;
                return false;
            case TypeKind::TYPE_STRUCT:
                for (std::size_t i = 0; i < source->as.structure.field_count; ++i)
                    if (contains_erased_type(source->as.structure.fields[i].type, seen)) return true;
                return false;
            case TypeKind::TYPE_UNION:
                for (std::size_t i = 0; i < source->as.union_type.variant_count; ++i)
                    if (contains_erased_type(source->as.union_type.variants[i], seen)) return true;
                return false;
            default:
                return false;
        }
    }
    static bool contains_erased_type(const Type* source) {
        std::unordered_set<const Type*> seen;
        return contains_erased_type(source, seen);
    }
    struct TypePairHash {
        std::size_t operator()(const std::pair<const Type*, const Type*>& pair) const noexcept {
            return std::hash<const void*>{}(pair.first) ^
                (std::hash<const void*>{}(pair.second) << 1);
        }
    };
    static bool structurally_equal(const Type* left, const Type* right,
                                   std::unordered_set<std::pair<const Type*, const Type*>, TypePairHash>& seen) {
        const auto lhs = resolve_checked_source_type(left);
        const auto rhs = resolve_checked_source_type(right);
        if (!lhs || !rhs || lhs->nullable != rhs->nullable) return false;
        left = lhs->type; right = rhs->type;
        if (left == right) return true;
        if (left->kind != right->kind || left->flags != right->flags) return false;
        if (!seen.emplace(left, right).second) return true;
        switch (left->kind) {
            case TypeKind::TYPE_ARRAY:
                return left->as.array.size == right->as.array.size &&
                    structurally_equal(left->as.array.element_type, right->as.array.element_type, seen);
            case TypeKind::TYPE_TASK:
                return structurally_equal(left->as.task.result_type, right->as.task.result_type, seen);
            case TypeKind::TYPE_FUNCTION:
                if (left->as.function.param_count != right->as.function.param_count ||
                    left->as.function.min_arity != right->as.function.min_arity ||
                    left->as.function.is_variadic != right->as.function.is_variadic ||
                    left->as.function.type_param_count != right->as.function.type_param_count ||
                    !structurally_equal(left->as.function.return_type, right->as.function.return_type, seen)) return false;
                for (size_t i = 0; i < left->as.function.param_count; ++i)
                    if (!structurally_equal(left->as.function.param_types[i], right->as.function.param_types[i], seen)) return false;
                return true;
            case TypeKind::TYPE_STRUCT:
                if (left->as.structure.name_length != right->as.structure.name_length ||
                    std::strncmp(left->as.structure.name ? left->as.structure.name : "",
                                 right->as.structure.name ? right->as.structure.name : "",
                                 left->as.structure.name_length) != 0 ||
                    left->as.structure.field_count != right->as.structure.field_count ||
                    left->as.structure.has_declaration_offset != right->as.structure.has_declaration_offset ||
                    left->as.structure.declaration_offset != right->as.structure.declaration_offset ||
                    std::strcmp(left->as.structure.defining_module_path ? left->as.structure.defining_module_path : "",
                                right->as.structure.defining_module_path ? right->as.structure.defining_module_path : "") != 0)
                    return false;
                for (size_t i = 0; i < left->as.structure.field_count; ++i) {
                    const auto& lf = left->as.structure.fields[i];
                    const auto& rf = right->as.structure.fields[i];
                    if (lf.name_length != rf.name_length ||
                        std::strncmp(lf.name ? lf.name : "", rf.name ? rf.name : "", lf.name_length) != 0 ||
                        lf.is_optional != rf.is_optional || lf.is_readonly != rf.is_readonly ||
                        !structurally_equal(lf.type, rf.type, seen)) return false;
                }
                return true;
            case TypeKind::TYPE_UNION:
                if (left->as.union_type.variant_count != right->as.union_type.variant_count) return false;
                for (size_t i = 0; i < left->as.union_type.variant_count; ++i)
                    if (!structurally_equal(left->as.union_type.variants[i], right->as.union_type.variants[i], seen)) return false;
                return true;
            default:
                return true;
        }
    }
    static bool admission_type_equal(const Type* left, const Type* right) {
        if (type_equal(left, right)) return true;
        std::unordered_set<std::pair<const Type*, const Type*>, TypePairHash> seen;
        return structurally_equal(left, right, seen);
    }

    struct Key { const ASTDecl* declaration; std::vector<const Type*> arguments; };
    struct Hash {
        size_t operator()(const Key& key) const {
            size_t hash = std::hash<const void*>{}(key.declaration);
            // A coarse, equality-compatible hash; full checked equality below
            // authenticates nominal owners and recursive argument structure.
            for (const auto* argument : key.arguments) {
                const auto normalized = resolve_checked_source_type(argument);
                hash = hash * 131 + (normalized ? static_cast<size_t>(normalized->type->kind) + 1 : 0);
            }
            return hash * 131 + key.arguments.size();
        }
    };
    struct Equal {
        bool operator()(const Key& left, const Key& right) const {
            if (left.declaration != right.declaration || left.arguments.size() != right.arguments.size()) return false;
            for (size_t i = 0; i < left.arguments.size(); ++i)
                if (!type_equal(left.arguments[i], right.arguments[i])) return false;
            return true;
        }
    };
    std::string& error() noexcept { return *error_; }
    const std::string& error() const noexcept { return *error_; }
    bool fail(std::string message) { if (error().empty()) error() = std::move(message); return false; }
    bool context() {
        if (arena_) return true;
        arena_ = arena_create(65536);
        if (!arena_) return fail("execution instance arena allocation failed");
        if (!type_context_init(&context_, arena_)) {
            arena_destroy(arena_); arena_ = nullptr;
            return fail("execution instance type context initialization failed");
        }
        return true;
    }
    bool parameters(const Symbol& definition, std::vector<const Type*>& output) {
        if (!definition.declaration) return fail("execution instance definition has no declaration");
        if (const auto cached = parameter_cache_.find(definition.declaration);
            cached != parameter_cache_.end()) {
            output.insert(output.end(), cached->second.begin(), cached->second.end());
            return true;
        }
        const auto& function = definition.declaration->as.func;
        const auto* owner = sources_ ? sources_->declaration_owner(definition.declaration) : nullptr;
        const auto* record = owner ? owner->declarations.find(definition.declaration) : nullptr;
        const bool external_aggregate_owner =
            module_is_authenticated_executable_owner(definition.definition_owner);
        if (sources_ && external_aggregate_owner && function.type_param_count != 0) {
            return fail("installed aggregate function unexpectedly has generic parameters");
        }
        if (sources_ && !external_aggregate_owner &&
            (!record || !record->signature_resolved || !record->body_checked)) {
            std::string message = "execution instance definition lacks an admitted checked owner";
            if (definition.name) { message += ": "; message += definition.name; }
            message += " [declaration=" + std::to_string(reinterpret_cast<std::uintptr_t>(definition.declaration));
            message += ", owner=" + std::to_string(reinterpret_cast<std::uintptr_t>(owner));
            message += ", record=" + std::to_string(reinterpret_cast<std::uintptr_t>(record)) + "]";
            if (definition.module_path) {
                message += " module_path=";
                message += definition.module_path;
            }
            if (definition.definition_owner && definition.definition_owner->resolved_path) {
                message += " owner_path=";
                message += definition.definition_owner->resolved_path;
            }
            return fail(std::move(message));
        }
        std::vector<const Type*> computed;
        const auto append = [&](const ASTTypeParam* parameters, size_t count) {
            if (count && (!owner || !parameters)) return fail("execution instance parameter owner is missing");
            for (size_t index = 0; index < count; ++index) {
                const auto* variable = owner->declarations.parameter_variable(&parameters[index]);
                if (!variable || variable->kind != TypeKind::TYPE_VAR || variable->as.var.origin != variable)
                    return fail("execution instance parameter lacks a canonical declaration identity");
                computed.push_back(variable);
            }
            return true;
        };
        if (record && record->enclosing_declaration) {
            const auto& parent = *record->enclosing_declaration;
            if (parent.type == ASTDeclType::DECL_IMPL) {
                if (!append(parent.as.impl.type_params, parent.as.impl.type_param_count)) return false;
            } else if (parent.type == ASTDeclType::DECL_STRUCT) {
                if (!append(parent.as.struct_decl.type_params, parent.as.struct_decl.type_param_count)) return false;
            } else return fail("execution instance enclosing parameter owner is unsupported");
        }
        if (!append(function.type_params, function.type_param_count)) return false;
        parameter_cache_.emplace(definition.declaration, computed);
        output.insert(output.end(), computed.begin(), computed.end());
        return true;
    }
    std::optional<uint32_t> intern(const Symbol& reference,
            std::vector<CheckedInstanceTypeView::Argument> arguments, const Type* checked_signature) {
        const auto definition = definitions_.find(reference.declaration);
        if (definition == definitions_.end()) { fail("execution instance reference is outside the checked definition graph"); return {}; }
        const auto* canonical = definition->second;
        std::vector<const Type*> keys;
        if (!parameters(*canonical, keys)) return {};
        if (keys.size() != arguments.size()) { fail("execution instance lacks complete ordered generic arguments"); return {}; }
        Key key{canonical->declaration, {}};
        for (size_t index = 0; index < keys.size(); ++index) {
            if (keys[index] != arguments[index].parameter || !arguments[index].value) {
                fail("execution instance arguments disagree with their declaration order"); return {};
            }
            key.arguments.push_back(arguments[index].value);
        }
        if (const auto found = identities_.find(key); found != identities_.end()) {
            if (checked_signature && !admission_type_equal(functions[found->second]->signature, checked_signature)) {
                fail("execution instance checked uses disagree on the concrete signature"); return {};
            }
            if (checked_signature) functions[found->second]->signature = checked_signature;
            return found->second;
        }
        if (functions.size() >= 65536) { fail("execution instance expansion exceeds the compilation limit"); return {}; }
        auto instance = std::make_unique<Function>();
        instance->definition = canonical; instance->arguments = std::move(arguments);
        if (instance->arguments.empty()) instance->types = std::make_unique<CheckedInstanceTypeView>();
        else {
            if (!context()) return {};
            auto argument_graph = CheckedTypeGraph::capture_source(key.arguments, error());
            if (!argument_graph) return {};
            if (argument_graph->nodes().size() > (1U << 18) - argument_nodes_) {
                fail("execution instance expansion exceeds the argument graph budget"); return {};
            }
            argument_nodes_ += argument_graph->nodes().size();
            instance->types = std::make_unique<CheckedInstanceTypeView>(context_, instance->arguments);
        }
        instance->signature = instance->types->resolve(canonical->type);
        if (!instance->signature || instance->signature->kind != TypeKind::TYPE_FUNCTION) {
            fail("execution instance signature resolution failed"); return {};
        }
        if (canonical->declaration->as.func.type_param_count) {
            if (!context()) return {};
            const auto& signature = instance->signature->as.function;
            auto* concrete = type_function(&context_, signature.param_types, signature.param_count,
                                          signature.return_type, signature.is_variadic);
            if (!concrete) { fail("execution instance signature allocation failed"); return {}; }
            concrete->as.function.min_arity = signature.min_arity;
            concrete->flags = instance->signature->flags & ~static_cast<uint32_t>(TypeFlags::TYPE_FLAG_GENERIC);
            instance->signature = concrete;
        }
        if (checked_signature && !admission_type_equal(instance->signature, checked_signature)) {
            fail("execution instance signature does not match its checked use"); return {};
        }
        if (checked_signature) instance->signature = checked_signature;
        const auto identity = static_cast<uint32_t>(functions.size());
        identities_.emplace(std::move(key), identity);
        functions.push_back(std::move(instance));
        return identity;
    }
    void publish_reference_metadata(const ASTFuncDecl* owner, const ASTExpr* use,
                                    const CheckedInstanceTypeView::FunctionReference& reference) {
        const auto summary = body_summaries_.find(owner);
        if (summary == body_summaries_.end() || !use) return;
        const auto owner_index = body_structure_indices_.find(owner);
        if (owner_index == body_structure_indices_.end()) return;
        const auto structure_index = owner_index->second.find(use);
        if (structure_index == owner_index->second.end()) {
            fail("checked callable reference has no sealed expression structure");
            return;
        }
        auto& structure = summary->second.expression_structures[structure_index->second];
        if (structure.has_reference &&
            (structure.reference_declaration != reference.declaration ||
             structure.reference_identity != reference.identity ||
             !type_equal(structure.reference_signature, reference.signature))) {
            fail("checked callable reference metadata disagrees with its prior publication");
            return;
        }
        structure.reference_declaration = reference.declaration;
        structure.reference_identity = reference.identity;
        structure.reference_signature = reference.signature;
        structure.has_reference = true;
    }
    bool retain(CheckedInstanceTypeView& caller, const ASTExpr* use, const Symbol& target,
                const ASTCallExpr* call, const ASTFuncDecl* owner) {
        if (const auto* existing = caller.reference(use)) {
            if (owner) publish_reference_metadata(owner, use, *existing);
            return true;
        }
        // The local definition table is the authoritative dispatch domain for
        // source-owned functions.  Only unresolved declarations can belong to
        // the external package map; probing and linearly scanning that map for
        // every local call made source admission quadratic in call count.
        const bool local_definition = target.declaration &&
            definitions_.find(target.declaration) != definitions_.end();
        if (external_ && !local_definition) {
            auto found = external_->find(&target);
            if (found == external_->end()) {
                for (auto candidate = external_->begin(); candidate != external_->end(); ++candidate)
                    if (candidate->first && candidate->first->declaration == target.declaration) {
                        found = candidate; break;
                    }
            }
            if (found == external_->end() && target.name && target.definition_owner &&
                target.definition_owner->resolved_path) {
                for (auto candidate = external_->begin(); candidate != external_->end(); ++candidate) {
                    const auto* symbol = candidate->first;
                    if (!symbol || !symbol->name || !symbol->definition_owner ||
                        !symbol->definition_owner->resolved_path) continue;
                    if (std::strcmp(symbol->name, target.name) == 0 &&
                        std::strcmp(symbol->definition_owner->resolved_path,
                                    target.definition_owner->resolved_path) == 0) {
                        found = candidate;
                        break;
                    }
                }
            }
            // Installed semantic packs may carry the same stdlib module under
            // a relocated absolute path. Match the authenticated module stem
            // and callable name in that case; never fall back to a plain global
            // name without an owner identity.
            if (found == external_->end() && target.name && target.definition_owner &&
                target.definition_owner->resolved_path) {
                const auto target_stem = std::filesystem::path(
                    target.definition_owner->resolved_path).stem().string();
                for (auto candidate = external_->begin(); candidate != external_->end(); ++candidate) {
                    const auto* symbol = candidate->first;
                    if (!symbol || !symbol->name || !symbol->definition_owner ||
                        !symbol->definition_owner->resolved_path ||
                        std::strcmp(symbol->name, target.name) != 0) continue;
                    const auto candidate_stem = std::filesystem::path(
                        symbol->definition_owner->resolved_path).stem().string();
                    if (!target_stem.empty() && target_stem == candidate_stem) {
                        found = candidate;
                        break;
                    }
                }
            }
            if (found != external_->end()) {
                const auto signature = call ? caller.resolve(call->checked_signature) : caller.expression(use);
                if (!signature || found->second > UINT32_MAX - external_function_base)
                    return fail("external callable lacks a checked signature identity");
                const CheckedInstanceTypeView::FunctionReference reference{
                    target.declaration, external_function_base + found->second, signature};
                if (!caller.publish_reference(use, reference))
                    return fail("external callable reference publication failed");
                if (owner) publish_reference_metadata(owner, use, reference);
                return true;
            }
            if (target.name && target.name[0] != '\0') {
                std::string message = "external callable is absent from the authenticated package export index: ";
                message += target.name;
                if (target.module_path && target.module_path[0] != '\0') {
                    message += " module=";
                    message += target.module_path;
                }
                if (target.definition_owner && target.definition_owner->resolved_path) {
                    message += " owner=";
                    message += target.definition_owner->resolved_path;
                }
                message += " [exports=" + std::to_string(external_->size()) + "]";
                return fail(std::move(message));
            }
        }
        if (!target.declaration || target.declaration->type != ASTDeclType::DECL_FUNCTION) {
            std::string message = "execution instance callable binding lacks a function declaration";
            if (target.name && target.name[0] != '\0') {
                message += ": ";
                message += target.name;
            }
            if (target.module_path && target.module_path[0] != '\0') {
                message += " (";
                message += target.module_path;
                message += ")";
            }
            message += " [kind=" + std::to_string(static_cast<int>(target.kind));
            message += ", declaration=" + std::to_string(reinterpret_cast<std::uintptr_t>(target.declaration));
            message += ", module=" + std::to_string(reinterpret_cast<std::uintptr_t>(target.module));
            message += "]";
            return fail(std::move(message));
        }
        const auto* signature = call ? caller.resolve(call->checked_signature) : caller.expression(use);
        if (!signature) return fail("execution instance callable use lacks a checked signature");
        std::vector<const Type*> keys;
        if (!parameters(target, keys)) return false;
        std::vector<CheckedInstanceTypeView::Argument> arguments;
        const auto own_count = target.declaration->as.func.type_param_count;
        if (keys.size() < own_count) return fail("execution instance parameter vector is incomplete");
        const size_t parent_count = keys.size() - own_count;
        if (!call && !keys.empty()) return fail("generic callable value lacks checked concrete arguments");
        for (size_t index = 0; index < parent_count; ++index) {
            const auto* substitution = call->checked_receiver_substitution;
            Type* replacement = nullptr;
            if (substitution && substitution->parameter_variables && substitution->param_types)
                for (size_t slot = 0; slot < substitution->count; ++slot)
                    if (substitution->parameter_variables[slot] == keys[index]) replacement = substitution->param_types[slot];
            const auto* value = caller.resolve(replacement);
            if (!value) return fail("execution instance receiver lacks a checked parent argument");
            arguments.push_back({keys[index], const_cast<Type*>(value)});
        }
        if (call && (call->checked_generic_argument_count != own_count ||
            (own_count && !call->checked_generic_arguments))) return fail("execution instance call lacks ordered checked own arguments");
        for (size_t index = 0; index < own_count; ++index) {
            const auto* value = caller.resolve(call->checked_generic_arguments[index]);
            if (!value) return fail("execution instance own argument resolution failed");
            arguments.push_back({keys[parent_count + index], const_cast<Type*>(value)});
        }
        const auto identity = intern(target, std::move(arguments), signature);
        if (!identity) {
            if (target.name && target.name[0] != '\0' &&
                error().find(" for callable ") == std::string::npos) {
                error() += " for callable ";
                error() += target.name;
            }
            return false;
        }
        const auto& function = *functions[*identity];
        const CheckedInstanceTypeView::FunctionReference reference{function.definition->declaration, *identity, function.signature};
        if (!caller.publish_reference(use, reference)) return fail("execution instance reference publication failed");
        if (owner) publish_reference_metadata(owner, use, reference);
        const auto* callee = call ? call->callee : use;
        if (!callee || !caller.publish_reference(callee, reference))
            return fail("execution instance callable reference publication failed");
        // A checked call is consumed through its reference by CFG lowering.
        // Callable-use metadata is only needed for a function value that is
        // not itself a call; publishing it for every call duplicated a large
        // per-site hash-table write during source admission.
        if (!call && !caller.publish_callable_use(callee, function.signature))
            return fail("execution instance callable type publication failed");
        return true;
    }
    bool scan(CheckedBodyDiscovery& discovery, CheckedInstanceTypeView& caller,
              const Symbol* definition, const Symbol* global) {
        const bool external_aggregate_owner = definition &&
            module_is_authenticated_executable_owner(definition->definition_owner);
        const bool has_source_owner = definition && sources_ && definition->declaration &&
            !external_aggregate_owner && sources_->declaration_owner(definition->declaration);
        const auto retain_call_fact = [&](const CheckedCallFact& fact) {
            if (!fact.expression || !fact.target || !fact.signature || !fact.caller ||
                !definition || fact.caller != &definition->declaration->as.func ||
                fact.target->kind != SYMBOL_FUNCTION || fact.target->compiler_host_identity)
                return true;
            const auto* call = fact.expression->type == ASTExprType::EXPR_CALL
                ? &fact.expression->as.call : nullptr;
            if (!call) return true;
            // Source-owned call facts are published together with the
            // instantiated AST call and deliberately share its immutable
            // signature object.  Re-running structural type equality for
            // every call site duplicated semantic validation during startup.
            // A pointer mismatch is therefore a publication invariant failure
            // on this path; legacy external facts retain the conservative
            // structural check below.
            if (fact.signature != call->checked_signature) {
                const bool source_owned = has_source_owner;
                if (source_owned || !type_equal(fact.signature, call->checked_signature)) {
                    error() = "checked callable fact signature disagrees with the AST fact";
                    return false;
                }
            }
            const auto started = std::chrono::steady_clock::now();
            const bool retained = retain(caller, const_cast<ASTExpr*>(fact.expression), *fact.target, call,
                definition ? &definition->declaration->as.func : nullptr);
            call_fact_retention_ms_ += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started).count();
            if (retained) return true;
            if (error().empty()) error() = "execution instance semantic call-fact collection failed";
            error() = "execution instance call fact at source offset " +
                std::to_string(fact.expression->location.offset) + ": " + error();
            return false;
        };
        const auto retain_use = [&](ASTExpr* expression, const Symbol* authenticated_target = nullptr) {
            // Function-body call edges were already authenticated and indexed
            // during semantic checking. Do not rediscover them from syntax.
            // Global initializer call edges use the same authenticated summary
            // contract as function bodies.
            const Symbol* target = authenticated_target;
            const ASTCallExpr* call = nullptr;
            if (!authenticated_target) {
                switch (expression->type) {
                    case ASTExprType::EXPR_CALL: {
                        const auto fact = call_facts_.find(CallFactKey{
                            expression, definition ? &definition->declaration->as.func : nullptr});
                        if (fact == call_facts_.end() || !fact->second) {
                            target = expression->as.call.checked_target;
                        } else {
                            target = fact->second->target;
                        }
                        call = &expression->as.call;
                        if (fact != call_facts_.end() && fact->second &&
                            fact->second->signature != call->checked_signature &&
                            !type_equal(fact->second->signature, call->checked_signature)) {
                            error() = "checked callable fact signature disagrees with the AST fact";
                            return false;
                        }
                        break;
                    }
                    case ASTExprType::EXPR_IDENTIFIER: target = expression->as.identifier.checked_binding; break;
                    case ASTExprType::EXPR_MEMBER: target = expression->as.member.checked_binding; break;
                    case ASTExprType::EXPR_SCOPE_ACCESS: target = expression->as.scope.checked_binding; break;
                    default: break;
                }
            }
            if (!target || target->kind != SYMBOL_FUNCTION || target->compiler_host_identity)
                return true;
            if (retain(caller, expression, *target, call,
                    definition ? &definition->declaration->as.func : nullptr)) return true;
            if (error().empty()) error() = "execution instance reference collection failed";
            error() = "execution instance use at source offset " + std::to_string(expression->location.offset) + ": " + error();
            return false;
        };
        const Symbol* function_values[1] = {definition};
        const std::span<const Symbol* const> functions = definition
            ? std::span<const Symbol* const>(function_values, 1) : std::span<const Symbol* const>{};
        if (definition && has_source_owner) {
            const auto* owner = &definition->declaration->as.func;
            if (const auto summary = body_summaries_.find(owner);
                       summary != body_summaries_.end()) {
                ++summary_body_functions_;
                if (!discovery.scan_summary(summary->second, error(), caller, retain_use) ||
                    caller.failed()) return false;
            } else {
                error() = "source owner lacks a complete checked body summary";
                if (definition->name) { error() += ": "; error() += definition->name; }
                return false;
            }
        } else if (has_source_owner) {
            const auto* body = definition->declaration->as.func.body;
            const bool empty_body = !body ||
                (body->type == ASTStmtType::STMT_BLOCK && body->as.block.count == 0);
            if (!empty_body) {
                error() = "checked body facts are missing for source function";
                if (definition->name) {
                    error() += ": ";
                    error() += definition->name;
                }
                return false;
            }
        } else if (definition && !has_source_owner) {
            // An installed aggregate or bytecode artifact is already an
            // authenticated executable owner. Its call edges belong to the
            // package certificate and linked tables; the declaration AST is
            // only provenance and must never be rescanned here. Reopening it
            // would recreate the old source admission path and could assign
            // local execution identities to a dependency-owned body.
            if (!external_aggregate_owner)
                return fail("execution instance owner has no authenticated source or package body");
            // No local call facts is valid for a package body whose
            // executable table is already linked. Any required target
            // identity is consumed from that table by the component linker,
            // not discovered from source syntax.
        } else {
            if (!functions.empty())
                return fail("source function discovery requires a complete typed body summary");
            if (global) {
                if (!sources_ || !global->declaration)
                    return fail("source global has no checked compilation owner");
                const auto* analyzer = sources_->declaration_owner(global->declaration);
                const CheckedBodySummary* summary_product = nullptr;
                if (analyzer) {
                    const auto summary = analyzer->checked_global_summaries.find(global->declaration);
                    if (summary != analyzer->checked_global_summaries.end())
                        summary_product = &summary->second;
                }
                if (!summary_product || !summary_product->execution_structure_validated)
                    return fail("source global lacks a complete checked initializer summary");
                if (!discovery.scan_summary(*summary_product, error(), caller, retain_use) || caller.failed())
                    return false;
            }
        }
        if (definition) {
            const auto owner = &definition->declaration->as.func;
            const auto indexed = call_facts_by_owner_.find(owner);
            if (indexed != call_facts_by_owner_.end())
                for (const auto* fact : indexed->second)
                    if (fact && !retain_call_fact(*fact)) return false;
        }
        return true;
    }
    const vj::semantic::CheckedCompilationGraph* sources_;
    const std::unordered_map<const Symbol*, std::uint32_t>* external_ = nullptr;
    std::shared_ptr<std::string> owned_error_;
    std::string* error_;
    Profile profile_;
    std::unordered_map<const ASTDecl*, const Symbol*> definitions_;
    std::unordered_map<const ASTFuncDecl*, const ASTDecl*> declarations_by_owner_;
    std::unordered_map<Key, uint32_t, Hash, Equal> identities_;
    struct CallFactKey final {
        const ASTExpr* expression;
        const ASTFuncDecl* caller;
        bool operator==(const CallFactKey& other) const noexcept {
            return expression == other.expression && caller == other.caller;
        }
    };
    struct CallFactKeyHash final {
        std::size_t operator()(const CallFactKey& key) const noexcept {
            return std::hash<const void*>{}(key.expression) ^
                (std::hash<const void*>{}(key.caller) << 1);
        }
    };
    std::unordered_map<CallFactKey, const CheckedCallFact*, CallFactKeyHash> call_facts_;
    std::unordered_map<const ASTFuncDecl*, std::vector<const CheckedCallFact*>> call_facts_by_owner_;
    std::unordered_map<const ASTDecl*, std::vector<const Type*>> parameter_cache_;
    std::unordered_map<const ASTFuncDecl*, CheckedBodySummary> body_summaries_;
    std::unordered_map<const ASTFuncDecl*,
        std::unordered_map<const ASTExpr*, std::size_t>> body_structure_indices_;
    const Symbol* entry_definition_ = nullptr;
    Arena* arena_ = nullptr;
    TypeContext context_{};
    size_t argument_nodes_ = 0;
    size_t summary_body_functions_ = 0;
    double call_fact_retention_ms_ = 0.0;

public:
    [[nodiscard]] bool has_complete_body_product(const ASTFuncDecl* owner) const noexcept {
        if (!owner) return false;
        const auto found = body_summaries_.find(owner);
        if (found == body_summaries_.end()) return false;
        const auto& summary = found->second;
        // Presence of a summary is only an index existence check.  Deferred
        // lowering is an execution boundary and may proceed only from the
        // semantic owner's positive certificate.  In particular, never let a
        // partially visited body fall through to AST discovery and turn a
        // missing fact into executable state.
        if (!summary.execution_structure_validated ||
            summary.statements.size() != summary.statement_structures.size() ||
            summary.statements.size() != summary.statement_keys.size() ||
            summary.expression_order.size() != summary.expression_structures.size() ||
            summary.expression_order.size() != summary.expression_order_keys.size()) {
            return false;
        }
        return true;
    }

    [[nodiscard]] std::string body_product_diagnostic(const ASTFuncDecl* owner) const {
        if (!owner) return "missing function owner";
        const auto found = body_summaries_.find(owner);
        if (found == body_summaries_.end()) return "missing semantic body summary";
        const auto& summary = found->second;
        if (!summary.execution_structure_validated) return "semantic structure certificate is not validated";
        if (summary.statements.size() != summary.statement_structures.size())
            return "statement structure count mismatch";
        if (summary.statements.size() != summary.statement_keys.size())
            return "statement key count mismatch";
        if (summary.expression_order.size() != summary.expression_structures.size())
            return "expression structure count mismatch";
        if (summary.expression_order.size() != summary.expression_order_keys.size())
            return "expression key count mismatch";
        return "unknown incomplete body product";
    }

    [[nodiscard]] std::shared_ptr<const CheckedTypedBody>
    typed_body_for(const ASTFuncDecl* owner, std::string& error) const {
        error.clear();
        if (!owner || !has_complete_body_product(owner)) {
            error = "checked typed body owner has no complete semantic body product";
            return {};
        }
        std::lock_guard guard(typed_bodies_mutex_);
        if (const auto found = typed_bodies_.find(owner); found != typed_bodies_.end())
            return found->second;
        const auto declaration_it = declarations_by_owner_.find(owner);
        const ASTDecl* declaration = declaration_it == declarations_by_owner_.end()
            ? nullptr : declaration_it->second;
        const auto* analyzer = declaration && sources_ ? sources_->declaration_owner(declaration) : nullptr;
        if (!analyzer) {
            error = "checked typed body owner has no semantic analyzer";
            return {};
        }
        const auto summary = body_summaries_.find(owner);
        if (summary == body_summaries_.end()) {
            error = "checked typed body owner has no checked summary";
            return {};
        }
        const auto indexed = analyzer->checked_body_fact_indices.find(owner);
        std::vector<CheckedBodyFact> facts;
        if (indexed != analyzer->checked_body_fact_indices.end()) {
            facts.reserve(indexed->second.size());
            for (const auto position : indexed->second) {
                if (position >= analyzer->checked_body_facts.size()) {
                    error = "checked body fact owner index is stale while sealing typed body";
                    return {};
                }
                facts.push_back(analyzer->checked_body_facts[position]);
            }
        }
        std::string typed_error;
        auto typed = CheckedTypedBody::seal(owner, summary->second, facts, typed_error);
        if (!typed) {
            error = typed_error.empty() ? "checked typed body sealing failed" : std::move(typed_error);
            return {};
        }
        typed_bodies_.emplace(owner, typed);
        return typed;
    }

private:
    mutable std::unordered_map<const ASTFuncDecl*, std::shared_ptr<const CheckedTypedBody>> typed_bodies_;
    mutable std::mutex typed_bodies_mutex_;
};

} // namespace vj::engine::cpp
