#pragma once

#include "vj/checked_source_program.hpp"
#include "vj/checked_function_construction.hpp"
#include "vj/package_compilation.hpp"

namespace vj::engine::cpp {

inline bool checked_constructed_function_coverage(
    std::span<const CheckedFunctionId> expected,
    std::span<const std::optional<std::uint32_t>> retained,
    const std::unordered_set<CheckedFunctionId,CheckedFunctionIdHash>& actual) {
    if (expected.size()!=retained.size()) return false;
    std::size_t count=0;
    for (std::size_t i=0;i<expected.size();++i) {
        if (retained[i]) {if (actual.contains(expected[i])) return false;}
        else {++count;if (!actual.contains(expected[i])) return false;}
    }
    return actual.size()==count;
}

// A construction owner crosses the package/artifact boundary.  Its identity
// must therefore survive installation at a different physical path.  The
// checked context generation is already authenticated from the module source,
// manifest witness, and static dependency graph; pairing it with the owning
// package namespace gives a stable module identity without using loader paths.
inline std::array<std::uint8_t,32> checked_module_identity(
    const CheckedPackageId& package, const std::array<std::uint8_t,32>& generation) {
    std::array<std::uint8_t,32> identity{};
    crypto_hash_sha256_state hash{};crypto_hash_sha256_init(&hash);
    constexpr std::string_view domain="vj-checked-module-owner/v2";
    crypto_hash_sha256_update(&hash,reinterpret_cast<const unsigned char*>(domain.data()),domain.size());
    crypto_hash_sha256_update(&hash,package.digest.data(),package.digest.size());
    crypto_hash_sha256_update(&hash,generation.data(),generation.size());
    crypto_hash_sha256_final(&hash,identity.data());
    return identity;
}

inline std::optional<std::array<std::uint8_t,32>> checked_module_generation(
    const vj::PackageTypedProduct::ModuleProduct& module, std::string& error) {
    if (module.canonical_path.empty() || module.checked_context_identity.size()!=64) {
        error="source construction module has no sealed generation";return {};
    }
    const auto hex=[](char c)->int {
        return c>='0' && c<='9'?c-'0':(c>='a' && c<='f'?c-'a'+10:-1);
    };
    std::array<std::uint8_t,32> generation{};
    for (std::size_t i=0;i<generation.size();++i) {
        const int high=hex(module.checked_context_identity[2*i]);
        const int low=hex(module.checked_context_identity[2*i+1]);
        if (high<0 || low<0) {error="source construction module generation is malformed";return {};}
        generation[i]=static_cast<std::uint8_t>((high<<4)|low);
    }
    return generation;
}

inline std::optional<CheckedModuleOwner> checked_construction_module_owner(
    const vj::PackageTypedProduct::ModuleProduct& module, CheckedPackageId package, std::string& error) {
    const auto generation=checked_module_generation(module,error);
    if (!generation) return {};
    CheckedModuleOwner owner;owner.package=package;owner.generation=*generation;
    owner.identity=checked_module_identity(package,owner.generation);
    if (!owner.valid()) {error="source construction module owner is invalid";return {};}
    return owner;
}

inline bool checked_construction_is_reserved_standard_package(
    const vj::PackageTypedProduct::PackageProduct& package) noexcept {
    return package.name == "std" && package.canonical_location == "std" &&
        !package.manifest;
}

// Both checked declaration producers enter this same construction boundary.
inline bool checked_construction_declaration(
    const vj::semantic::CheckedCompilationGraph& graph, const vj::PackageTypedProduct& product,
    const vj::PackageTypedProduct::DeclarationProduct& declaration, std::string& error) {
    if (!product.sealed() || !declaration.declaration ||
        product.declaration(declaration.declaration)!=&declaration || declaration.module_index>=product.modules().size() ||
        declaration.package_index>=product.packages().size()) {
        error="construction declaration lacks its sealed package membership";return false;
    }
    const auto& module=product.modules()[declaration.module_index];
    if (module.package_index!=declaration.package_index) {
        error="construction declaration changes its package namespace";return false;
    }
    if (!module.external) {
        const auto* owner=graph.declaration_owner(declaration.declaration);
        if (!owner || owner!=module.analyzer) {
            error="construction declaration lacks its checked source owner";return false;
        }
        return true;
    }
    const auto* store=module.owner?module.owner->checked_body_store:nullptr;
    const auto* binding=declaration.canonical_binding;
    if (!store || !binding || !store->bindings || binding->declaration!=declaration.declaration ||
        binding->definition_owner!=module.owner ||
        std::none_of(graph.nodes().begin(),graph.nodes().end(),[&](const auto& node) {
            return node.external_executable_owner && node.definition_owner==module.owner;
        })) {
        error="construction declaration lacks its authenticated package owner";return false;
    }
    const auto d=store->declarations.find(declaration.declaration);
    const auto s=store->symbols.find(binding);
    if (d==store->declarations.end() || s==store->symbols.end() || d->second.empty() ||
        d->second.value>store->catalogue.declarations.size() || s->second.empty() ||
        s->second.value>store->catalogue.symbols.size()) {
        error="construction declaration lacks exact package row membership";return false;
    }
    const auto& row=store->catalogue.declarations[d->second.value-1];
    const auto& symbol=store->catalogue.symbols[s->second.value-1];
    const auto path=store->bindings->module_paths.find(row.module);
    if (row.identity!=declaration.identity || row.kind!=static_cast<std::uint32_t>(declaration.declaration->type) ||
        symbol.declaration!=d->second || symbol.type!=row.signature || row.signature.empty() ||
        row.signature.value>store->bindings->types.size() ||
        store->bindings->types[row.signature.value-1]!=binding->type ||
        path==store->bindings->module_paths.end() || path->second!=module.canonical_path) {
        error="construction declaration changes its admitted identity or signature";return false;
    }
    const auto witness=checked_construction_module_owner(module,{product.packages()[declaration.package_index].identity},error);
    if (!witness || witness->generation!=row.generation) {
        if (error.empty()) error="construction declaration changes its admitted generation";
        return false;
    }
    return true;
}

inline std::shared_ptr<const CheckedSourceProgram::ConstructionCatalog>
CheckedSourceProgram::admit_construction_catalog(
    const vj::semantic::CheckedCompilationGraph& graph,
    const vj::PackageTypedProduct& product,
    const std::shared_ptr<CheckedExecutionInstances>& instances, std::string& error,
    std::shared_ptr<const CheckedSourceProgram> external) {
        error.clear();
        if (!product.sealed() || !instances || instances->functions.empty()) {
            error="source construction catalog requires sealed checked instances"; return {};
        }
        auto catalog=std::shared_ptr<ConstructionCatalog>(new ConstructionCatalog);
        catalog->graph_=&graph;catalog->instances_=instances;
        catalog->external_placements_=instances->external_functions();
        if (external) {
            if (!external->execution_admitted() || !external->linked_metadata()) {
                error="source construction requires admitted external callable authority";return {};
            }
            catalog->external_functions_.assign(external->linked_metadata()->body_order().begin(),
                external->linked_metadata()->body_order().end());
            catalog->external_=std::move(external);
        }
        for (const auto& [symbol,row]:catalog->external_placements_) {
            if (!symbol || row>=catalog->external_functions_.size()) {
                error="source construction catalog lacks exact external binding authority";return {};
            }
        }
        std::vector<const Type*> roots;
        for (const auto& instance:instances->functions) {
            if (!instance || !instance->definition || !instance->definition->declaration || !instance->types ||
                instance->state!=CheckedExecutionInstances::State::Ready) {
                error="source construction catalog contains an incomplete instance";return {};
            }
            for (const auto& argument:instance->arguments) roots.push_back(argument.value);
            roots.push_back(instance->signature);
        }
        // The capture domain may be empty for a wholly nonparameterized graph.
        Type integer{};integer.kind=TypeKind::TYPE_INT;
        if (roots.empty()) roots.push_back(&integer);
        std::unordered_map<const Type*,std::uint32_t> nodes;
        std::vector<SourceNominalOrigin> origins;
        auto types=CheckedTypeGraph::capture_source(roots,error,&nodes,&origins,&graph);
        if (!types || !authenticate_source_nominals(graph,*types,origins,error)) return {};
        CheckedFunctionConstruction construction(*types);
        std::optional<CheckedFunctionConstruction> provider_construction;
        std::unordered_map<CheckedFunctionId,std::uint32_t,CheckedFunctionIdHash> provider_rows;
        if (catalog->external_) {
            provider_construction.emplace(catalog->external_->checked_types());
            for (std::uint32_t i=0;i<catalog->external_functions_.size();++i)
                provider_rows.emplace(catalog->external_functions_[i],i);
        }
        std::vector<std::optional<CheckedModuleOwner>> module_owners(product.modules().size());
        for (std::size_t i=0;i<product.modules().size();++i) {
            const auto& module=product.modules()[i];
            if (module.external && module.package_index>=product.packages().size()) continue;
            if (module.package_index>=product.packages().size()) {
                error="source construction module has no package namespace";return {};
            }
            module_owners[i]=checked_construction_module_owner(module,{product.packages()[module.package_index].identity},error);
            if (!module_owners[i]) return {};
        }
        std::unordered_set<CheckedFunctionId,CheckedFunctionIdHash> unique;
        const auto identify=[&](SourceFunctionOrigin origin)->std::optional<CheckedFunctionId> {
            const auto* item=product.declaration(origin.declaration);
            if (!item || !checked_construction_declaration(graph,product,*item,error)) return {};
            const auto key=construction.function_key(origin,item->identity,nullptr,error);
            if (!key) return {};
            if (!module_owners[item->module_index]) {
                error="construction declaration has no sealed module witness";return {};
            }
            catalog->module_owners_.emplace(origin.declaration,*module_owners[item->module_index]);
            CheckedFunctionId id{};id.package.digest=product.packages()[item->package_index].identity;
            for (std::size_t b=0;b<8;++b) id.symbol|=std::uint64_t((*key)[b])<<(8*b);
            if (!unique.insert(id).second) {
                error="source construction catalog repeats a concrete callable identity";return {};
            }
            return id;
        };
        for (const auto& instance:instances->functions) {
            SourceFunctionOrigin origin;origin.declaration=instance->definition->declaration;
            origin.definition=instance->definition;origin.parameterized=!instance->arguments.empty();
            auto& arguments=catalog->arguments_.emplace_back();
            for (const auto& argument:instance->arguments) {
                const auto found=nodes.find(argument.value);
                const auto word=found==nodes.end()?std::nullopt:types->identity(found->second);
                if (!word) {error="source construction catalog lacks concrete argument authority";return {};}
                origin.argument_types.push_back(*word);arguments.push_back(argument.value);
            }
            const auto id=identify(std::move(origin));if (!id) return {};
            catalog->functions_.push_back(*id);catalog->definitions_.push_back(instance->definition);
            std::optional<std::uint32_t> retained;
            if (const auto found=provider_rows.find(*id);found!=provider_rows.end()) {
                const auto* declaration=product.declaration(instance->definition->declaration);
                const auto row=found->second;
                const bool intrinsic_provider = declaration &&
                    declaration->module_index < product.modules().size() &&
                    product.modules()[declaration->module_index].canonical_path.rfind(
                        "/__vj_intrinsic__/", 0) == 0;
                const auto* source_package = declaration &&
                    declaration->package_index < product.packages().size()
                    ? &product.packages()[declaration->package_index] : nullptr;
                const bool standard_library_provider = source_package &&
                    checked_construction_is_reserved_standard_package(*source_package);
                if (!declaration || (!product.modules()[declaration->module_index].external &&
                                     !intrinsic_provider && !standard_library_provider) ||
                    row>=catalog->external_->function_signature_indices().size()) {
                    error="constructed declaration collides with an unrelated provider body";
                    if (std::getenv("VJ_TRACE_PROVIDER_COLLISION")) {
                        error += ": sourceModule=" +
                            (declaration && declaration->module_index < product.modules().size()
                                ? product.modules()[declaration->module_index].canonical_path
                                : std::string("<missing>"));
                        error += ": providerRow=" + std::to_string(row);
                        if (declaration) {
                            error += ": sourcePackageIndex=" + std::to_string(declaration->package_index);
                            error += ": moduleIndex=" + std::to_string(declaration->module_index);
                        }
                    }
                    return {};
                }
                const auto node=nodes.find(instance->signature);
                const auto root=node==nodes.end()?std::nullopt:types->identity(node->second);
                const auto key=root?construction.type_key(*root,error):std::nullopt;
                const auto provider_key=provider_construction->type_key(
                    catalog->external_->function_signature_indices()[row],error);
                const auto body=instances->typed_body_for(&instance->definition->declaration->as.func,error);
                if (!key || !provider_key || *key!=*provider_key || !body ||
                    (catalog->external_->functions()[row].descriptor.asynchronous!=0)!=body->function_entry.is_async) {
                    error="retained template instance changes its checked signature";return {};
                }
                retained=row;
            }
            catalog->provider_instances_.push_back(retained);
        }
        for (const auto& initializer:instances->global_initializers) {
            if (!initializer || !initializer->definition || !initializer->definition->declaration) {
                error="source construction catalog contains an incomplete initializer";return {};
            }
            catalog->initializer_definitions_.push_back(initializer->definition);
            SourceFunctionOrigin origin;origin.declaration=initializer->definition->declaration;
            origin.kind=SourceFunctionOrigin::Kind::Initializer;
            const auto id=identify(std::move(origin));if (!id) return {};
            catalog->initializers_.push_back(*id);
        }
        std::vector<CheckedModuleInitialization> rows;
        CheckedLinkedProgramMetadata metadata;
        std::vector<CheckedInitializerOwner> authority;
        if (catalog->external_) {
            const auto& binding=catalog->external_->module_initialization();
            if (!binding) {error="ordinary provider has no admitted module graph";return {};}
            for (const auto& row:binding->graph().modules()) {
                rows.push_back({row.owner,
                    {row.dependencies.begin(),row.dependencies.end()},
                    {row.initializers.begin(),row.initializers.end()}});
            }
            for (const auto& row:rows) for (const auto& id:row.initializers)
                authority.push_back({id,row.owner});
        }
        for (std::size_t i=0;i<product.modules().size();++i) {
            const auto& module=product.modules()[i];
            if (!module.external) continue;
            const auto generation=checked_module_generation(module,error);
            if (!generation) return {};
            std::optional<CheckedModuleOwner> local_witness;
            if (module.package_index<product.packages().size())
                local_witness=checked_construction_module_owner(
                    module,{product.packages()[module.package_index].identity},error);
            const auto found=std::find_if(rows.begin(),rows.end(),[&](const auto& row) {
                return local_witness ? row.owner.identity==local_witness->identity
                                     : row.owner.generation==*generation;
            });
            if (found==rows.end()) {error="external module has no exact provider graph row";return {};}
            const auto witness=local_witness
                ? local_witness
                : checked_construction_module_owner(module,found->owner.package,error);
            if (!witness || *witness!=found->owner ||
                (module_owners[i] && *module_owners[i]!=*witness)) {
                if (error.empty()) {
                    error="external module changes its sealed provider generation: "+module.canonical_path;
                    if (witness && witness->generation!=found->owner.generation) error+=" (context generation)";
                    if (witness && module_owners[i] && module_owners[i]->package!=witness->package)
                        error+=" (local package namespace)";
                }
                return {};
            }
            module_owners[i]=*witness;
        }
        std::vector<CheckedModuleOwner> node_owners;
        for (const auto& node:graph.nodes()) {
            const auto found=std::find_if(product.modules().begin(),product.modules().end(),[&](const auto& module) {
                return node.analyzer ? module.analyzer==node.analyzer : module.owner==node.definition_owner;
            });
            if (found==product.modules().end()) {error="checked graph node has no sealed module witness";return {};}
            const auto index=static_cast<std::size_t>(found-product.modules().begin());
            if (!module_owners[index]) {error="checked graph node has no construction witness";return {};}
            node_owners.push_back(*module_owners[index]);
        }
        for (std::size_t i=0;i<graph.nodes().size();++i) {
            const auto& node=graph.nodes()[i];
            if (node.external_executable_owner) continue;
            CheckedModuleInitialization row{node_owners[i],{}, {}};
            for (const auto& edge:node.imports) {
                if (edge.target>=node_owners.size()) {error="source module edge exceeds its sealed graph";return {};}
                row.dependencies.push_back(node_owners[edge.target]);
            }
            for (std::size_t j=0;j<catalog->initializers_.size();++j)
                if (*catalog->module_owner(catalog->initializer_definitions_[j]->declaration)==row.owner)
                    row.initializers.push_back(catalog->initializers_[j]);
            const auto retained=std::find_if(rows.begin(),rows.end(),[&](const auto& old) {
                return old.owner.identity==row.owner.identity;
            });
            if (retained!=rows.end()) {
                if (retained->owner!=row.owner || retained->dependencies!=row.dependencies ||
                    (!row.initializers.empty() && retained->initializers!=row.initializers)) {
                    const auto graph_module_path=[&](std::uint32_t graph_module) {
                        if (graph_module>=graph.nodes().size()) return std::string("<out-of-range>");
                        const auto& target=graph.nodes()[graph_module];
                        const auto source=std::find_if(product.modules().begin(),product.modules().end(),
                            [&](const auto& module) {
                                return target.analyzer ? module.analyzer==target.analyzer
                                    : module.owner==target.definition_owner;
                            });
                        return source==product.modules().end() ? std::string("<unmapped>") : source->canonical_path;
                    };
                    error="source module conflicts with retained provider graph: graphNode="+std::to_string(i)+
                        ",module="+graph_module_path(static_cast<std::uint32_t>(i))+
                        ",ownerEqual="+(retained->owner==row.owner?std::string("1"):std::string("0"))+
                        ",dependencies="+std::to_string(row.dependencies.size())+"/"+
                            std::to_string(retained->dependencies.size())+
                        ",initializers="+std::to_string(row.initializers.size())+"/"+
                            std::to_string(retained->initializers.size());
                    for (const auto& edge:node.imports)
                        error += ",sourceDependencyPath="+graph_module_path(edge.target);
                    for (const auto& dependency:row.dependencies)
                        error += ",sourceDependency="+std::to_string(dependency.identity[0])+":"+
                            std::to_string(dependency.identity[1]);
                    for (const auto& dependency:retained->dependencies)
                        error += ",providerDependency="+std::to_string(dependency.identity[0])+":"+
                            std::to_string(dependency.identity[1]);
                    return {};
                }
                // An installed source-facing interface can have no locally
                // lowered initializer. Its authenticated provider retains it.
                if (!row.initializers.empty()) {
                    error="source and provider both own the same initializer declarations";return {};
                }
            } else {
                for (const auto& id:row.initializers) authority.push_back({id,row.owner});
                rows.push_back(std::move(row));
            }
        }
        for (const auto& row:rows) {
            if (!metadata.contains_package(row.owner.package) && !metadata.add_package(row.owner.package,error)) return {};
            if (!metadata.add_module_owner(row.owner,error)) return {};
        }
        const auto add_body=[&](const auto& id) {
            return metadata.contains_body(id) || metadata.add_body(id,error);
        };
        for (const auto& id:catalog->functions_) if (!add_body(id)) return {};
        for (const auto& id:catalog->initializers_) if (!add_body(id)) return {};
        for (const auto& id:catalog->external_functions_) if (!add_body(id)) return {};
        catalog->initialization_=CheckedModuleInitializationGraph::admit(rows,authority,metadata,error);
        if (!catalog->initialization_ || node_owners.empty() || instances->entry>=catalog->functions_.size()) return {};
        catalog->initialization_root_=node_owners.front();
        catalog->entry_=catalog->functions_[instances->entry];
        return catalog;
    }

inline std::optional<CheckedSourceProgram::SourceConstructionPlan>
CheckedSourceProgram::plan_admitted_graph(
    const vj::semantic::CheckedCompilationGraph& graph,
    const vj::PackageTypedProduct& product, const Symbol& entry, std::string& error,
    const LoweringProfile* profile,
    const CheckedExpressionCfg::FunctionIdentities* external_functions,
    std::shared_ptr<const CheckedSourceProgram> external) {
    ProfileCursor timing(profile);
    auto inventory=discover_admitted_graph(graph,error,profile,external_functions);
    if (!inventory) return {};
    timing.finish("cpp.lowering.plan.inventory");
    for (const auto& declaration:product.declarations()) {
        if (declaration.module_index>=product.modules().size()) {
            error="construction inventory has an invalid module index";return {};
        }
        if (!product.modules()[declaration.module_index].external) continue;
        if (!checked_construction_declaration(graph,product,declaration,error)) return {};
        const auto* binding=declaration.canonical_binding;
        if (binding->kind==SYMBOL_FUNCTION) {
            auto admitted=CheckedCallableDeclaration::admit(*binding,&graph,error);
            if (!admitted) return {};
            if (!admitted->parameters().empty()) inventory->functions.push_back(binding);
        } else if (binding->kind==SYMBOL_VARIABLE || binding->kind==SYMBOL_CONSTANT) {
            inventory->external_globals.push_back(binding);
        }
    }
    auto instances=std::make_shared<CheckedExecutionInstances>(&graph,CheckedExecutionInstances::Profile{
        profile?profile->event:nullptr,profile?profile->context:nullptr,profile?profile->counter:nullptr});
    // A stable module owns every closed non-template body, including private
    // bodies. Reachable concrete template instances are collected only once.
    if (!instances->collect(inventory->functions,entry,inventory->globals,external_functions,inventory->functions)) {
        error=instances->diagnostic();return {};
    }
    timing.finish("cpp.lowering.plan.instances");
    auto catalog=admit_construction_catalog(graph,product,instances,error,external);
    if (!catalog) return {};
    timing.finish("cpp.lowering.plan.catalog");
    const auto count=instances->functions.size();
    if (count>=CheckedExecutionInstances::external_function_base ||
        (external && external->functions().size()>UINT32_MAX-CheckedExecutionInstances::external_function_base-count)) {
        error="source construction exceeds symbolic callable range";return {};
    }
    auto references=std::make_shared<std::vector<CheckedFunctionId>>(catalog->functions());
    if (external) references->insert(references->end(),external->linked_metadata()->body_order().begin(),
        external->linked_metadata()->body_order().end());
    SourceConstructionPlan plan;plan.catalog=catalog;plan.nominals=std::move(inventory->nominals);
    plan.order.entry=catalog->functions()[instances->entry];
    const auto schedule=catalog->initialization_->schedule(catalog->initialization_root_,error);
    if (!schedule) return {};
    plan.order.initializers.assign(schedule->begin(),schedule->end());
    const auto module_of=[&](const Symbol* binding)->std::optional<std::size_t> {
        const auto* d=binding?product.declaration(binding->declaration):nullptr;
        if (!d || !checked_construction_declaration(graph,product,*d,error)) {
            if (error.empty()) error="construction has no sealed module owner";
            return {};
        }
        return d->module_index;
    };
    std::unordered_map<std::size_t,std::size_t> bases;
    std::vector<std::size_t> module_indices;
    const auto base=[&](std::size_t module)->ConstructionUnit& {
        auto [at,inserted]=bases.try_emplace(module,plan.units.size());
        if (inserted) {plan.units.emplace_back();module_indices.push_back(module);}
        return plan.units[at->second];
    };
    // Base membership is determined before any derived-unit vector growth.
    for (std::uint32_t i=0;i<count;++i) {
        const auto& f=*instances->functions[i];
        if (catalog->provider_instances_[i] || !f.arguments.empty()) continue;
        const auto m=module_of(f.definition);if (!m) return {};
        base(*m).functions.push_back(i);
    }
    for (auto& unit:plan.units)
        std::sort(unit.functions.begin(),unit.functions.end(),[&](auto a,auto b) {
            const auto& x=catalog->functions()[a];const auto& y=catalog->functions()[b];
            return x.package.digest!=y.package.digest?x.package.digest<y.package.digest:x.symbol<y.symbol;
        });
    std::unordered_map<const ASTDecl*,const Symbol*> globals;
    for (const auto* global:inventory->external_globals) globals.emplace(global->declaration,global);
    for (std::uint32_t i=0;i<instances->global_initializers.size();++i) {
        const auto* g=instances->global_initializers[i]->definition;
        const auto m=module_of(g);if (!m) return {};
        base(*m).initializers.push_back(i);globals.emplace(g->declaration,g);
    }
    for (std::uint32_t i=0;i<count;++i) {
        const auto& f=*instances->functions[i];
        if (catalog->provider_instances_[i] || f.arguments.empty()) continue;
        const auto m=module_of(f.definition);if (!m) return {};
        plan.units.emplace_back().functions.push_back(i);module_indices.push_back(*m);
    }
    const auto global_id=[&](const Symbol* symbol) {
        const auto& d=*product.declaration(symbol->declaration);
        crypto_hash_sha256_state hash{};crypto_hash_sha256_init(&hash);
        constexpr std::string_view domain="vj-checked-global-declaration/v2";
        crypto_hash_sha256_update(&hash,reinterpret_cast<const unsigned char*>(domain.data()),domain.size());
        crypto_hash_sha256_update(&hash,d.identity.data(),d.identity.size());
        std::array<unsigned char,32> digest{};crypto_hash_sha256_final(&hash,digest.data());
        CheckedGlobalId id{};id.package.digest=product.packages()[d.package_index].identity;
        for (std::size_t b=0;b<8;++b) id.symbol|=std::uint64_t(digest[b])<<(b*8);
        return id;
    };
    for (std::size_t n=0;n<plan.units.size();++n) {
        auto& unit=plan.units[n];unit.instances=instances;unit.catalog=catalog;
        unit.references=references;unit.external_offset=static_cast<std::uint32_t>(count);
        unit.callable_placements.reserve(count);
        for (std::uint32_t i=0;i<count;++i)
            unit.callable_placements.push_back(CheckedExecutionInstances::external_function_base+i);
        for (std::uint32_t local=0;local<unit.functions.size();++local) {
            const auto i=unit.functions[local];unit.callable_placements[i]=local;
            // A module storage owner is launch-independent; the complete
            // program carries its logical entry separately.
        }
        std::unordered_set<const ASTDecl*> owned,required;
        for (const auto i:unit.initializers) owned.insert(instances->global_initializers[i]->definition->declaration);
        const auto bindings=[&](const CheckedBodyDiscovery& discovery) {
            for (const auto* symbol:discovery.bindings)
                if (symbol && symbol->declaration && globals.contains(symbol->declaration))
                    required.insert(symbol->declaration);
        };
        for (const auto i:unit.functions) bindings(instances->functions[i]->body_discovery);
        for (const auto i:unit.initializers) bindings(instances->global_initializers[i]->discovery);
        const auto bind_global = [&](const Symbol* global, CheckedGlobalRole role) {
            const auto id = global_id(global);
            unit.global_bindings.push_back({id, role});
            const auto count = CheckedExpressionCfg::global_default_count(global->type);
            for (size_t i = 0; i < count; ++i) {
                auto operand = id;
                operand.symbol += i + 1;
                unit.global_bindings.push_back({operand, role});
            }
        };
        for (const auto i:unit.initializers)
            bind_global(instances->global_initializers[i]->definition, CheckedGlobalRole::Definition);
        // Preserve the admitted declaration order rather than unordered-map order.
        for (const auto* g:inventory->globals) if (required.contains(g->declaration) && !owned.contains(g->declaration)) {
            unit.imported_globals.push_back(g);
            bind_global(g, CheckedGlobalRole::Import);
        }
        for (const auto* g:inventory->external_globals) if (required.contains(g->declaration)) {
            const auto id=global_id(g);
            if (!external || std::none_of(external->owned_tables().global_bindings_.begin(),
                    external->owned_tables().global_bindings_.end(),[&](const auto& binding) {
                        return binding.id==id && binding.role==CheckedGlobalRole::Definition;
                    })) {
                error="template state import lacks its exact admitted provider definition";return {};
            }
            unit.imported_globals.push_back(g);
            bind_global(g, CheckedGlobalRole::Import);
        }
        for (const auto* alias:inventory->global_aliases)
            if (alias && (owned.contains(alias->declaration) || required.contains(alias->declaration)))
                unit.global_aliases.push_back(alias);
        crypto_hash_sha256_state hash{};crypto_hash_sha256_init(&hash);
        const auto bytes=[&](const auto& b) {crypto_hash_sha256_update(&hash,b.data(),b.size());};
        const auto word=[&](std::uint64_t w) {
            std::array<unsigned char,8> b{};for (unsigned j=0;j<8;++j)b[j]=static_cast<unsigned char>(w>>(j*8));bytes(b);
        };
        constexpr std::string_view domain="vj-source-construction-unit/v3";
        crypto_hash_sha256_update(&hash,reinterpret_cast<const unsigned char*>(domain.data()),domain.size());
        const auto& module=product.modules()[module_indices[n]];
        const auto witness=checked_construction_module_owner(module,{product.packages()[module.package_index].identity},error);
        if (!witness) return {};
        unit.module_owner=*witness;
        bytes(product.packages()[module.package_index].identity);
        bytes(witness->identity);bytes(witness->generation);
        // The owner witness already binds this unit to its authenticated
        // package namespace and checked generation.  Do not fold the loader's
        // canonical path into the unit identity: installed packages may be
        // copied to any deployment directory.
        word(unit.functions.size());for (const auto i:unit.functions) {bytes(catalog->functions()[i].package.digest);word(catalog->functions()[i].symbol);}
        word(unit.initializers.size());for (const auto i:unit.initializers) {bytes(catalog->initializers()[i].package.digest);word(catalog->initializers()[i].symbol);}
        crypto_hash_sha256_final(&hash,unit.identity.digest.data());
    }
    // Seal package ownership before executable lowering is published. A
    // package plan is an immutable grouping of complete lowering units; its
    // digest is independent of discovery order and binds every unit and
    // global binding to the same package owner.
    std::map<std::array<std::uint8_t,32>,std::vector<std::uint32_t>> package_units;
    for (std::uint32_t index=0;index<plan.units.size();++index)
        package_units[plan.units[index].module_owner.package.digest].push_back(index);
    for (const auto& [digest,indices]:package_units) {
        CheckedSourceProgram::SourceConstructionPlan::PackageConstructionPlan package;
        package.package.digest=digest;package.units=indices;
        std::unordered_map<CheckedGlobalId,std::pair<CheckedGlobalRole,std::uint32_t>,CheckedGlobalIdHash> global_roles;
        for (const auto index:indices) for (const auto& binding:plan.units[index].global_bindings) {
            if ((binding.role == CheckedGlobalRole::Definition && binding.id.package != package.package)) {
                error="source construction package has a global role outside its owner boundary";return {};
            }
            const auto [found,inserted]=global_roles.emplace(binding.id,std::pair{binding.role,index});
            if (!inserted && found->second.first != binding.role) {
                if (found->second.first == CheckedGlobalRole::Definition && binding.role == CheckedGlobalRole::Import) continue;
                if (found->second.first == CheckedGlobalRole::Import && binding.role == CheckedGlobalRole::Definition) {
                    found->second = {binding.role,index};
                } else { error="source construction package has conflicting global owner roles";return {}; }
            }
            if (!inserted && binding.role==CheckedGlobalRole::Definition && found->second.second!=index) {
                error="source construction package repeats a global definition owner";return {};
            }
        }
        for (const auto& [id,owner]:global_roles) package.global_bindings.push_back({id,owner.first});
        std::sort(package.global_bindings.begin(),package.global_bindings.end(),[](const auto& left,const auto& right) {
            if (left.id.package.digest!=right.id.package.digest) return left.id.package.digest<right.id.package.digest;
            if (left.id.symbol!=right.id.symbol) return left.id.symbol<right.id.symbol;
            return static_cast<unsigned>(left.role)<static_cast<unsigned>(right.role);
        });
        crypto_hash_sha256_state hash{};crypto_hash_sha256_init(&hash);
        constexpr std::string_view domain="vj-package-construction-plan/v1";
        crypto_hash_sha256_update(&hash,reinterpret_cast<const unsigned char*>(domain.data()),domain.size());
        crypto_hash_sha256_update(&hash,digest.data(),digest.size());
        for (const auto index:indices) {
            const auto& unit=plan.units[index];
            crypto_hash_sha256_update(&hash,unit.identity.digest.data(),unit.identity.digest.size());
        }
        for (const auto& binding:package.global_bindings) {
            crypto_hash_sha256_update(&hash,binding.id.package.digest.data(),binding.id.package.digest.size());
            std::array<unsigned char,8> symbol{};
            for (unsigned byte=0;byte<8;++byte) symbol[byte]=static_cast<unsigned char>(binding.id.symbol>>(byte*8));
            crypto_hash_sha256_update(&hash,symbol.data(),symbol.size());
            const auto role=static_cast<unsigned char>(binding.role);
            crypto_hash_sha256_update(&hash,&role,1);
        }
        crypto_hash_sha256_final(&hash,package.identity.data());
        plan.packages.push_back(std::move(package));
    }
    timing.finish("cpp.lowering.plan.units");
    if (plan.packages.empty()) {error="source construction has no sealed package plan";return {};}
    return plan;
}

inline std::shared_ptr<const CheckedSourceProgram> CheckedSourceProgram::publish_construction(
    const SourceConstructionPlan& plan,
    std::span<const std::shared_ptr<CheckedSourceProgram>> sources,
    std::span<const CheckedProgramTablesLinker::StorageInput> packages,
    const CheckedLinkedProgramMetadata& metadata, std::string& error,
    std::shared_ptr<const std::vector<StorageSource>> storage_sources,
    const LoweringProfile* profile,
    std::shared_ptr<const StorageTypePathRelocations> type_path_relocations) {
    error.clear();
    const auto& catalog=plan.catalog;
    if (!catalog || !catalog->initialization_ || sources.size()!=plan.units.size() ||
        plan.order.entry!=catalog->entry_) {
        error="source publication has no exact sealed construction entry";return {};
    }
    if (plan.packages.empty()) {error="source publication has no sealed package plan";return {};
    }
    std::vector<bool> package_units(plan.units.size(),false);
    for (const auto& package:plan.packages) {
        const auto nonzero=[](const auto& bytes) {
            return std::any_of(bytes.begin(),bytes.end(),[](const auto byte) { return byte!=0; });
        };
        if (!nonzero(package.package.digest) || package.units.empty() || !nonzero(package.identity)) {
            error="source publication has an incomplete package construction plan";return {};
        }
        crypto_hash_sha256_state hash{};crypto_hash_sha256_init(&hash);
        constexpr std::string_view domain="vj-package-construction-plan/v1";
        crypto_hash_sha256_update(&hash,reinterpret_cast<const unsigned char*>(domain.data()),domain.size());
        crypto_hash_sha256_update(&hash,package.package.digest.data(),package.package.digest.size());
        std::unordered_map<CheckedGlobalId,std::pair<CheckedGlobalRole,std::uint32_t>,CheckedGlobalIdHash> global_roles;
        for (const auto index:package.units) {
            if (index>=plan.units.size() || package_units[index] ||
                plan.units[index].module_owner.package!=package.package) {
                error="source publication changes package construction ownership";return {};
            }
            package_units[index]=true;
            const auto& unit=plan.units[index];
            crypto_hash_sha256_update(&hash,unit.identity.digest.data(),unit.identity.digest.size());
            for (const auto& binding:unit.global_bindings) {
                if (binding.role == CheckedGlobalRole::Definition && binding.id.package != package.package) {
                    error="source publication has a global role outside its owner boundary";return {};
                }
                const auto [found,inserted]=global_roles.emplace(binding.id,std::pair{binding.role,index});
                if (!inserted && found->second.first != binding.role) {
                    if (found->second.first == CheckedGlobalRole::Definition && binding.role == CheckedGlobalRole::Import) continue;
                    if (found->second.first == CheckedGlobalRole::Import && binding.role == CheckedGlobalRole::Definition) {
                        found->second = {binding.role,index};
                    } else { error="source publication has conflicting global owner roles";return {}; }
                }
                if (!inserted && binding.role==CheckedGlobalRole::Definition && found->second.second!=index) {
                    error="source publication repeats a global definition owner";return {};
                }
            }
        }
        std::vector<CheckedGlobalBinding> global_bindings;
        for (const auto& [id,owner]:global_roles) global_bindings.push_back({id,owner.first});
        std::sort(global_bindings.begin(),global_bindings.end(),[](const auto& left,const auto& right) {
            if (left.id.package.digest!=right.id.package.digest) return left.id.package.digest<right.id.package.digest;
            if (left.id.symbol!=right.id.symbol) return left.id.symbol<right.id.symbol;
            return static_cast<unsigned>(left.role)<static_cast<unsigned>(right.role);
        });
        if (global_bindings!=package.global_bindings) {
            error="source publication changes package global owner bindings";return {};
        }
        for (const auto& binding:global_bindings) {
            crypto_hash_sha256_update(&hash,binding.id.package.digest.data(),binding.id.package.digest.size());
            std::array<unsigned char,8> symbol{};
            for (unsigned byte=0;byte<8;++byte) symbol[byte]=static_cast<unsigned char>(binding.id.symbol>>(byte*8));
            crypto_hash_sha256_update(&hash,symbol.data(),symbol.size());
            const auto role=static_cast<unsigned char>(binding.role);
            crypto_hash_sha256_update(&hash,&role,1);
        }
        std::array<std::uint8_t,32> expected{};crypto_hash_sha256_final(&hash,expected.data());
        if (expected!=package.identity) {error="source publication changes package construction digest";return {};
        }
    }
    if (std::find(package_units.begin(),package_units.end(),false)!=package_units.end()) {
        error="source publication omits a sealed package construction unit";return {};
    }
    const auto schedule=catalog->initialization_->schedule(catalog->initialization_root_,error);
    if (!schedule || !plan.order.matches_initializers(std::span<const CheckedFunctionId>{*schedule})) {
        if (error.empty()) error="source publication changes its derived module schedule";
        return {};
    }
    std::unordered_set<CheckedFunctionId,CheckedFunctionIdHash> initializers;
    std::unordered_set<CheckedFunctionId,CheckedFunctionIdHash> functions;
    for (std::size_t i=0;i<sources.size();++i) {
        const auto& source=sources[i];const auto& unit=plan.units[i];
        if (!source || unit.catalog!=catalog || !unit.instances ||
            !catalog->matches(*catalog->graph_,unit.instances) ||
            !source->lowering_context_ || source->lowering_context_->instances!=unit.instances ||
            source->construction_identity()!=std::optional{unit.identity} ||
            source->module_owner()!=std::optional{unit.module_owner} || !source->source_function_catalog_) {
            error="source publication changes its retained construction owner";return {};
        }
        const auto ids=source->semantic_function_identities();
        if (unit.functions.size()>ids.size()) {error="source publication loses named callable membership";return {};}
        for (std::size_t j=0;j<unit.functions.size();++j)
            if (unit.functions[j]>=catalog->functions_.size() || catalog->provider_instances_[unit.functions[j]] ||
                ids[j]!=catalog->functions_[unit.functions[j]] ||
                !functions.insert(ids[j]).second) {
                error="source publication changes a sealed callable identity";return {};
            }
        const auto actual=source->initializers_snapshot();
        if (actual.size()!=unit.initializers.size()) {error="source publication changes initializer membership";return {};}
        for (std::size_t j=0;j<actual.size();++j) {
            const auto index=unit.initializers[j];
            if (index>=catalog->initializers_.size() || actual[j]>=ids.size() ||
                ids[actual[j]]!=catalog->initializers_[index] ||
                !initializers.insert(ids[actual[j]]).second ||
                *catalog->module_owner(catalog->initializer_definitions_[index]->declaration)!=unit.module_owner) {
                error="source publication changes sealed initializer ownership";return {};
            }
        }
    }
    if (initializers.size()!=catalog->initializers_.size() ||
        !checked_constructed_function_coverage(catalog->functions_,catalog->provider_instances_,functions)) {
        error="source publication omits sealed callable or initializer declarations";return {};
    }
    // The dependency owner used during planning must be the same retained
    // input at publication; a lookalike table/layout is not a capability.
    if (catalog->external_ && (!storage_sources || std::none_of(storage_sources->begin(),storage_sources->end(),
            [&](const auto& retained) {return retained.program==catalog->external_;}))) {
        error="source publication loses its admitted provider owner";return {};
    }
    for (const auto& source:sources)
        if (!storage_sources || std::none_of(storage_sources->begin(),storage_sources->end(),
                [&](const auto& retained) {return retained.program==source;})) {
            error="source publication loses a retained construction unit";return {};
        }
    auto complete=std::make_shared<CheckedLinkedProgramMetadata>(metadata);
    if (complete->module_initialization()) {error="source construction cannot replace existing graph authority";return {};}
    for (const auto& row:catalog->initialization_->modules()) {
        if (!complete->contains_package(row.owner.package) && !complete->add_package(row.owner.package,error)) return {};
        if (!complete->add_module_owner(row.owner,error)) return {};
    }
    auto binding=std::shared_ptr<const CheckedModuleInitializationBinding>(new CheckedModuleInitializationBinding(
        *catalog->initialization_,catalog->initialization_root_,catalog->entry_,complete->body_order()));
    if (!binding->matches_metadata(*complete,error)) return {};
    complete->module_initialization_=binding;
    return publish_linked_storage(packages,*complete,error,profile,PublicationTier::Baseline,
        std::move(storage_sources),&plan.order,std::move(binding),{},
        std::move(type_path_relocations));
}

} // namespace vj::engine::cpp
