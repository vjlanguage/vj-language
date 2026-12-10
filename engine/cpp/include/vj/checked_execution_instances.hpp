#pragma once

#include "vj/checked_instance_type_view.hpp"
#include "vj/checked_body_discovery.hpp"
#include "vj/checked_typed_body.hpp"
#include "vj/checked_compilation_graph.hpp"
#include "vj/checked_type_graph.hpp"
#include "vj/checked_callable_declaration.hpp"
#include "vj/checked_body_materialization.hpp"
#include "vj/checked_source_type.hpp"
#include <cstring>
#include <chrono>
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
        global_initializers.clear();
        if (arena_) { type_context_destroy(&context_); arena_destroy(arena_); }
    }
    CheckedExecutionInstances(const CheckedExecutionInstances&) = delete;
    CheckedExecutionInstances& operator=(const CheckedExecutionInstances&) = delete;

    [[nodiscard]] const std::string& diagnostic() const noexcept { return *error_; }

    std::vector<std::unique_ptr<Function>> functions;
    struct GlobalInitializer final {
        const Symbol* definition = nullptr;
        CheckedInstanceTypeView types;
        CheckedBodyDiscovery discovery;
        std::shared_ptr<const CheckedTypedBody> body;
    };
    // Stable declaration owners; deferred jobs pin this collector. Callable
    // metadata from different initializers never shares a mutable type view.
    std::vector<std::unique_ptr<GlobalInitializer>> global_initializers;
    [[nodiscard]] const auto& external_functions() const noexcept { return external_storage_; }
    [[nodiscard]] const auto& interface_method_instances() const noexcept {
        return interface_method_instances_;
    }
    uint32_t entry = 0;

    bool collect(std::span<const Symbol* const> definitions, const Symbol& root,
                 std::span<const Symbol* const> global_definitions,
                 const std::unordered_map<const Symbol*, std::uint32_t>* external = nullptr,
                 std::span<const Symbol* const> public_roots = {}) {
        external_storage_ = external ? *external : std::unordered_map<const Symbol*, std::uint32_t>{};
        external_ = external ? &external_storage_ : nullptr;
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
        for (const auto* definition : public_roots) {
            if (!definition || !definition->declaration || !definition->type ||
                definition->type->kind != TypeKind::TYPE_FUNCTION ||
                !definitions_.contains(definition->declaration) ||
                definitions_.at(definition->declaration) != definition)
                return fail("public execution root lacks its exact checked definition");
            // Compiler builtins have no source body to publish. Their checked
            // host contract is resolved at each call site instead.
            if (definition->flags & SYMBOL_FLAG_BUILTIN) continue;
            // Templates remain checked authority, not invented concrete bodies.
            // A concrete use still goes through ordinary instance admission.
            std::vector<const Type*> parameters;
            if (!this->parameters(*definition, parameters)) return false;
            if (!parameters.empty() || contains_erased_type(definition->type)) continue;
            if (!intern(*definition, {}, definition->type)) return false;
        }
        emit("cpp.lowering.instances.intern", intern_started);
        const auto global_started = std::chrono::steady_clock::now();
        global_initializers.reserve(global_definitions.size());
        std::unordered_set<const ASTDecl*> global_declarations;
        std::unordered_set<CheckedLambdaIdentity, CheckedLambdaIdentityHash> global_lambdas;
        for (const auto* global : global_definitions) {
            if (!global || !global->declaration || global->declaration->type != ASTDeclType::DECL_VARIABLE ||
                global->declaration->as.var.checked_binding != global ||
                !global->declaration->as.var.initializer ||
                !global_declarations.insert(global->declaration).second)
                return fail("global initializer requires a unique canonical checked declaration");
            auto initializer=std::make_unique<GlobalInitializer>();
            initializer->definition=global;
            const auto* analyzer = sources_ ? sources_->declaration_owner(global->declaration) : nullptr;
            if (!analyzer) return fail("global initializer lacks its checked source owner");
            const auto summary = analyzer->checked_global_summaries.find(global->declaration);
            if (summary == analyzer->checked_global_summaries.end())
                return fail("global initializer lacks its checked body summary");
            initializer->body = CheckedTypedBody::seal_initializer(global->declaration, summary->second, error());
            if (!initializer->body) return false;
            if (!scan(initializer->discovery, initializer->types, nullptr, initializer->body)) return false;
            for (const auto& lambda : initializer->discovery.lambda_bodies)
                if (!lambda.body || !global_lambdas.insert(lambda.body).second)
                    return fail("global lambda discovery repeats a checked declaration owner");
            global_initializers.push_back(std::move(initializer));
        }
        emit("cpp.lowering.instances.global-scan", global_started);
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
        // Only reached bodies are sealed by discovery. Deferred lowering shares
        // those immutable products instead of retaining semantic summaries.
        if (profile_.event || profile_.counter) {
            if (profile_.counter) {
                profile_.counter(profile_.context, "cpp.lowering.instances.summary-body-functions",
                    static_cast<unsigned long long>(summary_body_functions_));
            }
            double summary_scan_elapsed_ms = 0.0;
            for (const auto& function : functions) {
                summary_scan_elapsed_ms += function->body_discovery.summary_scan_elapsed_ms;
            }
            for (const auto& initializer : global_initializers)
                summary_scan_elapsed_ms += initializer->discovery.summary_scan_elapsed_ms;
            if (profile_.counter) {
                profile_.counter(profile_.context, "cpp.lowering.instances.checked-call-count",
                    static_cast<unsigned long long>(checked_call_count_));
            }
            if (profile_.event) {
                profile_.event(profile_.context, "cpp.lowering.instances.summary-scan-ms", summary_scan_elapsed_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.call-fact-retention-ms",
                    call_fact_retention_ms_);
                profile_.event(profile_.context, "cpp.lowering.instances.typed-body-materialization-ms",
                    typed_body_materialization_ms_);
                profile_.event(profile_.context, "cpp.lowering.instances.body-admission-ms",
                    body_materialization_timing_.admission_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.body-validation-ms",
                    body_materialization_timing_.validation_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.body-construction-ms",
                    body_materialization_timing_.construction_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.body-summary-seal-ms",
                    body_summary_seal_ms_);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-expression-order-ms",
                    body_seal_timing_.expression_order_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-structure-copy-ms",
                    body_seal_timing_.structure_copy_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-statement-index-ms",
                    body_seal_timing_.statement_index_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-fact-index-ms",
                    body_seal_timing_.fact_index_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-topology-finalize-ms",
                    body_seal_timing_.topology_finalize_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-expression-structure-index-ms",
                    body_seal_timing_.expression_structure_index_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-statement-structure-index-ms",
                    body_seal_timing_.statement_structure_index_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-expression-topology-ms",
                    body_seal_timing_.expression_topology_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-statement-topology-ms",
                    body_seal_timing_.statement_topology_ms);
                profile_.event(profile_.context, "cpp.lowering.instances.seal-discovery-index-ms",
                    body_seal_timing_.discovery_index_ms);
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
            case TypeKind::TYPE_OBJECT:
            case TypeKind::TYPE_UNKNOWN:
            case TypeKind::TYPE_ERROR:
            case TypeKind::TYPE_VAR:
                return true;
            // Any is a concrete dynamic value representation in checked CFGs
            // and package signatures. Keep exported any-based APIs callable
            // across package boundaries; only unresolved/open type forms are
            // excluded from public execution roots.
            case TypeKind::TYPE_ANY:
                return false;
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
    const CheckedCallableDeclaration* declaration(const Symbol& definition) {
        if (!definition.declaration) {
            fail("execution instance definition has no declaration"); return nullptr;
        }
        // Cache exact admitted bindings, not declaration-pointer lookalikes.
        // Distinct registered aliases are admitted independently, preserving
        // their canonical binder proof without imposing pointer-equal types.
        if (const auto found = declarations_.find(&definition); found != declarations_.end()) {
            if (found->second.signature() != definition.type) {
                fail("execution instance aliases disagree on their admitted signature"); return nullptr;
            }
            return &found->second;
        }
        auto admitted = CheckedCallableDeclaration::admit(definition, sources_, error());
        if (!admitted) return nullptr;
        return &declarations_.emplace(&definition, std::move(*admitted)).first->second;
    }
    bool parameters(const Symbol& definition, std::vector<const Type*>& output) {
        const auto* admitted = declaration(definition);
        if (!admitted) return false;
        output.insert(output.end(), admitted->parameters().begin(), admitted->parameters().end());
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
            auto argument_graph = CheckedTypeGraph::capture_source(key.arguments, error(),nullptr,nullptr,sources_);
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
        const auto* admitted = declaration(*canonical);
        if (!admitted) return {};
        if (admitted->own_count()) {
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
    bool retain(CheckedInstanceTypeView& caller, const CheckedTypedBody& body, std::uint32_t use, const Symbol& target,
                const CheckedExpressionStructure* call) {
        if (const auto* existing = caller.reference(body, use)) {
            if (existing->declaration != target.declaration)
                return fail("execution instance indexed reference disagrees with its discovery target");
            return true;
        }
        // The local definition table is the authoritative dispatch domain for
        // source-owned functions.  Only unresolved declarations can belong to
        // the external package map; probing and linearly scanning that map for
        // every local call made source admission quadratic in call count.
        const auto local_definition = definitions_.find(target.declaration);
        // Compiler-private generic intrinsics lower directly to checked CFG
        // operations. They intentionally have no source declaration or
        // execution-instance identity; retaining one here would turn the
        // intrinsic into an ordinary callable and bypass its opcode boundary.
        if (target.name && (target.flags & SYMBOL_FLAG_COMPILER_PRIVATE) &&
            (std::strcmp(target.name, "_task_close") == 0 ||
             std::strcmp(target.name, "_task_is_ready") == 0 ||
             std::strcmp(target.name, "_event_loop_next_tick_enqueue") == 0 ||
             std::strcmp(target.name, "_event_loop_next_tick_await") == 0 ||
             std::strcmp(target.name, "_event_loop_external_callback_enqueue") == 0))
            return true;
        if (external_ && local_definition == definitions_.end()) {
            auto found = external_->find(&target);
            // Only the canonical provider registrar may publish aliases.
            // Declaration pointers, names and relocated path stems are not
            // executable ownership proofs.
            if (found != external_->end()) {
                const auto signature = call ? caller.resolve(call->call_signature) : caller.expression_type(body, use);
                if (!signature || found->second > UINT32_MAX - external_function_base)
                    return fail("external callable lacks a checked signature identity");
                const CheckedInstanceTypeView::FunctionReference reference{
                    target.declaration, external_function_base + found->second, signature};
                if (!caller.publish_reference(body, use, reference))
                    return fail("external callable reference publication failed");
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
        const auto* signature = call ? caller.resolve(call->call_signature) : caller.expression_type(body, use);
        if (!signature) return fail("execution instance callable use lacks a checked signature");
        const Symbol* parameter_owner = &target;
        if (local_definition != definitions_.end() && target.definition_owner &&
            target.definition_owner->checked_body_store) {
            const auto* canonical = local_definition->second;
            if (canonical->definition_owner != target.definition_owner ||
                canonical->type != target.type)
                return fail("execution instance package alias changes its definition or signature");
            parameter_owner = canonical;
        }
        std::vector<const Type*> keys;
        if (!parameters(*parameter_owner, keys)) return false;
        std::vector<CheckedInstanceTypeView::Argument> arguments;
        const auto* admitted = declaration(*parameter_owner);
        if (!admitted) return false;
        const auto own_count = admitted->own_count();
        if (keys.size() < own_count) return fail("execution instance parameter vector is incomplete");
        const size_t parent_count = keys.size() - own_count;
        if (call && parent_count != 0 &&
            call->call_instantiation.receiver_arguments.size() != parent_count)
            return fail("execution instance receiver arguments disagree with their declaration ownership");
        if (!call && !keys.empty()) return fail("generic callable value lacks checked concrete arguments");
        for (size_t index = 0; index < parent_count; ++index) {
            const Type* replacement = nullptr;
            for (const auto& argument : call->call_instantiation.receiver_arguments)
                if (argument.parameter == keys[index]) replacement = argument.value;
            const auto* value = caller.resolve(replacement);
            if (!value) return fail("execution instance receiver lacks a checked parent argument");
            arguments.push_back({keys[index], const_cast<Type*>(value)});
        }
        if (call && call->call_instantiation.own_arguments.size() != own_count)
            return fail("execution instance call lacks ordered checked own arguments");
        for (size_t index = 0; index < own_count; ++index) {
            const auto* value = caller.resolve(call->call_instantiation.own_arguments[index]);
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
        if (!caller.publish_reference(body, use, reference)) return fail("execution instance reference publication failed");
        if (call && call->call_has_callee_operand &&
            (call->operand_expression_indices.empty() ||
             !caller.publish_reference(body, call->operand_expression_indices.front(), reference)))
            return fail("execution instance callable reference publication failed");
        return true;
    }
    const Symbol* constrained_method_target(CheckedInstanceTypeView& caller,
                                            const CheckedTypedBody& body,
                                            const CheckedExpressionStructure& call,
                                            const Symbol* owner) {
        if (!owner || !owner->type || owner->type->kind != TypeKind::TYPE_FUNCTION ||
            !owner->type->as.function.type_param_count ||
            call.call_receiver_parameter_count != 1 || !call.call_has_callee_operand ||
            call.operand_expression_indices.empty() || !call.call_signature)
            return nullptr;
        const auto callee_index = call.operand_expression_indices.front();
        if (callee_index >= body.expressions.size() ||
            callee_index >= body.expression_structure_indices.size()) return nullptr;
        const auto callee_structure_index = body.expression_structure_indices[callee_index];
        if (callee_structure_index == UINT32_MAX ||
            callee_structure_index >= body.expression_structures.size()) return nullptr;
        const auto& callee = body.expression_structures[callee_structure_index];
        if (callee.kind != ASTExprType::EXPR_MEMBER || callee.member_name.empty() ||
            callee.operand_expression_indices.empty()) return nullptr;
        const auto receiver_index = callee.operand_expression_indices.front();
        if (receiver_index >= body.expressions.size()) return nullptr;
        const auto* receiver_template = body.expressions[receiver_index].type;
        if (!receiver_template) return nullptr;

        const TypeParam* parameter = nullptr;
        const auto& generic = owner->type->as.function;
        const auto* receiver_variable = type_resolve(const_cast<Type*>(receiver_template));
        const auto* receiver_name = receiver_variable && receiver_variable->kind == TypeKind::TYPE_VAR
            ? receiver_variable->as.var.name : nullptr;
        if (!generic.type_params) return nullptr;
        for (size_t index = 0; index < generic.type_param_count; ++index) {
            const auto* variable = generic.type_param_variables
                ? generic.type_param_variables[index] : nullptr;
            if ((variable && type_equal(variable, receiver_template)) ||
                (receiver_name && generic.type_params[index].name &&
                 std::strcmp(receiver_name, generic.type_params[index].name) == 0)) {
                parameter = &generic.type_params[index];
                break;
            }
        }
        if (!parameter || !parameter->constraint) return nullptr;
        const auto* concrete_receiver = caller.resolve(receiver_template);
        const auto* constraint = caller.resolve(parameter->constraint);
        if (!concrete_receiver || concrete_receiver->kind != TypeKind::TYPE_STRUCT ||
            !constraint || !type_satisfies_constraint(&context_, concrete_receiver, constraint))
            return nullptr;
        const auto* signature = caller.resolve(call.call_signature);
        if (!signature || signature->kind != TypeKind::TYPE_FUNCTION) return nullptr;

        const auto& concrete = concrete_receiver->as.structure;
        if (!concrete.name || !concrete.name_length) return nullptr;
        const std::string qualified_name = std::string(concrete.name, concrete.name_length) +
            "::" + callee.member_name;
        const Symbol* selected = nullptr;
        for (const auto& [declaration, candidate] : definitions_) {
            (void)declaration;
            if (!candidate || candidate->kind != SYMBOL_FUNCTION || !candidate->name ||
                qualified_name != candidate->name || !candidate->type ||
                (concrete.defining_module_path && candidate->module_path &&
                 std::strcmp(concrete.defining_module_path, candidate->module_path) != 0))
                continue;
            const auto* implementation = caller.resolve(candidate->type);
            if (!implementation || implementation->kind != TypeKind::TYPE_FUNCTION ||
                implementation->as.function.param_count != signature->as.function.param_count ||
                implementation->as.function.is_variadic != signature->as.function.is_variadic ||
                !type_equal(implementation->as.function.return_type, signature->as.function.return_type) ||
                (implementation->as.function.param_count &&
                 (!implementation->as.function.param_types || !signature->as.function.param_types)))
                continue;
            bool matches = true;
            for (size_t index = 0; matches && index < implementation->as.function.param_count; ++index)
                matches = type_equal(implementation->as.function.param_types[index],
                                     signature->as.function.param_types[index]);
            if (!matches) continue;
            if (selected) return nullptr;
            selected = candidate;
        }
        return selected;
    }
    bool scan(CheckedBodyDiscovery& discovery, CheckedInstanceTypeView& caller,
              const Symbol* definition, std::shared_ptr<const CheckedTypedBody> body) {
        if (definition) {
            // Installed concrete bodies already carry linked call authority.
            if (module_is_authenticated_executable_owner(definition->definition_owner)) {
                const auto* admitted = declaration(*definition);
                if (!admitted) return false;
                if (admitted->parameters().empty()) return true;
            }
            const auto materialization_started = std::chrono::steady_clock::now();
            body = typed_body_for(&definition->declaration->as.func, error());
            typed_body_materialization_ms_ += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - materialization_started).count();
            if (!body) return false;
            ++summary_body_functions_;
        }
        if (!body || !caller.bind_body(body))
            return fail("execution instance owner lacks its unique retained checked body");
        // Calls precede callable values: a direct callee shares its call's
        // concrete identity and cannot be instantiated as a generic value.
        for (std::uint32_t use = 0; use < body->expressions.size(); ++use) {
            if (use >= body->expression_structure_indices.size() ||
                body->expression_structure_indices[use] >= body->expression_structures.size())
                return fail("execution instance expression lacks a checked structure identity");
            const auto& structure = body->expression_structures[body->expression_structure_indices[use]];
            if (structure.kind != ASTExprType::EXPR_CALL) continue;
            if (!structure.call_instantiation.valid())
                return fail("execution instance call lacks a complete checked instantiation");
            if (structure.call_has_callee_operand &&
                (structure.operand_expression_indices.empty() ||
                 structure.operand_expression_indices.front() >= body->expressions.size()))
                return fail("execution instance callee is outside its checked body");
            const Symbol* call_target = structure.call_target;
            if (!call_target && structure.call_receiver_parameter_count == 1 &&
                structure.call_has_callee_operand && structure.call_variant &&
                structure.call_variant->kind == SYMBOL_FUNCTION)
                call_target = structure.call_variant;
            if (!call_target)
                call_target = constrained_method_target(caller, *body, structure, definition);
            if (!call_target || call_target->kind != SYMBOL_FUNCTION ||
                call_target->compiler_host_identity || (call_target->flags & SYMBOL_FLAG_BUILTIN)) continue;
            if (!structure.call_signature)
                return fail("execution instance call lacks a checked signature");
            ++checked_call_count_;
            const auto started = std::chrono::steady_clock::now();
            const bool retained = retain(caller, *body, use, *call_target, &structure);
            call_fact_retention_ms_ += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started).count();
            if (!retained) {
                if (error().empty()) error() = "execution instance checked call collection failed";
                error() = "execution instance call fact at source offset " +
                    std::to_string(structure.source_offset) + ": " + error();
                return false;
            }
        }
        for (const auto& structure : body->expression_structures) {
            for (const auto& conversion : structure.conversions) {
                if (conversion.kind != ASTCheckedConversionKind::Contextual) continue;
                const auto* source = caller.resolve(conversion.source_type);
                const auto* target = caller.resolve(conversion.target_type);
                const auto source_type = resolve_checked_source_type(source);
                const auto target_type = resolve_checked_source_type(target);
                if (!source_type || !target_type ||
                    source_type->type->kind != TypeKind::TYPE_STRUCT ||
                    target_type->type->kind != TypeKind::TYPE_INTERFACE) continue;
                if (!retain_interface_methods(caller, source_type->type, target_type->type))
                    return false;
            }
        }
        const auto retain_use = [&](std::uint32_t use, const Symbol* target) {
            if (!target || target->kind != SYMBOL_FUNCTION || target->compiler_host_identity ||
                (target->flags & SYMBOL_FLAG_BUILTIN)) return true;
            return retain(caller, *body, use, *target, nullptr);
        };
        return discovery.scan_body(*body, error(), caller, retain_use) && !caller.failed();
    }
    static bool bind_interface_type(const Type* pattern, const Type* actual,
            std::vector<std::pair<const Type*, const Type*>>& bindings) {
        if (pattern && pattern->kind == TypeKind::TYPE_VAR &&
            !pattern->as.var.resolved && pattern->as.var.origin) {
            const auto actual_type = resolve_checked_source_type(actual);
            if (!actual_type) return false;
            const auto* origin = pattern->as.var.origin;
            for (const auto& [variable, value] : bindings)
                if (variable == origin) return admission_type_equal(value, actual_type->type);
            bindings.emplace_back(origin, actual_type->type);
            return true;
        }
        const auto pattern_type = resolve_checked_source_type(pattern);
        const auto actual_type = resolve_checked_source_type(actual);
        if (!pattern_type || !actual_type || pattern_type->nullable != actual_type->nullable) return false;
        pattern = pattern_type->type;
        actual = actual_type->type;
        if (pattern->kind == TypeKind::TYPE_VAR) {
            const auto* origin = pattern->as.var.origin;
            if (!origin) return false;
            for (const auto& [variable, value] : bindings)
                if (variable == origin) return admission_type_equal(value, actual);
            bindings.emplace_back(origin, actual);
            return true;
        }
        const auto pattern_view = vj::TypeView(pattern);
        const auto actual_view = vj::TypeView(actual);
        const auto* pattern_array = pattern_view.as_array();
        const auto* actual_array = actual_view.as_array();
        if (pattern_array || actual_array)
            return pattern_array && actual_array && pattern_array->size == actual_array->size &&
                bind_interface_type(pattern_array->element_type, actual_array->element_type, bindings);
        const auto* pattern_struct = pattern_view.as_struct();
        const auto* actual_struct = actual_view.as_struct();
        if (pattern_struct || actual_struct) {
            if (!pattern_struct || !actual_struct ||
                !vj::semantic::type_struct_same_declaration(pattern, actual) ||
                pattern_struct->applied_arg_count != actual_struct->applied_arg_count ||
                (pattern_struct->applied_arg_count &&
                 (!pattern_struct->applied_args || !actual_struct->applied_args))) return false;
            for (size_t index = 0; index < pattern_struct->applied_arg_count; ++index)
                if (!bind_interface_type(pattern_struct->applied_args[index],
                        actual_struct->applied_args[index], bindings)) return false;
            return true;
        }
        return admission_type_equal(pattern, actual);
    }
    static const Type* interface_binding(
            const std::vector<std::pair<const Type*, const Type*>>& bindings,
            const Type* variable) {
        if (!variable || variable->kind != TypeKind::TYPE_VAR || !variable->as.var.origin) return nullptr;
        for (const auto& [key, value] : bindings)
            if (key == variable->as.var.origin) return value;
        return nullptr;
    }
    bool retain_interface_method(CheckedInstanceTypeView& caller, const Type* concrete,
                                 const TypeInterfaceMethod& method) {
        if (!concrete || concrete->kind != TypeKind::TYPE_STRUCT || !method.name ||
            !method.name_length || method.is_static ||
            (method.param_count && !method.param_types))
            return fail("interface runtime value has an unsupported method requirement");
        const auto& owner = concrete->as.structure;
        if (!owner.name || !owner.name_length) return fail("interface implementation owner has no name");
        const std::string qualified = std::string(owner.name, owner.name_length) + "::" +
            std::string(method.name, method.name_length);
        const Symbol* selected = nullptr;
        for (const auto& [_, candidate] : definitions_) {
            if (!candidate || candidate->kind != SYMBOL_FUNCTION || !candidate->name ||
                qualified != candidate->name || !candidate->type) continue;
            const auto* implementation = caller.resolve(candidate->type);
            if (!implementation || implementation->kind != TypeKind::TYPE_FUNCTION ||
                implementation->as.function.param_count != method.param_count + 1 ||
                !implementation->as.function.param_types) continue;
            std::vector<std::pair<const Type*, const Type*>> receiver_bindings;
            if (!bind_interface_type(implementation->as.function.param_types[0], concrete,
                    receiver_bindings)) continue;
            if (selected) return fail("interface implementation method is ambiguous");
            selected = candidate;
        }
        if (!selected) return fail(std::string("interface implementation method is missing: ") + qualified);
        const auto* signature = caller.resolve(selected->type);
        if (!signature || signature->kind != TypeKind::TYPE_FUNCTION)
            return fail(std::string("interface implementation signature differs: ") + qualified);
        if (signature->as.function.param_count != method.param_count + 1 ||
            (signature->as.function.param_count && !signature->as.function.param_types))
            return fail(std::string("interface implementation signature differs: ") + qualified);
        std::vector<std::pair<const Type*, const Type*>> bindings;
        if (!bind_interface_type(signature->as.function.param_types[0], concrete, bindings))
            return fail(std::string("interface implementation receiver differs: ") + qualified);
        for (size_t index = 0; index < method.param_count; ++index)
            if (!bind_interface_type(signature->as.function.param_types[index + 1],
                    caller.resolve(method.param_types[index]), bindings))
                return fail(std::string("interface implementation parameter differs: ") + qualified);
        if (!bind_interface_type(signature->as.function.return_type,
                caller.resolve(method.return_type), bindings))
            return fail(std::string("interface implementation result differs: ") + qualified);

        std::vector<const Type*> keys;
        if (!parameters(*selected, keys)) return false;
        std::vector<CheckedInstanceTypeView::Argument> arguments;
        arguments.reserve(keys.size());
        for (const auto* key : keys) {
            const auto* value = interface_binding(bindings, key);
            value = caller.resolve(value);
            if (!value) return fail(std::string("interface implementation has an unbound type parameter: ") + qualified);
            arguments.push_back({key, const_cast<Type*>(value)});
        }
        const auto identity = intern(*selected, std::move(arguments), nullptr);
        if (!identity) return false;
        if (interface_method_instance_set_.insert(*identity).second)
            interface_method_instances_.push_back(*identity);
        const auto* instance = functions[*identity]->signature;
        if (!instance || instance->kind != TypeKind::TYPE_FUNCTION ||
            instance->as.function.param_count != method.param_count + 1 ||
            !admission_type_equal(instance->as.function.param_types[0], concrete) ||
            !admission_type_equal(instance->as.function.return_type, caller.resolve(method.return_type)))
            return fail(std::string("interface implementation instance has a different signature: ") + qualified);
        for (size_t index = 0; index < method.param_count; ++index)
            if (!admission_type_equal(instance->as.function.param_types[index + 1],
                    caller.resolve(method.param_types[index])))
                return fail(std::string("interface implementation instance has a different parameter: ") + qualified);
        return true;
    }
    bool retain_interface_methods(CheckedInstanceTypeView& caller, const Type* concrete,
                                  const Type* interface_type) {
        const auto resolved = resolve_checked_source_type(interface_type);
        if (!resolved || resolved->type->kind != TypeKind::TYPE_INTERFACE) return false;
        const Type* current = resolved->type;
        for (size_t base = 0; base < current->as.interface_type.base_count; ++base)
            if (!retain_interface_methods(caller, concrete,
                    current->as.interface_type.base_interfaces[base])) return false;
        for (size_t index = 0; index < current->as.interface_type.method_count; ++index)
            if (!retain_interface_method(caller, concrete,
                    current->as.interface_type.methods[index])) return false;
        return true;
    }
    const vj::semantic::CheckedCompilationGraph* sources_;
    std::unordered_map<const Symbol*, std::uint32_t> external_storage_;
    const std::unordered_map<const Symbol*, std::uint32_t>* external_ = nullptr;
    std::shared_ptr<std::string> owned_error_;
    std::string* error_;
    Profile profile_;
    std::unordered_map<const ASTDecl*, const Symbol*> definitions_;
    std::unordered_map<const ASTFuncDecl*, const ASTDecl*> declarations_by_owner_;
    std::unordered_map<Key, uint32_t, Hash, Equal> identities_;
    std::unordered_map<const Symbol*, CheckedCallableDeclaration> declarations_;
    std::vector<std::uint32_t> interface_method_instances_;
    std::unordered_set<std::uint32_t> interface_method_instance_set_;
    const Symbol* entry_definition_ = nullptr;
    Arena* arena_ = nullptr;
    TypeContext context_{};
    size_t argument_nodes_ = 0;
    size_t summary_body_functions_ = 0;
    size_t checked_call_count_ = 0;
    double call_fact_retention_ms_ = 0.0;
    double typed_body_materialization_ms_ = 0.0;
    mutable CheckedBodyMaterializationTiming body_materialization_timing_{};
    mutable double body_summary_seal_ms_ = 0.0;
    mutable CheckedBodySealTiming body_seal_timing_{};

public:
    [[nodiscard]] bool has_complete_body_product(const ASTFuncDecl* owner) const noexcept {
        std::lock_guard guard(typed_bodies_mutex_);
        return owner && typed_bodies_.contains(owner);
    }

    [[nodiscard]] std::shared_ptr<const CheckedTypedBody>
    retained_typed_body_for(const ASTFuncDecl* owner) const {
        std::lock_guard guard(typed_bodies_mutex_);
        const auto found = typed_bodies_.find(owner);
        return found == typed_bodies_.end() ? nullptr : found->second;
    }

    [[nodiscard]] std::string body_product_diagnostic(const ASTFuncDecl* owner) const {
        return has_complete_body_product(owner) ? "complete immutable checked body" : "missing sealed checked body";
    }

    [[nodiscard]] std::shared_ptr<const CheckedTypedBody>
    typed_body_for(const ASTFuncDecl* owner, std::string& error) const {
        error.clear();
        if (!owner) {
            error = "checked typed body owner has no complete semantic body product";
            return {};
        }
        std::lock_guard guard(typed_bodies_mutex_);
        if (const auto found = typed_bodies_.find(owner); found != typed_bodies_.end())
            return found->second;
        const auto declaration_it = declarations_by_owner_.find(owner);
        const ASTDecl* declaration = declaration_it == declarations_by_owner_.end()
            ? nullptr : declaration_it->second;
        if (declaration) {
            const auto definition = definitions_.find(declaration);
            if (definition != definitions_.end() && definition->second->definition_owner &&
                definition->second->definition_owner->checked_body_store) {
                auto& bindings = package_body_bindings_[definition->second->definition_owner->checked_body_store];
                if (sources_ && !package_reference_scope_) {
                    package_reference_scope_=CheckedPackageReferenceScope::admit(*sources_,error);
                    if (!package_reference_scope_) return {};
                }
                auto body = materialize_checked_package_body(*definition->second, bindings, error, package_reference_scope_,
                    &body_materialization_timing_);
                if (!body) return {};
                typed_bodies_.emplace(owner, body);
                return body;
            }
        }
        const auto* analyzer = declaration && sources_ ? sources_->declaration_owner(declaration) : nullptr;
        if (!analyzer) {
            error = "checked typed body owner has no semantic analyzer";
            return {};
        }
        const auto summary = analyzer->checked_body_summaries.find(owner);
        if (summary == analyzer->checked_body_summaries.end() || !summary->second.execution_structure_validated) {
            error = "checked typed body owner has no complete checked summary";
            return {};
        }
        std::string typed_error;
        const auto seal_started = std::chrono::steady_clock::now();
        auto typed = CheckedTypedBody::seal(owner, summary->second, summary->second.facts(), typed_error,
            nullptr, &body_seal_timing_);
        body_summary_seal_ms_ += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - seal_started).count();
        if (!typed) {
            error = typed_error.empty() ? "checked typed body sealing failed" : std::move(typed_error);
            return {};
        }
        typed_bodies_.emplace(owner, typed);
        return typed;
    }

private:
    mutable std::unordered_map<const ASTFuncDecl*, std::shared_ptr<const CheckedTypedBody>> typed_bodies_;
    mutable std::unordered_map<const vj::semantic::SemanticBodyStore*,
        std::shared_ptr<const CheckedPackageBodyBindings>> package_body_bindings_;
    mutable std::shared_ptr<const CheckedPackageReferenceScope> package_reference_scope_;
    mutable std::mutex typed_bodies_mutex_;
};

} // namespace vj::engine::cpp
