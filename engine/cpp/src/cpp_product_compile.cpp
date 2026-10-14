#include "vj/checked_source_program.hpp"
#include "vj/module.hpp"
#include "vj/package_compilation.hpp"
#include "vj/checked_program_artifact_file.hpp"
#include "vj/cpp_product_runner.h"
#include "cpp_product_diagnostics.hpp"
#include <exception>
#include <new>
#include <algorithm>
#include <sodium.h>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <filesystem>
#include "vj/runtime/startup_trace_impl.hpp"

using vj::engine::cpp::product_detail::set_error;
using vj::engine::cpp::product_detail::StartupPhaseTimer;

namespace {
std::optional<vj::engine::cpp::CheckedPackageId> package_identity(
    std::string_view source_path, std::string& error,
    const vj::PackageTypedProduct* typed_product = nullptr) {
    vj::engine::cpp::CheckedPackageId id{};
    if (typed_product) {
        if (!typed_product->sealed()) {
            error = "checked package identity requires a sealed typed product";
            return std::nullopt;
        }
        std::copy(typed_product->identity().begin(), typed_product->identity().end(),
                  id.digest.begin());
        return id;
    }
    crypto_hash_sha256_state state{};
    crypto_hash_sha256_init(&state);
    static constexpr char prefix[] = "vj-checked-package/path/v1";
    crypto_hash_sha256_update(&state,
        reinterpret_cast<const unsigned char*>(prefix), sizeof(prefix) - 1);
    crypto_hash_sha256_update(&state,
        reinterpret_cast<const unsigned char*>(source_path.data()), source_path.size());
    crypto_hash_sha256_final(&state, id.digest.data());
    if (source_path.empty()) {
        error = "checked package publication requires a canonical source identity";
        return std::nullopt;
    }
    return id;
}

std::shared_ptr<const vj::engine::cpp::CheckedLinkedProgramMetadata> make_single_package_metadata(
    const vj::engine::cpp::CheckedSourceProgram& program, std::string_view source_path,
    std::string& error, const vj::PackageTypedProduct* typed_product = nullptr) {
    using namespace vj::engine::cpp;
    const auto package = package_identity(source_path, error, typed_product);
    if (!package) return {};
    auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    if (!metadata->add_package(*package, error)) return {};
    const auto functions = program.functions();
    const auto signatures = program.function_signature_indices();
    for (std::size_t index = 0; index < functions.size(); ++index) {
        if (!metadata->add_body(CheckedFunctionId{*package, index}, error)) return {};
    }
    for (std::size_t caller = 0; caller < functions.size(); ++caller) {
        const auto& function = functions[caller];
        for (std::size_t instruction = 0; instruction < function.instructions.size(); ++instruction) {
            const auto& operation = function.instructions[instruction];
            if (operation.opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
            if (operation.target_function >= functions.size() ||
                operation.target_function >= signatures.size() || signatures[operation.target_function] == 0) {
                error = "checked package publication found an invalid direct-call target";
                return {};
            }
            if (!metadata->add_relocation(CheckedFunctionRelocation{
                    CheckedFunctionId{*package, static_cast<std::uint64_t>(caller)},
                    CheckedFunctionId{*package, static_cast<std::uint64_t>(operation.target_function)},
                    static_cast<std::uint32_t>(instruction), signatures[operation.target_function],
                    operation.call_argument_count,
                    functions[operation.target_function].descriptor.asynchronous != 0}, error)) return {};
        }
    }
    return metadata;
}

void startup_trace_counter(void*, const char* metric, unsigned long long value) {
    vj::runtime::startup_trace_process_metric(metric, value);
}

struct PublishedDependency final {
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> program;
    std::shared_ptr<const vj::engine::cpp::CheckedLinkedProgramMetadata> metadata;
};

std::string discover_standard_dependency_artifact(const char* executable_path) {
    // An explicitly selected application owner is allowed to occupy the same
    // single external-package slot as the installed aggregate while the
    // multi-owner linker is being migrated. It is never auto-discovered and
    // remains available even when installed-package discovery is disabled.
    if (const char* application = std::getenv("VJ_APPLICATION_BYTECODE_AGGREGATE");
        application && *application) return application;
    // Focused compiler/runtime contract checks can opt out of installed
    // packages to exercise source ownership deliberately. This is a
    // diagnostic boundary, never a product or benchmark mode.
    if (const char* disabled = std::getenv("VJ_DISABLE_INSTALLED_PACKAGES");
        disabled && std::string_view(disabled) == "1") return {};
    // The standard-library aggregate is its own package producer.  It must
    // never consume a previous installed aggregate while rebuilding, or the
    // new package can acquire stale owners and nominal identities.
    if (const char* packaging = std::getenv("VJ_PACKAGE_ALL_FUNCTIONS");
        packaging && std::string_view(packaging) == "1") return {};
    const char* explicit_path = std::getenv("VJ_STDLIB_BYTECODE_AGGREGATE");
    if (explicit_path && *explicit_path) return explicit_path;
    const char* generated_path = std::getenv("VJ_BYTECODE_AGGREGATE_OUTPUT");
    if (generated_path && *generated_path) return generated_path;
    std::vector<std::filesystem::path> candidates;
    if (const char* root = std::getenv("VJ_ARTIFACT_ROOT"); root && *root) {
        const auto base = std::filesystem::path(root);
        candidates.emplace_back(base / "stdlib.vjp");
        candidates.emplace_back(base / "stdlib" / "stdlib.vjp");
    }
    if (executable_path && *executable_path) {
        const auto executable = std::filesystem::path(executable_path);
        const auto install_root = executable.parent_path().parent_path();
        candidates.emplace_back(install_root / "stdlib" / "stdlib.vjp");
        candidates.emplace_back(install_root / "stdlib.vjp");
    }
    std::error_code error;
    for (const auto& candidate : candidates)
        if (std::filesystem::is_regular_file(candidate, error) && !error)
            return candidate.lexically_normal().string();
        else error.clear();
    return {};
}

std::shared_ptr<const vj::engine::cpp::CheckedLinkedProgramMetadata> make_linked_metadata(
    const vj::engine::cpp::CheckedSourceProgram& program, std::string_view source_path,
    const PublishedDependency& dependency, std::string& error,
    const vj::PackageTypedProduct* typed_product = nullptr) {
    using namespace vj::engine::cpp;
    const auto package = package_identity(source_path, error, typed_product);
    if (!package || !dependency.metadata || dependency.program->package_sources().empty()) return {};
    auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    if (!metadata->add_package(*package, error)) return {};
    for (const auto& owner : dependency.program->package_sources())
        if (!metadata->add_package(owner.identity, error)) return {};
    const auto functions = program.functions();
    const auto signatures = program.function_signature_indices();
    // The product compiler publishes the application package first.  Record
    // that ownership explicitly; runtime publication must not infer it from
    // vector order or silently rewrite authenticated metadata.
    metadata->set_primary_package(*package, static_cast<std::uint32_t>(functions.size()));
    for (std::size_t index = 0; index < functions.size(); ++index)
        if (!metadata->add_body(CheckedFunctionId{*package, index}, error)) return {};
    for (const auto& body : dependency.metadata->bodies())
        if (!metadata->add_body(body, error)) return {};
    for (std::size_t caller = 0; caller < functions.size(); ++caller) {
        for (std::size_t instruction = 0; instruction < functions[caller].instructions.size(); ++instruction) {
            const auto& operation = functions[caller].instructions[instruction];
            if (operation.opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
            const auto target = operation.target_function;
            CheckedFunctionId target_id{};
            if (target < functions.size()) {
                if (target >= signatures.size() || signatures[target] == 0) {
                    error = "checked package publication found an invalid direct-call target"; return {};
                }
                target_id = CheckedFunctionId{*package, target};
            } else {
                if (target < CheckedExecutionInstances::external_function_base) {
                    error = "checked package publication found an invalid external direct-call target"; return {};
                }
                const auto dependency_index = target - CheckedExecutionInstances::external_function_base;
                std::size_t base = 0;
                const CheckedSourceProgram::PackageSource* target_owner = nullptr;
                std::size_t local_index = 0;
                for (const auto& owner : dependency.program->package_sources()) {
                    const auto count = owner.program ? owner.program->functions().size() : 0;
                    if (dependency_index < base + count) {
                        target_owner = &owner;
                        local_index = dependency_index - base;
                        break;
                    }
                    base += count;
                }
                if (!target_owner || !target_owner->program) {
                    error = "checked package publication found an invalid external direct-call target"; return {};
                }
                target_id = CheckedFunctionId{target_owner->identity, local_index};
            }
            const auto target_signature = target_id.package == *package
                ? signatures[target_id.symbol]
                : [&]() -> std::uint32_t {
                    for (const auto& owner : dependency.program->package_sources())
                        if (owner.identity == target_id.package && owner.program &&
                            target_id.symbol < owner.program->function_signature_indices().size())
                            return owner.program->function_signature_indices()[target_id.symbol];
                    return 0;
                }();
            const auto target_async = target_id.package == *package
                ? functions[target_id.symbol].descriptor.asynchronous != 0
                : [&]() -> bool {
                    for (const auto& owner : dependency.program->package_sources())
                        if (owner.identity == target_id.package && owner.program &&
                            target_id.symbol < owner.program->functions().size())
                            return owner.program->functions()[target_id.symbol].descriptor.asynchronous != 0;
                    return false;
                }();
            if (target_signature == 0) {
                error = "checked package publication found an invalid external function signature"; return {};
            }
            if (!metadata->add_relocation(CheckedFunctionRelocation{
                    CheckedFunctionId{*package, caller}, target_id,
                    static_cast<std::uint32_t>(instruction),
                    target_signature,
                    operation.call_argument_count,
                    target_async}, error)) return {};
        }
    }
    for (const auto& relocation : dependency.metadata->relocations())
        if (!metadata->add_relocation(relocation, error)) return {};
    return metadata;
}

std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> compile_checked_graph(
    const vj::semantic::CheckedCompilationGraph& graph, const Symbol& entry,
    const char* executable_path,
    char* error_buffer, std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event, void* startup_trace_context,
    std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {},
    const vj::PackageTypedProduct* typed_product = nullptr) {
    std::string lowering_error;
    StartupPhaseTimer lowering_phase(startup_trace_event, startup_trace_context,
        "cpp.checked-program-lowering");
    const vj::engine::cpp::CheckedSourceProgram::LoweringProfile lowering_profile{
        startup_trace_event, startup_trace_context, startup_trace_counter};
    std::optional<PublishedDependency> dependency;
    std::unordered_map<const Symbol*, std::uint32_t> external_functions;
    const auto dependency_path = discover_standard_dependency_artifact(executable_path);
    if (!dependency_path.empty()) {
        vj::engine::cpp::CheckedProgramArtifact::Digest producer{};
        if (!vj::engine::cpp::checked_artifact_producer_identity(executable_path, producer, lowering_error)) {
            set_error(error_buffer, error_buffer_size, lowering_error); return {};
        }
        auto loaded = vj::engine::cpp::read_checked_artifact_file(
            dependency_path.c_str(), producer, {}, lowering_error, nullptr, nullptr, nullptr, true);
        if (!loaded || !loaded->program || !loaded->linked_metadata ||
            loaded->program->package_sources().empty()) {
            set_error(error_buffer, error_buffer_size,
                lowering_error.empty() ? "configured dependency artifact has no package owners" : lowering_error);
            return {};
        }
        dependency = PublishedDependency{loaded->program, loaded->linked_metadata};
        std::unordered_map<std::string_view, std::uint32_t> by_qualified_name;
        std::unordered_map<std::string, std::uint32_t> by_plain_name;
        std::unordered_set<std::string> ambiguous_plain_names;
        for (std::uint32_t index = 0; index < loaded->program->function_names().size(); ++index)
        {
            const auto& name = loaded->program->function_names()[index];
            by_qualified_name.emplace(name, index);
            const auto dot = name.rfind('.');
            const auto plain = dot == std::string::npos ? name : name.substr(dot + 1);
            if (ambiguous_plain_names.contains(plain)) continue;
            const auto found = by_plain_name.find(plain);
            if (found == by_plain_name.end()) by_plain_name.emplace(plain, index);
            else { by_plain_name.erase(found); ambiguous_plain_names.insert(plain); }
        }
        const auto find_external = [&](const Symbol* symbol, std::string_view module_hint = {}) -> std::optional<std::uint32_t> {
            if (!symbol) return std::nullopt;
            const auto name = symbol->name && symbol->name[0]
                ? symbol->name : (symbol->link_name && symbol->link_name[0] ? symbol->link_name : nullptr);
            if (!name) return std::nullopt;
            if (symbol->module_path && symbol->module_path[0]) {
                const std::string qualified = std::string(symbol->module_path) + "." +
                    (symbol->link_name && symbol->link_name[0] ? symbol->link_name : name);
                if (const auto found = by_qualified_name.find(qualified); found != by_qualified_name.end())
                    return found->second;
            }
            if (!module_hint.empty()) {
                const std::string qualified = std::string(module_hint) + "::" +
                    (symbol->link_name && symbol->link_name[0] ? symbol->link_name : name);
                if (const auto found = by_qualified_name.find(qualified); found != by_qualified_name.end())
                    return found->second;
            }
            if (symbol->definition_owner && symbol->definition_owner->name &&
                symbol->definition_owner->name[0]) {
                const std::string qualified = std::string(symbol->definition_owner->name) + "::" +
                    (symbol->link_name && symbol->link_name[0] ? symbol->link_name : name);
                if (const auto found = by_qualified_name.find(qualified); found != by_qualified_name.end())
                    return found->second;
            }
            // Aggregate tables may have been published before the source
            // graph gained a module-qualified function name. Recover the
            // authenticated target by the defining std module stem and the
            // final callable component, never by an unconstrained plain name.
            std::string module_stem;
            if (symbol->definition_owner && symbol->definition_owner->resolved_path) {
                const std::filesystem::path owner_path(symbol->definition_owner->resolved_path);
                module_stem = owner_path.stem().string();
            }
            if (module_stem.empty() && symbol->module_path &&
                std::string_view(symbol->module_path).starts_with("std.")) {
                const auto module = std::string_view(symbol->module_path).substr(4);
                module_stem = std::string(module.substr(0, module.find('.')));
            }
            const std::string suffix = std::string("::") + name;
            const std::string dotted_suffix = std::string(".") + name;
            if (!module_stem.empty()) {
                for (const auto& [candidate, index] : by_qualified_name) {
                    if (candidate.find(module_stem) == std::string_view::npos) continue;
                    if (candidate.ends_with(suffix) || candidate.ends_with(dotted_suffix))
                        return index;
                }
            }
            if (const auto found = by_plain_name.find(name); found != by_plain_name.end())
                return found->second;
            return std::nullopt;
        };
        struct ExternalState final {
            const decltype(find_external)* lookup;
            std::unordered_map<const Symbol*, std::uint32_t>* symbols;
            bool standard_session;
            std::string module_qualifier;
        };
        for (const auto& node : graph.nodes()) {
            if (!node.analyzer || !node.analyzer->symbol_table) continue;
            const bool standard_session = node.analyzer->source_path &&
                (std::string_view(node.analyzer->source_path).find("/stdlib/std/") != std::string_view::npos ||
                 std::string_view(node.analyzer->source_path).starts_with("std/"));
            std::string module_qualifier;
            if (standard_session) {
                const auto path = std::filesystem::path(node.analyzer->source_path);
                module_qualifier = path.stem().string();
            }
            ExternalState external_state{&find_external, &external_functions, standard_session, module_qualifier};
            scope_foreach(node.analyzer->symbol_table->global_scope, [](Symbol* symbol, void* opaque) {
                auto* state = static_cast<ExternalState*>(opaque);
                if (!symbol || symbol->kind != SYMBOL_FUNCTION ||
                    (!(symbol->flags & SYMBOL_FLAG_IMPORTED) && !state->standard_session)) return;
                if (const auto found = (*state->lookup)(symbol, state->module_qualifier)) state->symbols->emplace(symbol, *found);
            }, &external_state);
            for (const auto& declaration : node.analyzer->declarations.entries()) {
                const auto* symbol = declaration.symbol;
                if (!symbol || symbol->kind != SYMBOL_FUNCTION) continue;
                const bool imported = (symbol->flags & SYMBOL_FLAG_IMPORTED) != 0;
                const bool standard_owner = symbol->module_path &&
                    std::string_view(symbol->module_path).starts_with("std.");
                const bool authenticated_stdlib_owner = symbol->definition_owner &&
                    ((symbol->definition_owner->resolved_path &&
                      std::string_view(symbol->definition_owner->resolved_path).find("/stdlib/std/") != std::string_view::npos) ||
                     symbol->definition_owner->semantic_interface_only);
                if (!imported && !standard_owner && !standard_session && !authenticated_stdlib_owner) continue;
                if (const auto found = find_external(symbol, module_qualifier))
                    external_functions.emplace(symbol, *found);
            }
        }
        // Imported module members are not necessarily direct entries in the
        // root scope: namespace/default imports can expose a callable only
        // through a nested module object.  The semantic checker already
        // authenticated those targets in immutable call/body facts.  Register
        // them from that fact index so executable lowering receives the same
        // package identity and never treats an external declaration as a
        // local source definition.
        const auto register_fact_target = [&](const Symbol* symbol) {
            if (!symbol || symbol->kind != SYMBOL_FUNCTION || symbol->compiler_host_identity ||
                !symbol->definition_owner || !symbol->definition_owner->semantic_interface_only)
                return;
            if (const auto found = find_external(symbol))
                external_functions.emplace(symbol, *found);
        };
        for (const auto& node : graph.nodes()) {
            if (!node.analyzer) continue;
            for (const auto& fact : node.analyzer->checked_call_facts)
                register_fact_target(fact.target);
            for (const auto& fact : node.analyzer->checked_body_facts)
                register_fact_target(fact.call_target);
            for (const auto& [owner, summary] : node.analyzer->checked_body_summaries) {
                (void)owner;
                for (const auto& structure : summary.expression_structures)
                    register_fact_target(structure.call_target);
            }
        }
        // Installed aggregate owners intentionally have no source analyzer in
        // the checked graph. Their imported bindings still carry the
        // authenticated definition owner and must be registered as external
        // call targets from the root symbol table.
        if (graph.nodes().front().analyzer && graph.nodes().front().analyzer->symbol_table) {
            ExternalState external_state{&find_external, &external_functions, false, {}};
            scope_foreach(graph.nodes().front().analyzer->symbol_table->global_scope,
                [](Symbol* symbol, void* opaque) {
                    auto* state = static_cast<ExternalState*>(opaque);
                    if (!symbol || symbol->kind != SYMBOL_FUNCTION ||
                        !symbol->definition_owner ||
                        !symbol->definition_owner->semantic_interface_only ||
                    (symbol->definition_owner->semantic_pack_ownership !=
                         VJSemanticPackOwnership::INSTALLED_AGGREGATE &&
                     symbol->definition_owner->semantic_pack_ownership !=
                         VJSemanticPackOwnership::MODULE_BYTECODE_ARTIFACT)) return;
                    if (const auto found = (*state->lookup)(symbol))
                        state->symbols->emplace(symbol, *found);
                }, &external_state);
        }
        for (const auto& node : graph.nodes()) {
            const auto* owner = node.definition_owner;
            if (!node.external_executable_owner || !owner || !owner->semantic_symbol_table)
                continue;
            ExternalState external_state{&find_external, &external_functions, false, {}};
            auto* table = static_cast<SymbolTable*>(owner->semantic_symbol_table);
            scope_foreach(table->global_scope,
                [](Symbol* symbol, void* opaque) {
                    auto* state = static_cast<ExternalState*>(opaque);
                    if (!symbol || symbol->kind != SYMBOL_FUNCTION) return;
                    if (const auto found = (*state->lookup)(symbol))
                        state->symbols->emplace(symbol, *found);
                }, &external_state);
        }
    }
    auto checked_program = vj::engine::cpp::CheckedSourceProgram::lower_admitted_graph(
        graph, entry, lowering_error, &lowering_profile,
        external_functions.empty() ? nullptr : &external_functions, graph_owner);
    lowering_phase.finish();
    if (!checked_program) {
        set_error(error_buffer, error_buffer_size,
            lowering_error.empty() ? "checked program lowering failed without a diagnostic"
                                   : lowering_error);
        return {};
    }
    StartupPhaseTimer program_admission_phase(startup_trace_event, startup_trace_context,
        "cpp.checked-program-admission");
    // Source-cold publication establishes one valid baseline program in the
    // final linked closure.  The application owner is not published as an
    // intermediate package: its raw checked tables enter the same transaction
    // as the authenticated dependency owner, and the linked table is admitted
    // exactly once.  This removes the old app-unit admission/republication
    // cycle from the startup path.
    std::shared_ptr<vj::engine::cpp::CheckedSourceProgram> source_app;
    if (dependency)
    {
        source_app = std::make_shared<vj::engine::cpp::CheckedSourceProgram>(std::move(*checked_program));
        if (!source_app->prepare_admission_certificate(lowering_error)) {
            set_error(error_buffer, error_buffer_size, lowering_error);
            return {};
        }
    }
    std::shared_ptr<const vj::engine::cpp::CheckedLinkedProgramMetadata> linked_metadata;
    {
        StartupPhaseTimer metadata_phase(startup_trace_event, startup_trace_context,
            "cpp.checked-program-admission.metadata");
        linked_metadata = dependency
        ? make_linked_metadata(*source_app,
            graph.nodes().empty() || !graph.nodes().front().analyzer ||
            !graph.nodes().front().analyzer->source_path
                ? std::string_view{} : std::string_view(graph.nodes().front().analyzer->source_path),
            *dependency, lowering_error, typed_product)
        : make_single_package_metadata(*checked_program,
        graph.nodes().empty() || !graph.nodes().front().analyzer ||
        !graph.nodes().front().analyzer->source_path
            ? std::string_view{} : std::string_view(graph.nodes().front().analyzer->source_path),
        lowering_error, typed_product);
    }
    if (!linked_metadata) {
        set_error(error_buffer, error_buffer_size,
            lowering_error.empty() ? "checked package identity publication failed" : lowering_error);
        return {};
    }
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> published;
    {
        StartupPhaseTimer publication_phase(startup_trace_event, startup_trace_context,
            "cpp.checked-program-admission.publication");
    if (dependency) {
        const auto app_package = package_identity(
            graph.nodes().empty() || !graph.nodes().front().analyzer || !graph.nodes().front().analyzer->source_path
                ? std::string_view{} : std::string_view(graph.nodes().front().analyzer->source_path),
            lowering_error, typed_product);
        if (!app_package) { set_error(error_buffer, error_buffer_size, lowering_error); return {}; }
        std::vector<vj::engine::cpp::CheckedProgramTablesLinker::PackageInput> packages;
        packages.push_back({*app_package, &source_app->owned_tables(),
            &source_app->admitted_function_storage(), &source_app->admitted_types()});
        // Retain package owners through linked publication. Flattened tables
        // authenticate identity and relocation, while deferred lowering still
        // resolves to each package's immutable source generation.
        using PackageSource = vj::engine::cpp::CheckedSourceProgram::PackageSource;
        std::vector<PackageSource> package_sources;
        package_sources.push_back(PackageSource{*app_package, app_package->digest, source_app});
        for (const auto& owner : dependency->program->package_sources()) {
            if (!owner.program) {
                set_error(error_buffer, error_buffer_size,
                    "configured dependency artifact has an unauthenticated package owner");
                return {};
            }
            packages.push_back({owner.identity, &owner.program->owned_tables(),
                &owner.program->admitted_function_storage(), &owner.program->admitted_types()});
            package_sources.push_back(owner);
        }
        published = vj::engine::cpp::CheckedSourceProgram::publish_linked_packages(
            std::span<const vj::engine::cpp::CheckedProgramTablesLinker::PackageInput>(packages),
            *linked_metadata, lowering_error, &lowering_profile,
            vj::engine::cpp::CheckedSourceProgram::PublicationTier::Baseline,
            std::make_shared<const std::vector<PackageSource>>(std::move(package_sources)));
    } else {
        published = std::move(*checked_program).publish(
        lowering_error, &lowering_profile,
        vj::engine::cpp::CheckedSourceProgram::PublicationTier::Baseline,
        std::move(linked_metadata));
    }
    }
    if (!published) {
        set_error(error_buffer, error_buffer_size,
            lowering_error.empty() ? "checked program publication failed without a diagnostic"
                                   : lowering_error);
        return {};
    }
    if (!published->product_entry_admitted()) {
        set_error(error_buffer, error_buffer_size, "C++ product entry requires closure state or parameters");
        return {};
    }
    program_admission_phase.finish();
    if (error_buffer && error_buffer_size) error_buffer[0] = '\0';
    return published;

}
} // namespace

std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> vj_cpp_product_compile(
    const SemanticAnalyzer* analyzer,
    const char* entry_name,
    const char* executable_path,
    char* error_buffer,
    std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event,
    void* startup_trace_context,
    std::shared_ptr<const void> source_generation) try {
    // A source package has one semantic owner transaction.  Product lowering
    // is the only path that can publish deferred executable bodies, so reject
    // an analyzer whose package typed product has not been sealed.  Checking
    // only body summaries here would allow a future caller to construct a
    // locally complete body graph while bypassing package-wide ownership,
    // import identity, and rollback guarantees.
    if (analyzer && analyzer->package_session) {
        const auto* typed_product = analyzer->package_session->typed_product();
        if (!typed_product || !typed_product->sealed()) {
            set_error(error_buffer, error_buffer_size,
                "C++ product lowering requires a sealed package typed product");
            return {};
        }
    }
    const auto* entry = analyzer && entry_name
        ? symbol_table_lookup(analyzer->symbol_table, entry_name) : nullptr;
    if (entry == nullptr) {
        set_error(error_buffer, error_buffer_size, "C++ execution entry function was not found");
        return {};
    }

    std::string lowering_error;
    StartupPhaseTimer graph_phase(startup_trace_event, startup_trace_context,
        "cpp.checked-graph-admission");
    auto admitted_graph = vj::semantic::CheckedCompilationGraph::admit(*analyzer, lowering_error);
    graph_phase.finish();
    if (!admitted_graph) {
        set_error(error_buffer, error_buffer_size, lowering_error);
        return {};
    }
    auto graph_owner = std::make_shared<vj::semantic::CheckedCompilationGraph>(std::move(*admitted_graph));
    const auto* typed_product = analyzer && analyzer->package_session
        ? analyzer->package_session->typed_product() : nullptr;
    auto result = compile_checked_graph(*graph_owner, *entry, executable_path, error_buffer, error_buffer_size,
        startup_trace_event, startup_trace_context, graph_owner, typed_product);
    if (result) {
        result->attach_compilation_graph(graph_owner);
        if (source_generation) result->attach_source_generation(std::move(source_generation));
    }
    return result;
} catch (const std::bad_alloc&) {
    set_error(error_buffer, error_buffer_size, "C++ compilation publication allocation failed");
    return {};
} catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what());
    return {};
} catch (...) {
    set_error(error_buffer, error_buffer_size, "unexpected C++ compilation publication exception");
    return {};
}
