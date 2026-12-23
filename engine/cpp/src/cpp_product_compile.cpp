#include "vj/checked_expression_cfg.hpp"
#include "vj/checked_source_program.hpp"
#include "vj/checked_source_construction.hpp"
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
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <filesystem>
#include <cstdlib>
#include "vj/runtime/startup_trace_impl.hpp"

using vj::engine::cpp::product_detail::set_error;
using vj::engine::cpp::product_detail::StartupPhaseTimer;

namespace {
std::optional<vj::engine::cpp::CheckedPackageId> package_identity(
    std::string_view source_path, std::string& error,
    const vj::PackageTypedProduct* typed_product = nullptr) {
    if (!typed_product || !typed_product->sealed() || typed_product->packages().empty()) {
        error = "checked publication requires a sealed manifest-owned typed closure";
        return std::nullopt;
    }
    const auto modules = typed_product->modules();
    const auto entry = std::find_if(modules.begin(), modules.end(), [&](const auto& module) {
        return !module.external && module.canonical_path == source_path;
    });
    if (entry == modules.end() || entry->package_index >= typed_product->packages().size()) {
        error = "checked publication entry has no semantic package membership";
        return std::nullopt;
    }
    vj::engine::cpp::CheckedPackageId id{};
    id.digest = typed_product->packages()[entry->package_index].identity;
    return id;
}

void startup_trace_counter(void*, const char* metric, unsigned long long value) {
    vj::runtime::startup_trace_process_metric(metric, value);
}

struct PublishedDependency final {
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> program;
    std::shared_ptr<const vj::engine::cpp::CheckedLinkedProgramMetadata> metadata;
    std::shared_ptr<const vj::engine::cpp::CheckedLinkedProgram> closure;
    std::array<std::uint8_t,32> storage_generation;
};

std::string discover_standard_dependency_artifact(const char* executable_path) {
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

// Provider paths are capabilities established by semantic graph admission.
// Discovery bootstraps sessions with no executable graph owner; it cannot
// override an explicitly authenticated application or dependency provider.
std::optional<PublishedDependency> load_graph_dependencies(
    const vj::semantic::CheckedCompilationGraph& graph,
    const char* executable_path, std::string& error,
    VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr) {
    using namespace vj::engine::cpp;
    StartupPhaseTimer discovery_phase(trace, trace_context,
        "cpp.lowering.dependencies.discover-provider");
    struct ProviderPath final {
        std::string path;
        std::optional<vj::checked_artifact_format::FileFingerprint> fingerprint;
    };
    std::vector<ProviderPath> paths;
    for (const auto& node : graph.nodes()) {
        if (!node.external_executable_owner) continue;
        const auto* owner = node.definition_owner;
        if (!module_is_authenticated_executable_owner(owner)) {
            error = "checked graph executable provider has no authenticated owner"; return {};
        }
        if (owner->semantic_pack_owner_fingerprint.size < 88) {
            error = "checked graph executable provider has no admitted file identity"; return {};
        }
        paths.push_back({owner->semantic_pack_owner_path, owner->semantic_pack_owner_fingerprint});
    }
    const bool has_standard_import = std::any_of(graph.nodes().begin(), graph.nodes().end(),
        [](const auto& node) {
            return std::any_of(node.imports.begin(), node.imports.end(), [](const auto& edge) {
                if (!edge.declaration) return false;
                std::size_t length = 0;
                const auto* spelling = semantic_static_module_specifier(*edge.declaration, length);
                // These are admitted static edges in the reserved standard
                // namespace, never module display names or file basenames.
                return spelling && std::string_view(spelling, length).starts_with("std.");
            });
        });
    if (paths.empty() && has_standard_import) {
        auto discovered = discover_standard_dependency_artifact(executable_path);
        if (!discovered.empty()) paths.push_back({std::move(discovered), std::nullopt});
    }
    if (paths.empty()) return {};
    for (auto& path : paths) {
        std::error_code filesystem_error;
        const auto canonical = std::filesystem::canonical(path.path, filesystem_error);
        if (filesystem_error) {
            error = "cannot resolve checked graph executable provider: " + path.path; return {};
        }
        path.path = canonical.string();
    }
    std::sort(paths.begin(), paths.end(), [](const auto& a, const auto& b) { return a.path < b.path; });
    for (std::size_t index = 1; index < paths.size(); ++index)
        if (paths[index - 1].path == paths[index].path &&
            paths[index - 1].fingerprint != paths[index].fingerprint) {
            error = "checked graph executable provider has conflicting admitted file identities"; return {};
        }
    paths.erase(std::unique(paths.begin(), paths.end(),
        [](const auto& a, const auto& b) { return a.path == b.path; }), paths.end());
    discovery_phase.finish();
    StartupPhaseTimer producer_phase(trace, trace_context,
        "cpp.lowering.dependencies.producer-identity");
    CheckedProgramArtifact::Digest producer{};
    if (!checked_artifact_producer_identity(executable_path, producer, error)) return {};
    producer_phase.finish();
    std::vector<CheckedStorageUnit::Owner> units;
    std::map<std::pair<std::array<std::uint8_t,32>,std::string>,
        CheckedSourceProgram::StorageTypePathRelocation> retained_type_paths;
    std::optional<CheckedPackageId> primary;
    std::optional<CheckedSourceProgram::ExecutionOrder> execution_order;
    std::vector<CheckedModuleInitialization> graph_rows;
    std::optional<CheckedModuleOwner> initialization_root;
    crypto_hash_sha256_state hash{}; crypto_hash_sha256_init(&hash);
    constexpr char domain[] = "VJ complete graph provider composition v1";
    crypto_hash_sha256_update(&hash, reinterpret_cast<const unsigned char*>(domain), sizeof(domain));
    for (const auto& path : paths) {
        StartupPhaseTimer read_phase(trace, trace_context,
            "cpp.lowering.dependencies.read-artifact");
        // Preserve the caller's bounded startup trace through dependency
        // decoding. Suppressing it here collapses catalog decode, complete
        // unit linking, table verification, and execution-table decoding into
        // one opaque read-artifact duration, preventing source-cold cost
        // attribution at the artifact reader's owning boundary.
        auto loaded = read_checked_artifact_file(path.path.c_str(), producer, {}, error, trace, trace_context, nullptr,
            path.fingerprint ? &*path.fingerprint : nullptr);
        if (!loaded || !loaded->program || !loaded->linked_metadata || !loaded->program->storage_unit_catalog()) {
            if (error.empty()) error = "checked graph executable provider has no canonical construction units";
            return {};
        }
        const auto& bodies=loaded->linked_metadata->body_order();
        const auto entry=loaded->program->entry_function();
        if (entry>=bodies.size()) {error="checked provider has no logical program entry";return {};}
        if (paths.size()==1 && loaded->component && loaded->component->linked_program()) {
            crypto_hash_sha256_update(&hash, loaded->storage_generation.data(), loaded->storage_generation.size());
            read_phase.finish();
            CheckedProgramArtifact::Digest generation{};
            crypto_hash_sha256_final(&hash, generation.data());
            return PublishedDependency{loaded->program, loaded->linked_metadata,
                loaded->component->linked_program(), generation};
        }
        if (!primary) {
            primary=loaded->linked_metadata->primary_package();
            execution_order=CheckedSourceProgram::ExecutionOrder{bodies[entry],{}};
        }
        const auto& binding=loaded->program->module_initialization();
        if (!binding) {error="ordinary checked provider has no admitted module graph";return {};}
        if (!initialization_root) initialization_root=binding->root();
        const auto& catalog = *loaded->program->storage_unit_catalog();
        if (const auto& rows = loaded->program->storage_type_path_relocations()) {
            for (const auto& row : *rows) {
                const auto key = std::make_pair(row.unit.digest, row.source_path);
                const auto [existing, inserted] = retained_type_paths.emplace(key, row);
                if (!inserted && (existing->second.installed_path != row.installed_path ||
                    existing->second.target_owner != row.target_owner)) {
                    error = "checked provider units have conflicting path relocations";
                    return {};
                }
            }
        }
        const auto& modules = binding->graph().modules();
        graph_rows.insert(graph_rows.end(), modules.begin(), modules.end());
        units.insert(units.end(), catalog.begin(), catalog.end());
        crypto_hash_sha256_update(&hash, loaded->storage_generation.data(), loaded->storage_generation.size());
        read_phase.finish();
    }
    StartupPhaseTimer compose_phase(trace, trace_context,
        "cpp.lowering.dependencies.compose-metadata");
    CheckedLinkedProgramMetadata graph_metadata;
    std::vector<CheckedInitializerOwner> initializer_authority;
    std::map<std::array<std::uint8_t,32>,CheckedStorageUnit::Owner> unique_units;
    for (const auto& unit:units) {
        const auto [found,inserted]=unique_units.emplace(unit->identity().digest,unit);
        if (!inserted) {
            if (!found->second->same_generation(*unit)) {error="provider units have conflicting generations";return {};}
            continue;
        }
        if (!unit->module_owner()) {error="provider unit has no module witness";return {};}
        for (const auto& id:unit->identities()) {
            if (!graph_metadata.contains_package(id.package) && !graph_metadata.add_package(id.package,error)) return {};
            if (!graph_metadata.add_body(id,error)) return {};
        }
        for (const auto row:unit->tables().initializers_) {
            if (row>=unit->identities().size()) {error="provider initializer has no exact unit owner";return {};}
            initializer_authority.push_back({unit->identities()[row],*unit->module_owner()});
        }
    }
    for (const auto& row:graph_rows) {
        if (!graph_metadata.contains_package(row.owner.package) && !graph_metadata.add_package(row.owner.package,error)) return {};
        if (!graph_metadata.add_module_owner(row.owner,error)) return {};
    }
    auto admitted_graph=CheckedModuleInitializationGraph::admit(graph_rows,initializer_authority,graph_metadata,error);
    if (!admitted_graph) return {};
    auto schedule=admitted_graph->schedule(*initialization_root,error);
    if (!schedule) return {};
    execution_order->initializers.assign(std::make_move_iterator(schedule->begin()),
        std::make_move_iterator(schedule->end()));
    compose_phase.finish();
    StartupPhaseTimer link_phase(trace, trace_context,
        "cpp.lowering.dependencies.link-storage");
    CheckedSourceProgram::StorageTypePathRelocations path_rows;
    path_rows.reserve(retained_type_paths.size());
    for (auto& [key, row] : retained_type_paths) path_rows.push_back(std::move(row));
    auto program = CheckedStorageUnit::link(units,error,primary,&*execution_order,&*admitted_graph,
        &*initialization_root,trace,trace_context,{},path_rows.empty()?nullptr:&path_rows);
    if (!program) return {};
    link_phase.finish();
    StartupPhaseTimer freeze_phase(trace, trace_context,
        "cpp.lowering.dependencies.freeze-component");
    auto component = CheckedComponentProgram::freeze(program, 16 * 1024 * 1024, error);
    if (!component) return {};
    freeze_phase.finish();
    // This digest identifies the composed compiler placement only. Equal-unit
    // ownership is established by the common linker, never by this digest.
    CheckedProgramArtifact::Digest generation{}; crypto_hash_sha256_final(&hash, generation.data());
    return PublishedDependency{program, program->linked_metadata(), component->linked_program(), generation};
}

std::shared_ptr<const vj::engine::cpp::CheckedLinkedProgramMetadata> make_storage_metadata(
    std::span<const std::shared_ptr<vj::engine::cpp::CheckedSourceProgram>> sources,
    const vj::engine::cpp::CheckedPackageId& primary,
    const PublishedDependency* dependency, std::string& error, bool complete = true) {
    using namespace vj::engine::cpp;
    auto metadata=std::make_shared<CheckedLinkedProgramMetadata>();
    struct Shape {std::uint32_t signature;bool asynchronous;};
    std::unordered_map<CheckedFunctionId,Shape,CheckedFunctionIdHash> shapes;
    const auto append=[&](const CheckedSourceProgram& source,
                          std::span<const CheckedFunctionId> ids) {
        if (ids.size()!=source.functions().size()) {error="source storage lacks exact body identities";return false;}
        for (std::size_t i=0;i<ids.size();++i) {
            const auto& id=ids[i];
            if (!metadata->contains_package(id.package) && !metadata->add_package(id.package,error)) return false;
            if (!metadata->add_body(id,error) ||
                !shapes.emplace(id,Shape{source.function_signature_indices()[i],
                    source.functions()[i].descriptor.asynchronous!=0}).second) return false;
        }
        return true;
    };
    for (const auto& source:sources) {
        const auto ids=source->semantic_function_identities();
        if (!append(*source,ids)) return {};
        if (!source->module_owner() || !metadata->add_module_owner(*source->module_owner(),error)) {
            if (error.empty()) error="ordinary source storage has no sealed module owner";
            return {};
        }
        for (const auto& item:source->semantic_function_exports()) if (!metadata->merge_export(item,error)) return {};
    }
    if (dependency) {
        if (!append(*dependency->program,dependency->metadata->body_order())) return {};
        for (const auto& package:dependency->metadata->packages())
            if (!metadata->contains_package(package) && !metadata->add_package(package,error)) return {};
        for (const auto& owner:dependency->metadata->module_owners())
            if (!metadata->add_module_owner(owner,error)) return {};
        for (const auto& item:dependency->metadata->exports()) if (!metadata->merge_export(item,error)) return {};
    }
    metadata->set_primary_package(primary,static_cast<std::uint32_t>(std::count_if(
        metadata->body_order().begin(),metadata->body_order().end(),[&](const auto& id){return id.package==primary;})));
    for (const auto& source:sources) {
        const auto ids=source->semantic_function_identities();const auto functions=source->functions();
        for (std::uint32_t caller=0;caller<functions.size();++caller)
            for (std::uint32_t index=0;index<functions[caller].instructions.size();++index) {
                const auto& op=functions[caller].instructions[index];
                if (op.opcode!=VJ_CPP_OPCODE_CALL_DIRECT && op.opcode!=VJ_CPP_OPCODE_FUNCTION_ID) continue;
                const auto target=op.target_function<ids.size()?std::optional{ids[op.target_function]}
                    :source->external_function_identity(op.target_function);
                // A local layout retains its symbolic external targets; complete
                // closure metadata authenticates those target signatures below.
                if (!target) {error="source storage reference lacks its exact logical owner";return {};}
                const auto shape=shapes.find(*target);
                if (shape==shapes.end()) {
                    if (!complete) continue;
                    error="source closure reference has no admitted target";return {};
                }
                if (!metadata->add_relocation({ids[caller],*target,index,shape->second.signature,
                    op.call_argument_count,shape->second.asynchronous,
                    op.opcode==VJ_CPP_OPCODE_FUNCTION_ID?CheckedFunctionReferenceKind::FunctionValue:
                        CheckedFunctionReferenceKind::DirectCall},error)) return {};
            }
    }
    if (dependency) for (const auto& r:dependency->metadata->relocations())
        if (!metadata->add_relocation(r,error)) return {};
    return metadata;
}

bool trace_construction_function(const vj::PackageTypedProduct& product,
    const vj::engine::cpp::CheckedSourceProgram::SourceFunctionOrigin& origin,
    const vj::engine::cpp::CheckedFunctionId& id, std::size_t index,
    VjCppStartupTraceEventFn trace, void* context, std::string& error) {
    if (!trace) return true;
    const auto* record=product.declaration(origin.declaration);
    if (!record || record->module_index>=product.modules().size() ||
        record->package_index>=product.packages().size() ||
        id.package.digest!=product.packages()[record->package_index].identity) {
        error="semantic function trace lacks admitted declaration provenance";return false;
    }
    const auto& package=product.packages()[record->package_index];
    const auto owner=std::string("cpp.semantic-function.owner.")+std::to_string(index)+"."+
        package.identity_hex+"."+std::to_string(id.symbol)+"."+std::to_string(static_cast<unsigned>(origin.kind));
    trace(context,owner.c_str(),0);
    const auto& declaration=*origin.declaration;
    std::string_view name;
    if (declaration.type==ASTDeclType::DECL_FUNCTION)
        name={declaration.as.func.name,declaration.as.func.name_length};
    else if (declaration.type==ASTDeclType::DECL_VARIABLE)
        name={declaration.as.var.name,declaration.as.var.name_length};
    const auto encode=[](std::string_view bytes) {
        constexpr char hex[]="0123456789abcdef";
        std::string result;result.reserve(bytes.size()*2);
        for (const unsigned char byte:bytes) {result+=hex[byte>>4];result+=hex[byte&15];}
        return result;
    };
    const auto provenance=std::string("cpp.semantic-function.declaration.")+std::to_string(index)+"."+
        encode(product.modules()[record->module_index].canonical_path)+"."+
        std::to_string(declaration.location.offset)+"."+encode(name);
    trace(context,provenance.c_str(),0);return true;
}

bool bind_source_semantic_functions(
    vj::engine::cpp::CheckedSourceProgram& program,
    const vj::semantic::CheckedCompilationGraph& graph,
    const vj::PackageTypedProduct* product, std::string& error,
    VjCppStartupTraceEventFn trace, void* trace_context, std::size_t trace_offset) {
    using namespace vj::engine::cpp;
    if (!product || !product->sealed() || product->packages().empty()) {
        error = "source function publication requires its sealed semantic package catalog"; return false;
    }
    const auto modules = product->modules();
    const auto origins = program.source_function_origins();
    if (origins.size() != program.functions().size()) {
        error = "source function publication has an incomplete declaration provenance table"; return false;
    }
    CheckedFunctionConstruction construction(program.checked_types());
    std::vector<CheckedFunctionConstruction::Digest> construction_keys;
    construction_keys.reserve(origins.size());
    std::vector<CheckedFunctionId> identities;
    identities.reserve(origins.size());
    std::vector<std::string> source_paths;
    source_paths.reserve(origins.size());
    for (const auto& origin : origins) {
        const auto* declaration = product->declaration(origin.declaration);
        if (!declaration || !checked_construction_declaration(graph,*product,*declaration,error)) return false;
        if (declaration->module_index >= modules.size()) {
            error = "source function publication has an invalid module provenance"; return false;
        }
        const auto package_index = declaration->package_index;
        CheckedPackageId package{};
        package.digest = product->packages()[package_index].identity;
        const CheckedFunctionConstruction::Digest* parent=nullptr;
        if (origin.parent_instance!=UINT32_MAX) {
            if (origin.kind!=CheckedSourceProgram::SourceFunctionOrigin::Kind::Lambda ||
                origin.parent_instance>=construction_keys.size() ||
                origins[origin.parent_instance].kind!=CheckedSourceProgram::SourceFunctionOrigin::Kind::Instance ||
                origins[origin.parent_instance].declaration!=origin.declaration) {
                error="source lambda construction has no exact enclosing instance";return false;
            }
            parent=&construction_keys[origin.parent_instance];
        }
        const auto key=construction.function_key(origin,declaration->identity,parent,error);
        if (!key) return false;
        CheckedFunctionId id{package,0};
        for (std::size_t byte=0;byte<8;++byte) id.symbol|=std::uint64_t((*key)[byte])<<(byte*8);
        identities.push_back(id);construction_keys.push_back(*key);
        source_paths.push_back(modules[declaration->module_index].canonical_path);
    }
    std::vector<CheckedFunctionExport> exports;
    std::unordered_map<std::size_t, std::string> module_contexts;
    for (std::size_t index = 0; index < origins.size(); ++index) {
        const auto& origin = origins[index];
        const auto* symbol = origin.definition;
        if (origin.kind != CheckedSourceProgram::SourceFunctionOrigin::Kind::Instance || !symbol ||
            origin.declaration->type != ASTDeclType::DECL_FUNCTION ||
            (origin.parameterized || origin.declaration->as.func.type_param_count)) continue;
        const auto module_index = product->declaration(origin.declaration)->module_index;
        const auto& module = modules[module_index];
        auto [source, inserted] = module_contexts.try_emplace(module_index);
        if (inserted) source->second=module.checked_context_identity;
        const char* name = symbol->link_name && symbol->link_name[0] ? symbol->link_name : symbol->name;
        if (!name || !*name) { error = "dependency export declaration has no link name"; return false; }
        exports.push_back({source->second, name, symbol->overload_index, identities[index]});
    }
    if (!program.bind_semantic_function_identities(
            std::move(identities), error, std::move(exports), std::move(source_paths))) return false;
    CheckedProgramTables::CandidateVector<CheckedGlobalBinding> globals;
    globals.reserve(program.source_global_origins().size());
    const auto& existing_globals=program.owned_tables().global_bindings_;
    const Symbol* previous_global = nullptr;
    std::size_t operand_index = 0;
    for (const auto* origin : program.source_global_origins()) {
        if (origin == previous_global) {
            ++operand_index;
        } else {
            previous_global = origin;
            operand_index = 0;
        }
        const auto* declaration = origin ? product->declaration(origin->declaration) : nullptr;
        if (!origin || !origin->declaration || !declaration ||
            origin->declaration->type != ASTDeclType::DECL_VARIABLE ||
            origin->declaration->as.var.checked_binding != origin) {
            error = "source global declaration has no exact sealed package owner"; return false;
        }
        const auto& module = modules[declaration->module_index];
        crypto_hash_sha256_state hash{};
        crypto_hash_sha256_init(&hash);
        constexpr std::string_view domain = "vj-checked-global-declaration/v2";
        crypto_hash_sha256_update(&hash, reinterpret_cast<const unsigned char*>(domain.data()), domain.size());
        crypto_hash_sha256_update(&hash, declaration->identity.data(), declaration->identity.size());
        std::array<unsigned char, 32> digest{};
        crypto_hash_sha256_final(&hash, digest.data());
        CheckedGlobalId id{};
        id.package.digest = product->packages()[module.package_index].identity;
        for (std::size_t byte = 0; byte < 8; ++byte) id.symbol |= std::uint64_t(digest[byte]) << (byte * 8);
        id.symbol += operand_index;
        globals.push_back({id,existing_globals.empty()?CheckedGlobalRole::Definition:existing_globals[globals.size()].role});
    }
    if (!existing_globals.empty()) {
        if (existing_globals!=globals) {error="source construction global identities differ from sealed declarations";return false;}
    } else if (!program.bind_semantic_global_identities(std::move(globals),error)) return false;
    if (trace) {
        const auto bound=program.semantic_function_identities();
        for (std::size_t i=0;i<origins.size();++i)
            if (!trace_construction_function(*product,origins[i],bound[i],trace_offset+i,trace,trace_context,error))
                return false;
    }
    return true;
}

std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> compile_checked_graph(
    const vj::semantic::CheckedCompilationGraph& graph, const Symbol& entry,
    const char* executable_path,
    char* error_buffer, std::size_t error_buffer_size,
    VjCppStartupTraceEventFn startup_trace_event, void* startup_trace_context,
    std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {},
    const vj::PackageTypedProduct* typed_product = nullptr,
    std::shared_ptr<const void> source_generation = {}) {
    if (!typed_product || !typed_product->sealed()) {
        set_error(error_buffer,error_buffer_size,"executable lowering requires sealed declaration construction authority");
        return {};
    }
    if (startup_trace_event) {
        startup_trace_counter(startup_trace_context, "cpp.semantic-package.count", typed_product->packages().size());
        const auto encode_location = [](std::string_view bytes) {
            constexpr char alphabet[] = "0123456789abcdef";
            std::string result;
            result.reserve(bytes.size() * 2);
            for (unsigned char byte : bytes) { result += alphabet[byte >> 4]; result += alphabet[byte & 15]; }
            return result;
        };
        startup_trace_counter(startup_trace_context,"cpp.semantic-declaration.count",typed_product->declarations().size());
        std::size_t declaration_index=0;
        for (const auto& declaration : typed_product->declarations()) {
            const auto& module=typed_product->modules()[declaration.module_index];
            const auto& package=typed_product->packages()[declaration.package_index];
            constexpr char alphabet[]="0123456789abcdef";
            std::string key;key.reserve(64);
            for(const auto byte:declaration.identity) {key+=alphabet[byte>>4];key+=alphabet[byte&15];}
            const auto label=std::string("cpp.semantic-declaration.owner.")+std::to_string(declaration_index)+"."+
                package.identity_hex+"."+key+"."+std::to_string(static_cast<unsigned>(declaration.declaration->type))+"."+
                std::to_string(declaration.declaration->location.offset)+"."+
                (declaration.enclosing?std::to_string(declaration.enclosing->location.offset):"none");
            startup_trace_event(startup_trace_context,label.c_str(),0);
            const auto source=std::string("cpp.semantic-declaration.source.")+std::to_string(declaration_index)+"."+
                encode_location(module.canonical_path);
            startup_trace_event(startup_trace_context,source.c_str(),0);++declaration_index;
        }
        for (const auto& package : typed_product->packages()) {
            const auto location = std::string("cpp.semantic-package.location.") + package.identity_hex + "." + encode_location(package.canonical_location);
            startup_trace_event(startup_trace_context, location.c_str(), 0);
            for (const auto index : package.modules) {
                const auto member = std::string("cpp.semantic-package.member.") + package.identity_hex + "." + encode_location(typed_product->modules()[index].canonical_path);
                startup_trace_event(startup_trace_context, member.c_str(), 0);
            }
            const auto label = std::string("cpp.semantic-package.identity.") + package.identity_hex;
            startup_trace_event(startup_trace_context, label.c_str(), 0);
            const auto member_label = std::string("cpp.semantic-package.members.") + package.identity_hex;
            startup_trace_counter(startup_trace_context, member_label.c_str(), package.modules.size());
        }
        const auto label = std::string("cpp.checked-input-closure.identity.") + std::string(typed_product->identity_hex());
        startup_trace_event(startup_trace_context, label.c_str(), 0);
    }
    std::string lowering_error;
    StartupPhaseTimer lowering_phase(startup_trace_event, startup_trace_context,
        "cpp.checked-program-lowering");
    const vj::engine::cpp::CheckedSourceProgram::LoweringProfile lowering_profile{
        startup_trace_event, startup_trace_context, startup_trace_counter};
    StartupPhaseTimer dependency_phase(startup_trace_event, startup_trace_context,
        "cpp.lowering.dependencies");
    auto dependency = load_graph_dependencies(graph, executable_path, lowering_error,
        startup_trace_event, startup_trace_context);
    dependency_phase.finish();
    if (!lowering_error.empty()) {
        set_error(error_buffer, error_buffer_size, lowering_error); return {};
    }
    std::unordered_map<const Symbol*, std::uint32_t> external_functions;
    StartupPhaseTimer external_binding_phase(startup_trace_event, startup_trace_context,
        "cpp.checked-program-lowering.external-binding");
    if (dependency) {
        std::unordered_map<const VJModule*, std::string> module_contexts;
        const auto find_external = [&](const Symbol* symbol) -> std::optional<std::uint32_t> {
            if (!symbol || !symbol->definition_owner) return std::nullopt;
            const auto* owner = symbol->definition_owner;
            auto [source, inserted] = module_contexts.try_emplace(owner);
            const auto* loader = graph.nodes().front().analyzer->module_loader;
            if (inserted && !module_loader_checked_context_identity(loader, owner, source->second, lowering_error))
                return std::nullopt;
            const char* name = symbol->link_name && symbol->link_name[0] ? symbol->link_name : symbol->name;
            if (!name || !*name) return std::nullopt;
            const auto target = dependency->metadata->find_export(source->second, name, symbol->overload_index);
            return target ? dependency->closure->function_index(*target) : std::nullopt;
        };
        struct ExternalState final {
            const decltype(find_external)* lookup;
            std::unordered_map<const Symbol*, std::uint32_t>* symbols;
            bool standard_session;
        };
        for (const auto& node : graph.nodes()) {
            if (!node.analyzer || !node.analyzer->symbol_table) continue;
            const bool standard_session = node.analyzer->source_path &&
                (std::string_view(node.analyzer->source_path).find("/stdlib/std/") != std::string_view::npos ||
                 std::string_view(node.analyzer->source_path).find("/engine/vj/cpp/product/std/") != std::string_view::npos ||
                 std::string_view(node.analyzer->source_path).find("/engine/vj/cpp/std/") != std::string_view::npos ||
                 std::string_view(node.analyzer->source_path).starts_with("std/"));
            ExternalState external_state{&find_external, &external_functions, standard_session};
            scope_foreach(node.analyzer->symbol_table->global_scope, [](Symbol* symbol, void* opaque) {
                auto* state = static_cast<ExternalState*>(opaque);
                if (!symbol || symbol->kind != SYMBOL_FUNCTION ||
                    (!(symbol->flags & SYMBOL_FLAG_IMPORTED) && !state->standard_session)) return;
                if (const auto found = (*state->lookup)(symbol)) state->symbols->emplace(symbol, *found);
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
                     (symbol->definition_owner->resolved_path &&
                      std::string_view(symbol->definition_owner->resolved_path).find("/engine/vj/cpp/product/std/") != std::string_view::npos) ||
                     (symbol->definition_owner->resolved_path &&
                      std::string_view(symbol->definition_owner->resolved_path).find("/engine/vj/cpp/std/") != std::string_view::npos) ||
                     symbol->definition_owner->semantic_interface_only);
                if (!imported && !standard_owner && !standard_session && !authenticated_stdlib_owner) continue;
                if (const auto found = find_external(symbol))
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
            for (const auto& [owner, summary] : node.analyzer->checked_body_summaries) {
                (void)owner;
                for (const auto& fact : summary.facts()) {
                    register_fact_target(fact.binding);
                    register_fact_target(fact.call_target);
                }
                for (const auto& structure : summary.expression_structures) {
                    register_fact_target(structure.binding);
                    register_fact_target(structure.call_target);
                }
            }
        }
        for (const auto& node : graph.nodes()) {
            if (!node.analyzer) continue;
            for (const auto& [owner, summary] : node.analyzer->checked_global_summaries) {
                (void)owner;
                for (const auto& fact : summary.facts()) {
                    register_fact_target(fact.binding);
                    register_fact_target(fact.call_target);
                }
                for (const auto& structure : summary.expression_structures) {
                    register_fact_target(structure.binding);
                    register_fact_target(structure.call_target);
                }
            }
        }
        // Installed aggregate owners intentionally have no source analyzer in
        // the checked graph. Their imported bindings still carry the
        // authenticated definition owner and must be registered as external
        // call targets from the root symbol table.
        if (graph.nodes().front().analyzer && graph.nodes().front().analyzer->symbol_table) {
            ExternalState external_state{&find_external, &external_functions, false};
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
            ExternalState external_state{&find_external, &external_functions, false};
            auto* table = static_cast<SymbolTable*>(owner->semantic_symbol_table);
            scope_foreach(table->global_scope,
                [](Symbol* symbol, void* opaque) {
                    auto* state = static_cast<ExternalState*>(opaque);
                    for (const auto* candidate=symbol;candidate;
                         candidate=symbol_table_overload_next(candidate)) {
                        if (candidate->kind != SYMBOL_FUNCTION) continue;
                        if (const auto found = (*state->lookup)(candidate))
                            state->symbols->emplace(candidate, *found);
                    }
                }, &external_state);
        }
    }
    external_binding_phase.finish();
    using namespace vj::engine::cpp;
    // Keep the plan boundary explicit so startup profiling can attribute its
    // inventory, instance, catalog, and unit phases without changing the
    // checked ownership contract.
    StartupPhaseTimer plan_phase(startup_trace_event, startup_trace_context,
        "cpp.checked-program-lowering.plan-admitted-graph");
    auto plan=CheckedSourceProgram::plan_admitted_graph(graph,*typed_product,entry,lowering_error,
        &lowering_profile,external_functions.empty()?nullptr:&external_functions,
        dependency?dependency->program:nullptr);
    plan_phase.finish();
    if (!plan) {set_error(error_buffer,error_buffer_size,lowering_error);return {};}
    const auto source_path=graph.nodes().front().analyzer->source_path;
    const auto primary=package_identity(source_path?source_path:"",lowering_error,typed_product);
    if (!primary) {set_error(error_buffer,error_buffer_size,lowering_error);return {};}
    std::vector<std::shared_ptr<CheckedSourceProgram>> sources;
    sources.reserve(plan->units.size());
    std::size_t trace_offset=0;
    for (const auto& unit:plan->units) {
        StartupPhaseTimer unit_phase(startup_trace_event, startup_trace_context,
            "cpp.checked-program-lowering.lower-construction-unit");
        auto lowered=CheckedSourceProgram::lower_construction_unit(graph,entry,lowering_error,unit,
            plan->nominals,&lowering_profile,graph_owner);
        unit_phase.finish();
        if (!lowered) {
            set_error(error_buffer,error_buffer_size,lowering_error);return {};
        }
        StartupPhaseTimer binding_phase(startup_trace_event, startup_trace_context,
            "cpp.checked-program-lowering.bind-semantic-functions");
        if (!bind_source_semantic_functions(*lowered,graph,typed_product,lowering_error,
                startup_trace_event,startup_trace_context,trace_offset)) {
            set_error(error_buffer,error_buffer_size,lowering_error);return {};
        }
        binding_phase.finish();
        trace_offset+=lowered->functions().size();
        if (source_generation) lowered->attach_source_generation(source_generation);
        sources.push_back(std::make_shared<CheckedSourceProgram>(std::move(*lowered)));
    }
    if (startup_trace_event) {
        std::size_t reused=0;
        for (std::size_t i=0;i<plan->catalog->provider_instances().size();++i) {
            if (!plan->catalog->provider_instances()[i]) continue;
            ++reused;
            const auto* definition=plan->catalog->definition(i);
            CheckedSourceProgram::SourceFunctionOrigin origin;
            origin.declaration=definition?definition->declaration:nullptr;origin.definition=definition;
            if (!trace_construction_function(*typed_product,origin,plan->catalog->functions()[i],trace_offset,
                    startup_trace_event,startup_trace_context,lowering_error)) {
                set_error(error_buffer,error_buffer_size,lowering_error);return {};
            }
            ++trace_offset;
        }
        startup_trace_counter(startup_trace_context,"cpp.source-construction.reused-instance-count",reused);
        startup_trace_counter(startup_trace_context,"cpp.semantic-function.bound-count",trace_offset);
        startup_trace_counter(startup_trace_context,"cpp.source-construction.unit-count",sources.size());
    }
    lowering_phase.finish();
    StartupPhaseTimer admission_phase(startup_trace_event,startup_trace_context,"cpp.checked-program-admission");
    auto metadata=make_storage_metadata(sources,*primary,dependency?&*dependency:nullptr,lowering_error);
    if (!metadata) {set_error(error_buffer,error_buffer_size,lowering_error);return {};}
    std::vector<CheckedProgramTablesLinker::StorageInput> inputs;
    std::vector<CheckedSourceProgram::StorageSource> owners;
    inputs.reserve(sources.size()+(dependency?1:0));owners.reserve(inputs.capacity());
    for (const auto& source:sources) {
        const std::array single{source};
        const auto ids=source->semantic_function_identities();
        auto layout=make_storage_metadata(single,ids.front().package,nullptr,lowering_error,false);
        if (!layout) {set_error(error_buffer,error_buffer_size,lowering_error);return {};}
        inputs.push_back({&source->owned_tables(),layout->body_order()});
        owners.push_back({source->construction_identity()->digest,source,std::move(layout)});
    }
    CheckedTypePathRelocations dependency_type_paths;
    if (dependency) {
        const auto* loader = graph.nodes().empty() || !graph.nodes().front().analyzer
            ? nullptr : static_cast<const VJModuleLoader*>(
                graph.nodes().front().analyzer->module_loader);
        if (loader && loader->cache && loader->config.std_lib_path) {
            const std::filesystem::path installed_root(loader->config.std_lib_path);
            const auto semantic_pack = installed_root.parent_path() / "stdlib.vjsi";
            const auto program_pack = installed_root.parent_path() / "stdlib.vjp";
            std::error_code path_error;
            if (installed_root.filename() == "std" &&
                !std::filesystem::exists(installed_root, path_error) && !path_error &&
                std::filesystem::is_regular_file(semantic_pack, path_error) && !path_error &&
                std::filesystem::is_regular_file(program_pack, path_error) && !path_error) {
                constexpr std::string_view source_marker = "/cpp-runtime/stdlib/std/";
                std::map<std::string, std::string> candidates;
                if (const auto& catalog = dependency->program->storage_unit_catalog())
                    for (const auto& unit : *catalog)
                        for (const auto& node : unit->tables().checked_types_.nodes()) {
                            const std::string_view path(node.defining_module);
                            const auto at = path.rfind(source_marker);
                            if (at == std::string_view::npos) continue;
                            const auto relative = path.substr(at + source_marker.size());
                            if (relative.empty() || !relative.ends_with(".vj")) continue;
                            const std::filesystem::path relative_path(relative);
                            if (relative_path.is_absolute() || std::any_of(relative_path.begin(),
                                    relative_path.end(), [](const auto& part) {
                                        return part == "." || part == "..";
                                    })) continue;
                            candidates.emplace(path, (installed_root / relative_path).lexically_normal().string());
                        }
                std::vector<std::string> missing_imports;
                for (const auto& [source, installed] : candidates) {
                    if (module_cache_get(loader->cache, installed.c_str())) continue;
                    auto relative = std::filesystem::path(installed).lexically_relative(installed_root);
                    relative.replace_extension();
                    std::string import = "std.";
                    for (const auto& part : relative) {
                        if (import.size() > 4) import.push_back('.');
                        import += part.string();
                    }
                    missing_imports.push_back(std::move(import));
                }
                if (!missing_imports.empty()) {
                    std::sort(missing_imports.begin(), missing_imports.end());
                    missing_imports.erase(std::unique(missing_imports.begin(), missing_imports.end()),
                        missing_imports.end());
                    ASTProgram empty_entry{};
                    const auto expected_kind = VJSemanticPackKind::INSTALLED_DEPENDENCIES;
                    VJSemanticPackLoadOutcome outcome = VJSemanticPackLoadOutcome::REJECTED;
                    if (!module_semantic_pack_load_for_entry(const_cast<VJModuleLoader*>(loader),
                            graph.nodes().front().analyzer->type_ctx, semantic_pack.c_str(),
                            VJ_SEMANTIC_INPUT_FINGERPRINT, source_path, &empty_entry,
                            nullptr, nullptr, &outcome, &expected_kind, &missing_imports)) {
                        set_error(error_buffer, error_buffer_size,
                            "checked standard library type owner could not be authenticated");
                        return {};
                    }
                }
                for (const auto& [source, installed] : candidates) {
                    const auto* owner = module_cache_get(loader->cache, installed.c_str());
                    if (!owner) continue;
                    if (!module_is_authenticated_executable_owner(owner)) continue;
                    if (!owner->resolved_path || installed != owner->resolved_path) continue;
                    if (!owner->semantic_pack_owner_path ||
                        std::filesystem::path(owner->semantic_pack_owner_path) != program_pack) continue;
                    dependency_type_paths.emplace(source, installed);
                }
            }
        }
        if (const auto& catalog = dependency->program->storage_unit_catalog(); catalog) {
            std::map<std::array<std::uint8_t, 32>, std::string> admitted_modules;
            struct ProducerRoot {
                std::filesystem::path path;
                const VJModule* anchor;
            };
            std::map<std::size_t, ProducerRoot> producer_roots;
            const auto package_relative = [](const auto& module, const auto& package)
                -> std::optional<std::filesystem::path> {
                auto relative = std::filesystem::path(module.canonical_path).lexically_relative(
                    std::filesystem::path(package.canonical_location));
                if (relative.empty() || relative == "." || relative.is_absolute()) return std::nullopt;
                for (const auto& part : relative)
                    if (part == ".." || part == ".") return std::nullopt;
                return relative;
            };
            const auto same_manifest = [](const VJModule* left, const VJModule* right) {
                return left->checked_manifest_identity && right->checked_manifest_identity &&
                    left->checked_manifest_digest && right->checked_manifest_digest &&
                    std::string_view(left->checked_manifest_identity) == right->checked_manifest_identity &&
                    std::string_view(left->checked_manifest_digest) == right->checked_manifest_digest;
            };
            const auto same_program = [&](const VJModule* left, const VJModule* right) {
                return left->semantic_pack_owner_path && right->semantic_pack_owner_path &&
                    std::filesystem::path(left->semantic_pack_owner_path) == right->semantic_pack_owner_path &&
                    left->semantic_pack_owner_fingerprint == right->semantic_pack_owner_fingerprint &&
                    same_manifest(left, right);
            };
            const auto add_provider_path = [&](const std::string& producer,
                                               const std::string& installed) {
                const auto [found, added] = dependency_type_paths.emplace(producer, installed);
                if (!added && found->second != installed) {
                    set_error(error_buffer, error_buffer_size,
                        "checked provider type path has conflicting admitted owners");
                    return false;
                }
                return true;
            };
            for (const auto& module : typed_product->modules()) {
                if (!module.external || module.package_index >= typed_product->packages().size() ||
                    !module.owner || !module.owner->resolved_path ||
                    module.canonical_path != module.owner->resolved_path ||
                    !module_is_authenticated_executable_owner(module.owner) ||
                    !module.owner->checked_context_identity ||
                    module.checked_context_identity != module.owner->checked_context_identity) continue;
                const auto& package = typed_product->packages()[module.package_index];
                if (!package.manifest) continue;
                CheckedPackageId package_id{};
                package_id.digest = package.identity;
                const auto witness = checked_construction_module_owner(module, package_id, lowering_error);
                if (!witness) { set_error(error_buffer, error_buffer_size, lowering_error); return {}; }
                const auto [admitted, inserted] = admitted_modules.emplace(witness->identity,
                    module.canonical_path);
                if (!inserted && admitted->second != module.canonical_path) {
                    set_error(error_buffer, error_buffer_size,
                        "checked provider module identity has conflicting installed paths");
                    return {};
                }
                const auto relative = package_relative(module, package);
                if (!relative) continue;
                for (const auto& unit : *catalog) {
                    if (!unit || unit->module_owner() != witness) continue;
                    for (const auto& source : unit->tables().function_source_paths_) {
                        const auto source_path = std::filesystem::path(
                            std::string(source.data(), source.size())).lexically_normal();
                        if (!source_path.is_absolute()) continue;
                        auto root = source_path;
                        for (const auto& part : *relative) root = root.parent_path();
                        if (root.empty() || (root / *relative).lexically_normal() != source_path) continue;
                        const auto [prior, added] = producer_roots.try_emplace(
                            module.package_index, ProducerRoot{root, module.owner});
                        if (!added && (prior->second.path != root ||
                                       !same_program(prior->second.anchor, module.owner))) {
                            set_error(error_buffer, error_buffer_size,
                                "checked provider package has conflicting authenticated producer roots");
                            return {};
                        }
                        if (!add_provider_path(source_path.string(), module.canonical_path)) return {};
                    }
                }
            }
            for (const auto& module : typed_product->modules()) {
                const auto root = producer_roots.find(module.package_index);
                if (root == producer_roots.end() || !module.external ||
                    module.package_index >= typed_product->packages().size() || !module.owner ||
                    !module.owner->resolved_path ||
                    module.canonical_path != module.owner->resolved_path ||
                    !module_is_authenticated_executable_owner(module.owner) ||
                    !module.owner->checked_context_identity ||
                    module.checked_context_identity != module.owner->checked_context_identity ||
                    !same_program(root->second.anchor, module.owner)) continue;
                const auto& package = typed_product->packages()[module.package_index];
                if (!package.manifest) continue;
                const auto relative = package_relative(module, package);
                if (!relative) continue;
                const auto producer_path = (root->second.path / *relative).lexically_normal().string();
                if (!add_provider_path(producer_path, module.canonical_path)) return {};
            }
        }
        inputs.push_back({&dependency->program->owned_tables(),dependency->metadata->body_order(),
            &dependency->program->admitted_storage_types(),&dependency->program->admitted_types(),
            dependency_type_paths.empty() ? nullptr : &dependency_type_paths});
        owners.push_back({dependency->storage_generation,dependency->program,dependency->metadata});

    }
    std::shared_ptr<const CheckedSourceProgram::StorageTypePathRelocations> retained_paths;
    if (!dependency_type_paths.empty()) {
        const auto& catalog = dependency->program->storage_unit_catalog();
        if (!catalog || catalog->empty()) {
            set_error(error_buffer, error_buffer_size,
                "checked dependency path relocation has no retained storage units");
            return {};
        }
        auto authority = std::make_shared<CheckedSourceProgram::StorageTypePathRelocations>();
        std::map<std::string, CheckedModuleOwner> installed_owners;
        for (const auto& module : typed_product->modules()) {
            if (!module.external || module.package_index >= typed_product->packages().size() ||
                !module.owner || !module.owner->resolved_path ||
                module.canonical_path != module.owner->resolved_path ||
                !module_is_authenticated_executable_owner(module.owner) ||
                !module.owner->checked_context_identity ||
                module.checked_context_identity != module.owner->checked_context_identity) continue;
            CheckedPackageId package_id{};
            package_id.digest = typed_product->packages()[module.package_index].identity;
            auto owner = checked_construction_module_owner(module, package_id, lowering_error);
            if (!owner) { set_error(error_buffer, error_buffer_size, lowering_error); return {}; }
            installed_owners.emplace(module.canonical_path, *owner);
        }
        std::unordered_set<std::string> linked_sources;
        for (const auto& node : dependency->program->checked_types().nodes())
            if (dependency_type_paths.contains(std::string(node.defining_module)))
                linked_sources.emplace(std::string(node.defining_module));
        std::unordered_set<std::string> retained_sources;
        for (const auto& unit : *catalog) {
            if (!unit || !unit->identity().valid()) {
                set_error(error_buffer, error_buffer_size,
                    "checked dependency path relocation has an invalid storage unit");
                return {};
            }
            std::unordered_set<std::string> unit_sources;
            for (const auto& node : unit->tables().checked_types_.nodes()) {
                const std::string source(node.defining_module);
                const auto path = dependency_type_paths.find(source);
                if (path == dependency_type_paths.end() || !unit_sources.insert(source).second) continue;
                CheckedSourceProgram::StorageTypePathRelocation row;
                row.unit = unit->identity();
                row.source_path = source;
                row.installed_path = path->second;
                if (const auto owner = installed_owners.find(path->second);
                    owner != installed_owners.end()) row.target_owner = owner->second;
                authority->push_back(std::move(row));
                retained_sources.insert(source);
            }
        }
        for (const auto& source : linked_sources)
            if (!retained_sources.contains(source)) {
                set_error(error_buffer, error_buffer_size,
                    "checked dependency path relocation has no exact storage source");
                return {};
            }
        if (!authority->empty()) retained_paths = std::move(authority);
    }
    auto published=CheckedSourceProgram::publish_construction(*plan,sources,inputs,*metadata,lowering_error,
        std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(std::move(owners)),
        &lowering_profile,std::move(retained_paths));
    if (!published) {set_error(error_buffer,error_buffer_size,lowering_error);return {};}
    if (!published->product_entry_admitted()) {
        set_error(error_buffer,error_buffer_size,"C++ product entry requires closure state or parameters");return {};
    }
    admission_phase.finish();
    if (error_buffer && error_buffer_size) error_buffer[0]='\0';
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
    if (!analyzer || !analyzer->package_session) {
        set_error(error_buffer, error_buffer_size, "C++ product lowering requires its checked package session");
        return {};
    }
    const auto* typed_product = analyzer->package_session->typed_product();
    auto graph_owner = analyzer->package_session->sealed_compilation_graph();
    if (!typed_product || !typed_product->sealed() || !graph_owner ||
        graph_owner->nodes().empty() || graph_owner->nodes().front().analyzer != analyzer) {
        set_error(error_buffer, error_buffer_size,
            "C++ product lowering requires its sealed package graph");
        return {};
    }
    const auto* entry = analyzer && entry_name
        ? symbol_table_lookup(analyzer->symbol_table, entry_name) : nullptr;
    if (entry == nullptr) {
        set_error(error_buffer, error_buffer_size, "C++ execution entry function was not found");
        return {};
    }

    auto result = compile_checked_graph(*graph_owner, *entry, executable_path, error_buffer, error_buffer_size,
        startup_trace_event, startup_trace_context, graph_owner, typed_product, source_generation);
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
