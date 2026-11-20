#pragma once

#include "vj/checked_function_parameters.hpp"
#include "vj/checked_callable_declaration.hpp"
#include "vj/checked_execution_instances.hpp"
#include "vj/semantic_body_store.hpp"
#include "vj/checked_body_catalogue_codec.hpp"
#include "vj/checked_body_image_capture.hpp"
#include "vj/checked_source_owner.hpp"
#include "vj/package_compilation.hpp"
#include "../../../../src/module/package_manifest.hpp"
#include "vj/type_substitution_graph.hpp"
#include "vj/checked_parameter_environment.hpp"
#include "vj/type_checker.hpp"
#include "vj/semantic/call_candidate.hpp"
#include "require.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
#include <unistd.h>

inline void applied_nominal_type_identity() {
    Arena arena, restored_arena;
    arena_init(&arena, 8192);
    arena_init(&restored_arena, 8192);
    TypeContext types{}, restored{};
    VJ_TEST_REQUIRE(type_context_init(&types, &arena));
    VJ_TEST_REQUIRE(type_context_init(&restored, &restored_arena));
    // Module paths and argument arrays outlive both contexts in this fixture.
    const auto application = [](TypeContext& context, const char* module, size_t offset,
                                Type** arguments, size_t count) {
        Type* result = type_struct(&context, "Box", 3, nullptr, 0);
        VJ_TEST_REQUIRE(result);
        result->as.structure.defining_module_path = module;
        result->as.structure.declaration_offset = offset;
        result->as.structure.has_declaration_offset = true;
        result->as.structure.applied_args = arguments;
        result->as.structure.applied_arg_count = count;
        return result;
    };
    Type* numbers[] = {type_int(&types)};
    Type* strings[] = {type_string(&types)};
    Type* restored_numbers[] = {type_int(&restored)};
    const char restored_path[] = "/nominal/first.vj";
    Type* number_box = application(types, "/nominal/first.vj", 7, numbers, 1);
    Type* string_box = application(types, "/nominal/first.vj", 7, strings, 1);
    Type* restored_box = application(restored, restored_path, 7, restored_numbers, 1);
    Type* foreign_box = application(types, "/nominal/second.vj", 7, numbers, 1);
    Type* shadow_box = application(types, "/nominal/first.vj", 70, numbers, 1);
    VJ_TEST_REQUIRE(type_equal(number_box, restored_box));
    VJ_TEST_REQUIRE(type_satisfies_constraint(&types, number_box, restored_box));
    VJ_TEST_REQUIRE(!type_equal(number_box, string_box));
    VJ_TEST_REQUIRE(!type_compatible(string_box, number_box));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, number_box, string_box));
    VJ_TEST_REQUIRE(!type_equal(number_box, foreign_box));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, number_box, foreign_box));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, number_box, shadow_box));

    Type* nested_numbers[] = {number_box};
    Type* nested_strings[] = {string_box};
    Type* nested_restored[] = {restored_box};
    Type* nested = application(types, "/nominal/first.vj", 7, nested_numbers, 1);
    Type* wrong_nested = application(types, "/nominal/first.vj", 7, nested_strings, 1);
    Type* same_nested = application(restored, "/nominal/first.vj", 7, nested_restored, 1);
    VJ_TEST_REQUIRE(type_equal(nested, same_nested));
    VJ_TEST_REQUIRE(!type_equal(nested, wrong_nested));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, nested, wrong_nested));

    Type* alias = type_alias(&types, "NumberBox", 9, number_box, nullptr, 0);
    VJ_TEST_REQUIRE(alias && type_equal(alias, restored_box));
    VJ_TEST_REQUIRE(!type_equal(alias, string_box));
    Type* nullable_number = type_nullable(&types, number_box);
    Type* nullable_string = type_nullable(&types, string_box);
    Type* nullable_restored = type_nullable(&restored, restored_box);
    VJ_TEST_REQUIRE(type_equal(nullable_number, nullable_restored));
    VJ_TEST_REQUIRE(!type_equal(nullable_number, number_box));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, nullable_number, number_box));
    VJ_TEST_REQUIRE(type_satisfies_constraint(&types, nullable_number, nullable_restored));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, nullable_number, nullable_string));
    Type* nullable_alias = type_nullable(&types, alias);
    VJ_TEST_REQUIRE(type_equal(nullable_alias, nullable_restored));
    VJ_TEST_REQUIRE(!type_equal(nullable_alias, number_box));
    vj::semantic::CheckedParameterEnvironment no_assumptions({});
    VJ_TEST_REQUIRE(!no_assumptions.satisfies(&types, nullable_alias, number_box));
    VJ_TEST_REQUIRE(no_assumptions.satisfies(&types, nullable_alias, nullable_restored));
    VJ_TEST_REQUIRE(no_assumptions.satisfies(&types, nullable_number, nullable_alias));
    VJ_TEST_REQUIRE(type_satisfies_constraint(&types, nullable_number, nullable_alias));
    Type* alias_arguments[] = {nullable_alias};
    Type* nullable_arguments[] = {nullable_restored};
    Type* alias_box = application(types, "/nominal/first.vj", 7, alias_arguments, 1);
    Type* nullable_box = application(restored, restored_path, 7, nullable_arguments, 1);
    VJ_TEST_REQUIRE(type_equal(alias_box, nullable_box));
    VJ_TEST_REQUIRE(!type_equal(alias_box, nested));
    Type* constant_alias = type_const(&types, alias);
    VJ_TEST_REQUIRE(type_equal(constant_alias, type_const(&restored, restored_box)));
    VJ_TEST_REQUIRE(!type_equal(constant_alias, number_box));
    Type alias_cycle = *alias;
    alias_cycle.as.alias.aliased_type = &alias_cycle;
    VJ_TEST_REQUIRE(!type_equal(&alias_cycle, &alias_cycle));
    Type recursive_left{}, recursive_right{};
    recursive_left.kind = recursive_right.kind = TypeKind::TYPE_UNION;
    Type* left_members[] = {&recursive_left, type_string(&types)};
    Type* right_members[] = {&recursive_right, type_string(&restored)};
    recursive_left.as.union_type.variants = left_members;
    recursive_right.as.union_type.variants = right_members;
    recursive_left.as.union_type.variant_count = recursive_right.as.union_type.variant_count = 2;
    VJ_TEST_REQUIRE(type_equal(&recursive_left, &recursive_right));
    right_members[1] = type_int(&restored);
    VJ_TEST_REQUIRE(!type_equal(&recursive_left, &recursive_right));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, type_string(&types), &recursive_left));
    Type interface_source{}, interface_target{};
    interface_source.kind = interface_target.kind = TypeKind::TYPE_INTERFACE;
    Type* bases[] = {&interface_source};
    interface_source.as.interface_type.base_interfaces = bases;
    interface_source.as.interface_type.base_count = 1;
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, &interface_source, &interface_target));
    bases[0] = &interface_target;
    VJ_TEST_REQUIRE(type_satisfies_constraint(&types, &interface_source, &interface_target));
    Type malformed_interface = interface_source;
    malformed_interface.as.interface_type.base_interfaces = nullptr;
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, &malformed_interface, &malformed_interface));
    malformed_interface.as.interface_type.base_interfaces = bases;
    malformed_interface.as.interface_type.base_count = (1u << 20) + 1;
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, &malformed_interface, &malformed_interface));
    Type* missing_base[] = {nullptr};
    malformed_interface.as.interface_type.base_interfaces = missing_base;
    malformed_interface.as.interface_type.base_count = 1;
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, &malformed_interface, &malformed_interface));

    Type* bare = application(types, "/nominal/first.vj", 7, nullptr, 0);
    VJ_TEST_REQUIRE(!type_equal(bare, number_box));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, bare, number_box));
    Type malformed = *number_box;
    malformed.as.structure.applied_args = nullptr;
    VJ_TEST_REQUIRE(!type_equal(&malformed, number_box));
    VJ_TEST_REQUIRE(!type_equal(&malformed, &malformed));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, &malformed, &malformed));
    Type* missing[] = {nullptr};
    malformed.as.structure.applied_args = missing;
    VJ_TEST_REQUIRE(!type_equal(&malformed, number_box));
    malformed.as.structure.applied_args = numbers;
    malformed.as.structure.applied_arg_count = (1u << 20) + 1;
    VJ_TEST_REQUIRE(!type_equal(&malformed, &malformed));
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, &malformed, &malformed));

    TypeChecker checker{};
    VJ_TEST_REQUIRE(type_checker_init(&checker, &types, nullptr, &arena));
    TypeParam parameter{"U", 1, string_box, nullptr};
    Type* variable = type_var_new(&types, "U");
    Type* binders[] = {variable};
    Type* values[] = {variable};
    Type* signature = type_function_generic(&types, &parameter, 1, values, 1, variable, false);
    VJ_TEST_REQUIRE(vj::semantic::bind_function_parameter_variables(types, *signature, binders));
    vj::semantic::CallCandidateArgument valid[] = {{.type = string_box}};
    vj::semantic::CallCandidateArgument invalid[] = {{.type = number_box}};
    Type* right[] = {string_box};
    Type* wrong[] = {number_box};
    VJ_TEST_REQUIRE(vj::semantic::probe_call_candidate(&checker, signature, valid, right).status ==
                   vj::semantic::CallCandidateStatus::Applicable);
    VJ_TEST_REQUIRE(vj::semantic::probe_call_candidate(&checker, signature, invalid, wrong).status ==
                   vj::semantic::CallCandidateStatus::Inapplicable);
    VJ_TEST_REQUIRE(signature->as.function.type_params[0].constraint == string_box);
    signature->as.function.type_params[0].constraint = number_box;
    Type* nullable_actual[] = {nullable_alias};
    vj::semantic::CallCandidateArgument nullable_value[] = {{.type = nullable_alias}};
    VJ_TEST_REQUIRE(vj::semantic::probe_call_candidate(&checker, signature, nullable_value, nullable_actual).status ==
                   vj::semantic::CallCandidateStatus::Inapplicable);
    signature->as.function.type_params[0].constraint = nullable_alias;
    VJ_TEST_REQUIRE(vj::semantic::probe_call_candidate(&checker, signature, nullable_value, nullable_actual).status ==
                   vj::semantic::CallCandidateStatus::Applicable);
    const std::array nullable_fact{vj::semantic::CheckedParameterBound{variable, nullable_alias}};
    vj::semantic::CheckedParameterEnvironment nullable_environment(nullable_fact);
    VJ_TEST_REQUIRE(nullable_environment.satisfies(&types, variable, nullable_restored));
    VJ_TEST_REQUIRE(!nullable_environment.satisfies(&types, variable, number_box));
    VJ_TEST_REQUIRE(type_checker_error_count(&checker) == 0);
    type_checker_destroy(&checker);
    type_context_destroy(&restored);
    type_context_destroy(&types);
    arena_destroy_contents(&restored_arena);
    arena_destroy_contents(&arena);
}

inline void dependent_generic_call_completion() {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    VJ_TEST_REQUIRE(type_context_init(&types, &arena));
    TypeChecker checker{};
    VJ_TEST_REQUIRE(type_checker_init(&checker, &types, nullptr, &arena));
    Type* variables[] = {type_var_new(&types, "A"), type_var_new(&types, "B")};
    TypeParam parameters[2]{};
    parameters[0].name = "A"; parameters[0].name_length = 1;
    parameters[1].name = "B"; parameters[1].name_length = 1;
    parameters[1].constraint = variables[0];
    Type* values[] = {variables[1]};
    auto* signature = type_function_generic(&types, parameters, 2, values, 1, variables[1], false);
    VJ_TEST_REQUIRE(vj::semantic::bind_function_parameter_variables(types, *signature, variables));
    vj::semantic::CallCandidateArgument text[] = {{.type = type_string(&types)}};
    Type* valid[] = {type_string(&types), type_string(&types)};
    Type* invalid[] = {type_int(&types), type_string(&types)};
    VJ_TEST_REQUIRE(vj::semantic::probe_call_candidate(&checker, signature, text, valid).status ==
           vj::semantic::CallCandidateStatus::Applicable);
    VJ_TEST_REQUIRE(vj::semantic::probe_call_candidate(&checker, signature, text, invalid).status ==
           vj::semantic::CallCandidateStatus::Inapplicable);
    VJ_TEST_REQUIRE(signature->as.function.type_params[1].constraint == variables[0]);

    parameters[1].constraint = nullptr;
    parameters[1].default_type = variables[0];
    auto* defaults = type_function_generic(&types, parameters, 2, nullptr, 0, variables[1], false);
    VJ_TEST_REQUIRE(vj::semantic::bind_function_parameter_variables(types, *defaults, variables));
    Type* explicit_first[] = {type_string(&types)};
    auto completed = vj::semantic::probe_call_candidate(&checker, defaults, {}, explicit_first);
    VJ_TEST_REQUIRE(completed.status == vj::semantic::CallCandidateStatus::Applicable);
    VJ_TEST_REQUIRE(type_equal(type_function_return(completed.signature), type_string(&types)));
    VJ_TEST_REQUIRE(completed.generic_argument_count == 2);
    VJ_TEST_REQUIRE(type_equal(completed.generic_arguments[1], type_string(&types)));
    VJ_TEST_REQUIRE(defaults->as.function.type_params[1].default_type == variables[0]);

    // A caller variable with the same spelling retains its separate owner.
    Type* caller = type_var_new(&types, "A");
    Type* caller_argument[] = {caller};
    completed = vj::semantic::probe_call_candidate(&checker, defaults, {}, caller_argument);
    VJ_TEST_REQUIRE(completed.status == vj::semantic::CallCandidateStatus::Applicable);
    VJ_TEST_REQUIRE(type_function_return(completed.signature) == caller);

    parameters[0].default_type = variables[1];
    auto* cyclic = type_function_generic(&types, parameters, 2, nullptr, 0, variables[1], false);
    VJ_TEST_REQUIRE(vj::semantic::bind_function_parameter_variables(types, *cyclic, variables));
    VJ_TEST_REQUIRE(vj::semantic::probe_call_candidate(&checker, cyclic, {}).status ==
           vj::semantic::CallCandidateStatus::Inapplicable);
    parameters[0].default_type = nullptr;
    parameters[1].default_type = nullptr;
    parameters[1].constraint = type_error(&types);
    auto* erroneous = type_function_generic(&types, parameters, 2, values, 1, variables[1], false);
    VJ_TEST_REQUIRE(vj::semantic::bind_function_parameter_variables(types, *erroneous, variables));
    VJ_TEST_REQUIRE(vj::semantic::probe_call_candidate(&checker, erroneous, text, valid).status ==
           vj::semantic::CallCandidateStatus::Inapplicable);
    VJ_TEST_REQUIRE(!type_satisfies_constraint(&types, type_int(&types), type_error(&types)));
    VJ_TEST_REQUIRE(type_checker_error_count(&checker) == 0);
    type_checker_destroy(&checker);
    arena_destroy_contents(&arena);
}

inline void generic_signature_parameters_survive_semantic_transport() {
    applied_nominal_type_identity();
    dependent_generic_call_completion();
    using namespace vj::semantic;
    {
        auto* arena=arena_create(4096);VJ_TEST_REQUIRE(arena);
        TypeContext context{};VJ_TEST_REQUIRE(::type_context_init(&context,arena));
        auto* first=::type_var_new(&context,"T");auto* other=::type_var_new(&context,"T");
        auto* text=::type_string(&context);auto* number=::type_int(&context);
        const std::array facts{CheckedParameterBound{first,text}};
        CheckedParameterEnvironment environment(facts);
        VJ_TEST_REQUIRE(environment.satisfies(&context,first,text));
        VJ_TEST_REQUIRE(!environment.satisfies(&context,other,text));
        VJ_TEST_REQUIRE(!environment.satisfies(&context,first,number));
        VJ_TEST_REQUIRE(!environment.satisfies(&context,::type_nullable(&context,first),text));
        VJ_TEST_REQUIRE(environment.satisfies(&context,first,::type_nullable(&context,text)));
        const std::array cyclic{CheckedParameterBound{first,other},CheckedParameterBound{other,first}};
        VJ_TEST_REQUIRE(!CheckedParameterEnvironment(cyclic).satisfies(&context,first,text));
        const std::array conflicting{CheckedParameterBound{first,text},CheckedParameterBound{first,number}};
        VJ_TEST_REQUIRE(!CheckedParameterEnvironment(conflicting).valid());
        Type cyclic_target{};cyclic_target.kind=TypeKind::TYPE_UNION;
        Type* cycle_children[]{&cyclic_target};
        cyclic_target.as.union_type.variants=cycle_children;cyclic_target.as.union_type.variant_count=1;
        VJ_TEST_REQUIRE(!environment.satisfies(&context,first,&cyclic_target));
        cyclic_target.as.union_type.variants=nullptr;
        VJ_TEST_REQUIRE(!environment.satisfies(&context,first,&cyclic_target));
        std::vector<Type> deep(300);std::vector<Type*> edges(deep.size());
        for(std::size_t i=0;i<deep.size();++i) {
            deep[i].kind=TypeKind::TYPE_UNION;deep[i].as.union_type.variant_count=1;
            edges[i]=i+1<deep.size()?&deep[i+1]:text;deep[i].as.union_type.variants=&edges[i];
        }
        VJ_TEST_REQUIRE(!environment.satisfies(&context,first,&deep[0]));
        TypeParam parameter{"Value",5,text,nullptr};
        auto* generic=::type_struct_generic(&context,"Bounded",7,nullptr,0,&parameter,1);
        Type* arguments[]{first};
        VJ_TEST_REQUIRE(!::type_is_error(vj::semantic::type_instantiate(&context,generic,arguments,1,facts)));
        VJ_TEST_REQUIRE(::type_is_error(vj::semantic::type_instantiate(&context,generic,arguments,1)));
        Type* concrete[]{text};
        VJ_TEST_REQUIRE(!::type_is_error(vj::semantic::type_instantiate(&context,generic,concrete,1)));
        VJ_TEST_REQUIRE(::type_is_error(vj::semantic::type_instantiate(&context,generic,arguments,1)));
        ::type_context_destroy(&context);arena_destroy(arena);
        std::cout<<"checked parameter environment: exact identities, nullable bounds, cycles, conflicts and cache isolation pass\n";
    }
    namespace fs = std::filesystem;
    struct Fixture {
        fs::path root = fs::temp_directory_path() / ("vj-signature-variables-" +
            std::to_string(getpid()) + "-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        Fixture() { VJ_TEST_REQUIRE(fs::create_directory(root)); root = fs::canonical(root); }
        ~Fixture() { std::error_code error; fs::remove_all(root, error); }
        void write(const char* name, const std::string& text) {
            std::ofstream file(root / name, std::ios::binary); file << text; VJ_TEST_REQUIRE(file.good());
        }
    } fixture;
    fixture.write("vj.json", "{\"manifestVersion\":1,\"name\":\"signatureVariables\",\"version\":\"1.0.0\","
        "\"entry\":\"entry.vj\",\"exports\":{\".\":\"dependency.vj\"}}");
    fixture.write("dependency.vj",
        "export func choose<T, U>(left: T, right: U) -> T { return left; }\n"
        "export func phantom<T>() -> int { return 2; }\n"
        "export func first() -> int { return choose<int, int>(1, 2); }\n"
        "export func second() -> int { return 2; }\n"
        "export func nullable<T>(input: T, suffix: string = \"ok\") -> string? { return null; }\n");
    const std::string entry = "import dependency from \"./dependency.vj\"; "
        "func main() -> int { return dependency.choose<int, string>(2, \"ok\"); }";
    fixture.write("entry.vj", entry);
    std::string error;
    auto source = CheckedSourceOwner::check(entry, (fixture.root / "entry.vj").string(), error);
    if (!source) std::cerr << error << '\n';
    VJ_TEST_REQUIRE(source);
    auto* source_loader = static_cast<VJModuleLoader*>(source->graph().nodes()[0].analyzer->module_loader);
    VJ_TEST_REQUIRE(source_loader);
    const auto root = fixture.root.string();
    source_loader->config.project_root = root.c_str();
    const auto* source_module = module_loader_get_semantic_ready_module(source_loader,
        (fixture.root / "dependency.vj").c_str());
    VJ_TEST_REQUIRE(source_module && source_module->semantic_symbol_table);
    const auto* source_choose = symbol_table_lookup(static_cast<SymbolTable*>(source_module->semantic_symbol_table), "choose");
    VJ_TEST_REQUIRE(source_choose && function_parameter_variables_valid(source_choose->type->as.function));
    VJ_TEST_REQUIRE(source_choose->type->as.function.type_params[0].ordinal == 0 &&
                    source_choose->type->as.function.type_params[1].ordinal == 1);
    // Source and decoded declarations publish the same binder contract, even
    // for a phantom parameter with no occurrence in the callable signature.
    const std::array<const char*, 5> callable_names{"choose", "phantom", "first", "second", "nullable"};
    const std::array<std::size_t, 5> own_counts{2, 1, 0, 0, 1};
    for (std::size_t i = 0; i < callable_names.size(); ++i) {
        const auto* binding = symbol_table_lookup(static_cast<SymbolTable*>(source_module->semantic_symbol_table), callable_names[i]);
        VJ_TEST_REQUIRE(binding);
        const auto admitted = vj::engine::cpp::CheckedCallableDeclaration::admit(*binding, &source->graph(), error);
        if (!admitted) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(admitted && admitted->signature() == binding->type &&
            admitted->own_count() == own_counts[i] && admitted->parameters().size() == own_counts[i]);
        for (std::size_t j = 0; j < own_counts[i]; ++j)
            VJ_TEST_REQUIRE(binding->type->as.function.type_params[j].ordinal == j);
        for (std::size_t j = 0; j < own_counts[i]; ++j)
            VJ_TEST_REQUIRE(admitted->parameters()[j] == binding->type->as.function.type_param_variables[j]);
    }
    VJ_TEST_REQUIRE(!vj::engine::cpp::CheckedCallableDeclaration::admit(*source_choose, nullptr, error));
    VJ_TEST_REQUIRE(error.find("admitted checked owner") != std::string::npos);
    {
        Symbol alias = *source_choose; Type signature = *source_choose->type; alias.type = &signature;
        Type boolean{}; boolean.kind = TypeKind::TYPE_BOOL;
        signature.as.function.return_type = &boolean;
        VJ_TEST_REQUIRE(!vj::engine::cpp::CheckedCallableDeclaration::admit(alias, &source->graph(), error));
        VJ_TEST_REQUIRE(error.find("source signature") != std::string::npos);
        signature = *source_choose->type;
        Type* reordered[]{signature.as.function.type_param_variables[1], signature.as.function.type_param_variables[0]};
        signature.as.function.type_param_variables = reordered;
        VJ_TEST_REQUIRE(!vj::engine::cpp::CheckedCallableDeclaration::admit(alias, &source->graph(), error));
        VJ_TEST_REQUIRE(error.find("source binder") != std::string::npos);
    }
    struct Restored {
        Arena* arena = arena_create(65536);
        TypeContext types{};
        VJModuleLoader* loader = nullptr;
        explicit Restored(const char* root) {
            VJ_TEST_REQUIRE(arena && type_context_init(&types, arena));
            VJModuleResolverConfig config{}; config.project_root = root;
            config.allow_relative = true; config.allow_absolute = true;
            loader = module_loader_create(arena, &config); VJ_TEST_REQUIRE(loader);
        }
        ~Restored() { module_loader_free(loader); type_context_destroy(&types); arena_destroy(arena); }
    };
    const auto pack = fixture.root / "interface.vjsi";
    const std::string producer(64, 'a'), fingerprint(64, 'b');
    VJ_TEST_REQUIRE(module_semantic_pack_write(source_loader, pack.c_str(), producer.c_str(),
        fingerprint.c_str(), VJSemanticPackKind::APPLICATION));
    {
        Restored restored(root.c_str());
        auto* original_block = restored.arena->current;
        const auto original_used = original_block->used;
        const auto original_types = restored.types.type_count;
        const auto expected_kind = VJSemanticPackKind::INSTALLED_DEPENDENCIES;
        VJSemanticPackLoadOutcome outcome = VJSemanticPackLoadOutcome::LOADED;
        VJ_TEST_REQUIRE(!module_semantic_pack_load_for_entry(
            restored.loader, &restored.types, pack.c_str(), fingerprint.c_str(),
            nullptr, nullptr, nullptr, nullptr, &outcome, &expected_kind));
        VJ_TEST_REQUIRE(outcome == VJSemanticPackLoadOutcome::INVALID_ARTIFACT);
        VJ_TEST_REQUIRE(restored.arena->current == original_block && original_block->used == original_used &&
                        restored.types.type_count == original_types &&
                        restored.loader->cache->module_count == 0 &&
                        restored.loader->semantic_pack_owners == nullptr);
    }
    // A compiler host ID attached to an ordinary source declaration cannot
    // turn its template into an intrinsic or bypass declaration admission.
    auto* forged_host = const_cast<Symbol*>(source_choose);
    const auto saved_host_identity = forged_host->compiler_host_identity;
    const auto saved_host_owner = forged_host->definition_owner;
    forged_host->compiler_host_identity = static_cast<std::uint32_t>(VJCompilerHostIdentity::ClockUnixSeconds);
    forged_host->definition_owner = nullptr;
    const auto forged_pack = fixture.root / "forgedHost.vjsi";
    VJ_TEST_REQUIRE(!module_semantic_pack_write(source_loader, forged_pack.c_str(), producer.c_str(),
        fingerprint.c_str(), VJSemanticPackKind::APPLICATION));
    forged_host->definition_owner = const_cast<VJModule*>(source_module);
    VJ_TEST_REQUIRE(!module_semantic_pack_write(source_loader, forged_pack.c_str(), producer.c_str(),
        fingerprint.c_str(), VJSemanticPackKind::APPLICATION));
    const auto saved_host_name = forged_host->name;
    const auto saved_host_path = forged_host->module_path;
    const auto saved_host_flags = forged_host->flags;
    const auto saved_host_declaration = forged_host->declaration;
    const auto saved_host_effects = forged_host->function_effects;
    forged_host->name = "_vjClockUnixSeconds";
    forged_host->module_path = "std.clock";
    forged_host->flags |= SYMBOL_FLAG_BUILTIN;
    forged_host->declaration = nullptr;
    VJ_TEST_REQUIRE(!module_semantic_pack_write(source_loader, forged_pack.c_str(), producer.c_str(),
        fingerprint.c_str(), VJSemanticPackKind::APPLICATION));
    forged_host->function_effects ^= VJ_FUNCTION_EFFECT_ASYNC;
    VJ_TEST_REQUIRE(!module_semantic_pack_write(source_loader, forged_pack.c_str(), producer.c_str(),
        fingerprint.c_str(), VJSemanticPackKind::APPLICATION));
    forged_host->name = saved_host_name; forged_host->module_path = saved_host_path;
    forged_host->flags = saved_host_flags; forged_host->declaration = saved_host_declaration;
    forged_host->function_effects = saved_host_effects;
    forged_host->compiler_host_identity = saved_host_identity;
    forged_host->definition_owner = saved_host_owner;
    std::cout << "ordinary semantic body hosts: four forged intrinsic/builtin facts reject before publication\n";
    std::ifstream file(pack, std::ios::binary);
    const std::vector<unsigned char> original{std::istreambuf_iterator<char>(file), {}};
    VJ_TEST_REQUIRE(!file.bad() && original.size() > 28);
    const auto admit_package_callables = [&](const VJModule& module) {
        auto* table = static_cast<SymbolTable*>(module.semantic_symbol_table);
        for (std::size_t i = 0; i < callable_names.size(); ++i) {
            auto* binding = symbol_table_lookup(table, callable_names[i]); VJ_TEST_REQUIRE(binding && binding->declaration);
            const auto saved_count = binding->declaration->as.func.type_param_count;
            binding->declaration->as.func.type_param_count = SIZE_MAX;
            auto admitted = vj::engine::cpp::CheckedCallableDeclaration::admit(*binding, nullptr, error);
            binding->declaration->as.func.type_param_count = saved_count;
            if (!admitted) std::cerr << error << '\n';
            VJ_TEST_REQUIRE(admitted && admitted->signature() == binding->type &&
                admitted->own_count() == own_counts[i] && admitted->parameters().size() == own_counts[i]);
            for (std::size_t j = 0; j < own_counts[i]; ++j)
                VJ_TEST_REQUIRE(binding->type->as.function.type_params[j].ordinal == j);
            for (std::size_t j = 0; j < own_counts[i]; ++j)
                VJ_TEST_REQUIRE(admitted->parameters()[j] == binding->type->as.function.type_param_variables[j]);
        }
    };
    std::optional<vj::semantic::body_image::Catalogue> retained_bodies;
    {
        Restored restored(root.c_str());
        VJ_TEST_REQUIRE(module_semantic_pack_load(restored.loader, &restored.types, pack.c_str(), fingerprint.c_str()));
        const auto* module = module_loader_get_semantic_ready_module(restored.loader, (fixture.root / "dependency.vj").c_str());
        VJ_TEST_REQUIRE(module && module->semantic_symbol_table && !module->semantic_analyzer);
        VJ_TEST_REQUIRE(module->checked_body_store && module->checked_body_store->catalogue.bodies.size() == 5);
        admit_package_callables(*module);
        {
            auto* binding = symbol_table_lookup(static_cast<SymbolTable*>(module->semantic_symbol_table), "choose");
            VJ_TEST_REQUIRE(binding);
            Symbol copied = *binding;
            VJ_TEST_REQUIRE(!vj::engine::cpp::CheckedCallableDeclaration::admit(copied, nullptr, error));
            VJ_TEST_REQUIRE(error.find("package membership") != std::string::npos);
            const auto* original_store = module->checked_body_store;
            const auto declaration_ref = original_store->declarations.at(binding->declaration);
            const auto symbol_ref = original_store->symbols.at(binding);
            for (unsigned mutation = 0; mutation < 8; ++mutation) {
                auto bad = *original_store;
                auto& d = bad.catalogue.declarations[declaration_ref.value-1];
                if (mutation == 0) bad.catalogue.symbols[symbol_ref.value-1].declaration = {};
                if (mutation == 1) d.own_parameter_count = 1;
                if (mutation == 2) d.parameters[1] = d.parameters[0];
                if (mutation == 3) std::swap(d.parameters[0], d.parameters[1]);
                if (mutation == 4) d.parameters[0] = {bad.catalogue.universe.types + 1};
                if (mutation == 5) d.signature = {};
                if (mutation == 6) {
                    auto bindings = std::make_shared<SemanticBodyBindings>(*bad.bindings);
                    bindings->types[d.parameters[0].value-1] = type_int(&restored.types);
                    bad.bindings = std::move(bindings);
                }
                if (mutation == 7) bad.bindings.reset();
                const_cast<VJModule*>(module)->checked_body_store = &bad;
                const auto rejected = vj::engine::cpp::CheckedCallableDeclaration::admit(*binding, nullptr, error);
                const_cast<VJModule*>(module)->checked_body_store = original_store;
                VJ_TEST_REQUIRE(!rejected && !error.empty());
            }
        }
        {
            // Prime a canonical declaration, then discover a distinct alias.
            // Legal equal signatures pass; copied package bindings must not gain
            // authority from an existing declaration cache entry.
            const std::string collector_text = "func echo<T>(input: T) -> T { return input; } "
                "func main() -> int { return echo<int>(42); }";
            auto checked = CheckedSourceOwner::check(collector_text, (fixture.root / "collector.vj").string(), error);
            VJ_TEST_REQUIRE(checked);
            auto* analyzer = const_cast<SemanticAnalyzer*>(checked->graph().nodes()[0].analyzer);
            const auto* entry_symbol = symbol_table_lookup(analyzer->symbol_table, "main");
            const auto* echo = symbol_table_lookup(analyzer->symbol_table, "echo");
            const auto* packed = symbol_table_lookup(static_cast<SymbolTable*>(module->semantic_symbol_table), "choose");
            VJ_TEST_REQUIRE(entry_symbol && echo && packed);
            auto& summary = analyzer->checked_body_summaries.at(&entry_symbol->declaration->as.func);
            auto call = std::find_if(summary.expression_structures.begin(), summary.expression_structures.end(),
                [](const auto& value) { return value.kind == ASTExprType::EXPR_CALL; });
            VJ_TEST_REQUIRE(call != summary.expression_structures.end());
            Symbol alias = *echo; Type equal_signature = *echo->type; alias.type = &equal_signature;
            VJ_TEST_REQUIRE(alias.type != echo->type && type_equal(alias.type, echo->type));
            call->call_target = &alias;
            const Symbol* source_definitions[]{entry_symbol, echo};
            const Symbol* source_public[]{echo};
            vj::engine::cpp::CheckedExecutionInstances source_instances(&checked->graph(), error);
            VJ_TEST_REQUIRE(source_instances.collect(source_definitions, *entry_symbol, {}, nullptr, source_public));
            VJ_TEST_REQUIRE(source_instances.functions.size() == 2 &&
                source_instances.functions[1]->arguments.size() == 1);
            Symbol copied = *packed; call->call_target = &copied;
            const Symbol* package_definitions[]{entry_symbol, packed};
            const Symbol* package_public[]{packed};
            vj::engine::cpp::CheckedExecutionInstances package_instances(&checked->graph(), error);
            VJ_TEST_REQUIRE(!package_instances.collect(package_definitions, *entry_symbol, {}, nullptr, package_public));
            VJ_TEST_REQUIRE(error.find("authenticated package membership") != std::string::npos);
        }
        retained_bodies = module->checked_body_store->catalogue;
        VJ_TEST_REQUIRE(module->checked_body_store->bindings &&
            module->checked_body_store->bindings->types.size() == retained_bodies->universe.types);
        for (const auto& image : retained_bodies->bodies) {
            VJ_TEST_REQUIRE(image.universe == retained_bodies->universe);
            const auto& declaration = retained_bodies->declarations[image.entry.owner.value-1];
            const auto* function_type = module->checked_body_store->bindings->types[declaration.signature.value-1];
            VJ_TEST_REQUIRE(function_type && function_type->kind == TypeKind::TYPE_FUNCTION);
            VJ_TEST_REQUIRE(declaration.own_parameter_count == function_type->as.function.type_param_count);
        }
        auto* table = static_cast<SymbolTable*>(module->semantic_symbol_table);
        const auto* choose = symbol_table_lookup(table, "choose");
        const auto* phantom = symbol_table_lookup(table, "phantom");
        const auto* nullable = symbol_table_lookup(table, "nullable");
        VJ_TEST_REQUIRE(choose && phantom && nullable);
        VJ_TEST_REQUIRE(function_parameter_variables_valid(nullable->type->as.function) &&
            nullable->type->as.function.type_param_count == 1 &&
            nullable->type->as.function.min_arity == 1 && nullable->type->as.function.param_count == 2 &&
            nullable->type->as.function.return_type->kind == TypeKind::TYPE_STRING &&
            (nullable->type->as.function.return_type->flags & static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE)));
        const auto& signature = choose->type->as.function;
        VJ_TEST_REQUIRE(function_parameter_variables_valid(signature) && signature.type_param_count == 2);
        VJ_TEST_REQUIRE(signature.param_types[0] == signature.type_param_variables[0] &&
            signature.param_types[1] == signature.type_param_variables[1] &&
            signature.return_type == signature.type_param_variables[0]);
        VJ_TEST_REQUIRE(signature.type_param_variables != source_choose->type->as.function.type_param_variables &&
            signature.type_param_variables[0] != source_choose->type->as.function.type_param_variables[0]);
        VJ_TEST_REQUIRE(function_parameter_variables_valid(phantom->type->as.function) &&
            phantom->type->as.function.type_param_count == 1 &&
            phantom->type->as.function.type_param_variables[0] != signature.type_param_variables[0] &&
            phantom->type->as.function.type_param_variables[0] != signature.type_param_variables[1]);
        std::array<Type*, 2> variables{signature.type_param_variables[0], signature.type_param_variables[1]};
        VJ_TEST_REQUIRE(bind_function_parameter_variables(restored.types, *choose->type, variables));
        const auto* retained = signature.type_param_variables;
        for (auto invalid : {std::array<Type*, 2>{variables[0], variables[0]},
                            std::array<Type*, 2>{type_int(&restored.types), variables[1]},
                            std::array<Type*, 2>{nullptr, variables[1]},
                            std::array<Type*, 2>{variables[1], variables[0]}}) {
            VJ_TEST_REQUIRE(!bind_function_parameter_variables(restored.types, *choose->type, invalid));
            VJ_TEST_REQUIRE(signature.type_param_variables == retained);
        }
        VJ_TEST_REQUIRE(!bind_function_parameter_variables(restored.types, *choose->type, {variables.data(), 1}));
        const Type* keys[]{variables[0], variables[1]};
        Type* values[]{type_int(&restored.types), type_string(&restored.types)};
        const auto* substitution = type_substitution_for_variables(&restored.types, keys, values, 2);
        VJ_TEST_REQUIRE(substitution);
        TypeSubstitutionGraph graph(restored.types, *substitution);
        const auto* concrete = graph.resolve(choose->type);
        VJ_TEST_REQUIRE(concrete && concrete->as.function.param_types[0] == values[0] &&
            concrete->as.function.param_types[1] == values[1] && concrete->as.function.return_type == values[0]);
        VJ_TEST_REQUIRE(concrete->as.function.type_param_variables == retained);
    }

    source.reset();
    {
        Restored restored(root.c_str());
        VJ_TEST_REQUIRE(module_semantic_pack_load(restored.loader, &restored.types, pack.c_str(), fingerprint.c_str()));
        const auto* module = module_loader_get_semantic_ready_module(restored.loader, (fixture.root / "dependency.vj").c_str());
        VJ_TEST_REQUIRE(module && module->checked_body_store &&
            module->checked_body_store->catalogue == *retained_bodies);
        admit_package_callables(*module);
        auto* intrinsic = module_loader_load(restored.loader, "intrinsic.clock", (fixture.root / "dependency.vj").c_str());
        VJ_TEST_REQUIRE(intrinsic && module_is_body_complete_owner(intrinsic));
        VJ_TEST_REQUIRE(module_compiler_intrinsic_owner(intrinsic));
        {
            const auto* original_source = intrinsic->source;
            std::string altered(original_source, intrinsic->source_length);
            VJ_TEST_REQUIRE(!altered.empty()); altered[0] ^= 1;
            intrinsic->source = altered.data();
            const bool forged = module_compiler_intrinsic_owner(intrinsic) != nullptr;
            intrinsic->source = original_source;
            VJ_TEST_REQUIRE(!forged && module_compiler_intrinsic_owner(intrinsic));
        }
        std::string generation;
        VJ_TEST_REQUIRE(module_loader_checked_context_identity(restored.loader, intrinsic, generation, error));
        const auto* original_store = module->checked_body_store;
        auto with_capability = *original_store;
        auto capability_bindings = std::make_shared<SemanticBodyBindings>(*with_capability.bindings);
        capability_bindings->module_paths.emplace("intrinsic.clock", intrinsic->resolved_path);
        with_capability.bindings = capability_bindings;
        with_capability.dependencies.push_back({"intrinsic.clock", generation});
        // This declaration-pack fixture has real retained bodies but no program
        // aggregate. Supply only the synthetic paired-owner precondition for
        // this publication unit control; ordinary CLI gates prove real pairing.
        const std::string paired_path = (fixture.root / "unitPairedOwner.vjp").string();
        auto* capability_module = const_cast<VJModule*>(module);
        struct RestorePackAuthority {
            VJModule* module;
            VJSemanticPackOwnership ownership;
            const char* path;
            ~RestorePackAuthority() {
                module->semantic_pack_ownership = ownership;
                module->semantic_pack_owner_path = path;
            }
        } restore_authority{capability_module, capability_module->semantic_pack_ownership,
                            capability_module->semantic_pack_owner_path};
        capability_module->semantic_pack_ownership = VJSemanticPackOwnership::MODULE_BYTECODE_ARTIFACT;
        capability_module->semantic_pack_owner_path = paired_path.c_str();
        VJ_TEST_REQUIRE(original_store->manifest && original_store->manifest->name == "signatureVariables");
        const auto seal_namespace = [&](const SemanticBodyStore& store) {
            struct RestoreStore {
                VJModule* module;
                const SemanticBodyStore* saved;
                ~RestoreStore() { module->checked_body_store = saved; }
            } restore_store{capability_module, capability_module->checked_body_store};
            capability_module->checked_body_store = &store;
            vj::PackageTypedProduct candidate;
            VJ_TEST_REQUIRE(candidate.publish_external_module(module->resolved_path, capability_module));
            const bool sealed = candidate.seal(restored.loader, (fixture.root / "entry.vj").string());
            VJ_TEST_REQUIRE(sealed == candidate.sealed());
            if (sealed) VJ_TEST_REQUIRE(candidate.packages().size() == 1 &&
                candidate.packages()[0].name == "signatureVariables");
            return sealed;
        };
        VJ_TEST_REQUIRE(seal_namespace(*original_store));
        auto lost_manifest = *original_store;
        lost_manifest.manifest.reset();
        VJ_TEST_REQUIRE(!seal_namespace(lost_manifest));
        auto altered_manifest = std::make_shared<VjPackageManifest>(*original_store->manifest);
        auto altered_store = *original_store;
        altered_store.manifest = altered_manifest;
        altered_manifest->source_bytes += ' ';
        VJ_TEST_REQUIRE(!seal_namespace(altered_store));
        altered_manifest->source_bytes = original_store->manifest->source_bytes;
        altered_manifest->source_path += ".other";
        VJ_TEST_REQUIRE(!seal_namespace(altered_store));
        std::cout << "packed manifest namespace: retained snapshot survives admission session; lost, altered-byte and altered-path snapshots reject before sealing\n";
        const auto publish = [&](const char* name) {
            auto* mutable_module = const_cast<VJModule*>(module);
            mutable_module->checked_body_store = &with_capability;
            const bool result = module_semantic_pack_write(restored.loader, (fixture.root / name).c_str(),
                producer.c_str(), fingerprint.c_str(), VJSemanticPackKind::APPLICATION);
            mutable_module->checked_body_store = original_store;
            return result;
        };
        VJ_TEST_REQUIRE(publish("capabilityValid.vjsi"));
        with_capability.dependencies.back().generation[0] = generation[0] == 'a' ? 'b' : 'a';
        VJ_TEST_REQUIRE(!publish("capabilityWrongGeneration.vjsi"));
        VJ_TEST_REQUIRE(!fs::exists(fixture.root / "capabilityWrongGeneration.vjsi"));
        std::cout << "compiler capability dependencies: exact registered source accepted, altered source and wrong retained generation rejected before publication\n";
    }
    std::cout << "ordinary semantic body pack: five real generic/phantom/nullable/ordinary bodies retained after source and loader destruction\n";
    std::cout << "callable declaration admission: five source and five decoded contracts survive metadata poisoning and producer destruction; nine membership/signature/binder controls reject\n";
    std::cout << "callable declaration cache: equal signature alias accepted; copied package symbol rejected after canonical cache admission; graphless source and source signature/binder retargets rejected\n";

    // Parse only this fixture's type forms. Reauthenticate mutations so envelope
    // failure cannot substitute for binder admission failure.
    struct Cursor {
        const std::vector<unsigned char>& bytes; size_t at = 28;
        uint32_t number(size_t width = 4) {
            VJ_TEST_REQUIRE(at <= bytes.size() && width <= bytes.size() - at);
            uint32_t value = 0;
            for (size_t i = 0; i < width; ++i) value |= uint32_t(bytes[at++]) << (8 * i);
            return value;
        }
        void skip(size_t count) { VJ_TEST_REQUIRE(at <= bytes.size() && count <= bytes.size() - at); at += count; }
        void string() { const auto size = number(); skip(size); }
    } cursor{original};
    cursor.string(); cursor.skip(16); cursor.skip(1); cursor.string(); cursor.string();
    const auto type_count = cursor.number();
    std::vector<TypeKind> kinds;
    std::vector<size_t> origins(type_count, SIZE_MAX);
    struct Binder { size_t count_offset; size_t references; uint32_t count; };
    std::vector<Binder> binders;
    for (uint32_t index = 0; index < type_count; ++index) {
        const auto kind = static_cast<TypeKind>(cursor.number(1)); cursor.skip(8);
        kinds.push_back(kind);
        if (kind == TypeKind::TYPE_FUNCTION) {
            const auto arguments = cursor.number(); cursor.skip(arguments * 4); cursor.skip(9);
            const auto parameters = cursor.number();
            // A serialized type parameter carries its checked ordinal after the
            // name and constraint/reference fields. Keep this fixture cursor in
            // lockstep with the semantic-pack wire format; skipping the legacy
            // eight-byte payload misaligns the following type kinds.
            for (uint32_t i = 0; i < parameters; ++i) { cursor.string(); cursor.skip(12); }
            const auto count_offset = cursor.at; const auto count = cursor.number();
            binders.push_back({count_offset, cursor.at, count}); cursor.skip(count * 4);
        } else if (kind == TypeKind::TYPE_VAR) {
            cursor.skip(8); cursor.string(); origins[index] = cursor.at; cursor.skip(4);
        } else VJ_TEST_REQUIRE(kind == TypeKind::TYPE_INT || kind == TypeKind::TYPE_STRING || kind == TypeKind::TYPE_NULL);
    }
    Cursor module_cursor{original}; module_cursor.at = cursor.at;
    VJ_TEST_REQUIRE(module_cursor.number() == 1);
    module_cursor.string(); module_cursor.string(); module_cursor.skip(24);
    for (unsigned i = 0; i < 6; ++i) module_cursor.string();
    const auto body_length_offset = module_cursor.at;
    const auto body_size = module_cursor.number(); const auto body_start = module_cursor.at;
    VJ_TEST_REQUIRE(body_size <= original.size() - body_start && retained_bodies);
    const auto pair = std::find_if(binders.begin(), binders.end(), [](const auto& value) { return value.count == 2; });
    VJ_TEST_REQUIRE(pair != binders.end());
    const auto integer = std::find(kinds.begin(), kinds.end(), TypeKind::TYPE_INT);
    VJ_TEST_REQUIRE(integer != kinds.end());
    Cursor references{original}; references.at = pair->references;
    const auto first = references.number(), second = references.number();
    VJ_TEST_REQUIRE(first && first <= origins.size() && origins[first - 1] != SIZE_MAX && second != first);
    const auto put = [](std::vector<unsigned char>& bytes, size_t at, uint64_t value, size_t width) {
        VJ_TEST_REQUIRE(at <= bytes.size() && width <= bytes.size() - at);
        for (size_t i = 0; i < width; ++i) bytes[at + i] = static_cast<unsigned char>(value >> (8 * i));
    };
    for (unsigned mutation = 0; mutation != 8; ++mutation) {
        auto bytes = original;
        if (mutation == 0) put(bytes, pair->count_offset, 1, 4);
        if (mutation == 1) put(bytes, pair->references, 0, 4);
        if (mutation == 2) put(bytes, pair->references, type_count + 1, 4);
        if (mutation == 3) std::copy_n(bytes.begin() + pair->references, 4, bytes.begin() + pair->references + 4);
        if (mutation == 4) {
            put(bytes, pair->count_offset, 0, 4);
            bytes.erase(bytes.begin() + pair->references, bytes.begin() + pair->references + pair->count * 4);
        }
        if (mutation == 5) put(bytes, pair->references, 1 + std::distance(kinds.begin(), integer), 4);
        if (mutation == 6) put(bytes, origins[first - 1], second, 4);
        if (mutation == 7) put(bytes, 8, 17, 4);
        uint64_t hash = 1469598103934665603ULL;
        for (size_t i = 28; i < bytes.size(); ++i) { hash ^= bytes[i]; hash *= 1099511628211ULL; }
        put(bytes, 12, hash, 8); put(bytes, 20, bytes.size() - 28, 8);
        const auto path = fixture.root / ("invalid" + std::to_string(mutation) + ".vjsi");
        std::ofstream output(path, std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()), bytes.size()); output.close();
        VJ_TEST_REQUIRE(output.good());
        VJ_TEST_REQUIRE(module_semantic_pack_validate_aggregate(path.c_str()) ==
            (mutation == 7 ? VJSemanticPackAggregateValidation::INVALID_PACK :
                             VJSemanticPackAggregateValidation::NOT_REQUIRED));
        Restored restored(root.c_str());
        auto* original_block = restored.arena->current;
        const auto original_used = original_block->used;
        const auto original_types = restored.types.type_count;
        VJSemanticPackLoadOutcome load_outcome = VJSemanticPackLoadOutcome::LOADED;
        VJ_TEST_REQUIRE(!module_semantic_pack_load_for_entry(
            restored.loader, &restored.types, path.c_str(), fingerprint.c_str(),
            nullptr, nullptr, nullptr, nullptr, &load_outcome));
        VJ_TEST_REQUIRE(load_outcome == (mutation == 7
            ? VJSemanticPackLoadOutcome::INVALID_ARTIFACT
            : VJSemanticPackLoadOutcome::REJECTED));
        VJ_TEST_REQUIRE(restored.arena->current == original_block && original_block->used == original_used &&
                        restored.types.type_count == original_types);
        VJ_TEST_REQUIRE(restored.loader->cache->module_count == 0);
    }
    using namespace vj::semantic::body_image;
    const CatalogueSchema body_schema{source_schema, static_cast<std::uint32_t>(ASTDeclType::DECL_FUNCTION),
        static_cast<std::uint32_t>(ASTDeclType::DECL_VARIABLE), SYMBOL_MODULE, 4};
    const auto decoded_bodies = decode_catalogue(std::span(original).subspan(body_start, body_size),
        retained_bodies->universe, body_schema, error);
    VJ_TEST_REQUIRE(decoded_bodies && *decoded_bodies == *retained_bodies);
    for (unsigned mutation = 0; mutation < 3; ++mutation) {
        auto bad = *decoded_bodies;
        auto named = [&](const char* name) -> SymbolRow& {
            const auto found = std::find_if(bad.symbols.begin(), bad.symbols.end(),
                [&](const auto& symbol) { return symbol.name == name; });
            VJ_TEST_REQUIRE(found != bad.symbols.end()); return *found;
        };
        if (mutation == 0) named("choose").declaration = named("phantom").declaration;
        if (mutation == 1) named("first").declaration = named("second").declaration;
        if (mutation == 2) {
            const auto owner = named("phantom").declaration;
            const TypeRef wrong{static_cast<std::uint32_t>(1 + std::distance(kinds.begin(), integer))};
            bad.declarations[owner.value-1].parameters[0] = wrong;
            for (auto& image : bad.bodies) if (image.entry.owner == owner) image.entry.parameters[0] = wrong;
        }
        const auto encoded = encode_catalogue(bad, body_schema, error); VJ_TEST_REQUIRE(encoded);
        VJ_TEST_REQUIRE(decode_catalogue(*encoded, bad.universe, body_schema, error));
        auto bytes = original;
        bytes.erase(bytes.begin() + body_start, bytes.begin() + body_start + body_size);
        bytes.insert(bytes.begin() + body_start, encoded->begin(), encoded->end());
        put(bytes, body_length_offset, encoded->size(), 4);
        uint64_t hash = 1469598103934665603ULL;
        for (size_t i = 28; i < bytes.size(); ++i) { hash ^= bytes[i]; hash *= 1099511628211ULL; }
        put(bytes, 12, hash, 8); put(bytes, 20, bytes.size() - 28, 8);
        const auto path = fixture.root / ("invalidBody" + std::to_string(mutation) + ".vjsi");
        std::ofstream output(path, std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()), bytes.size()); output.close(); VJ_TEST_REQUIRE(output.good());
        VJ_TEST_REQUIRE(module_semantic_pack_validate_aggregate(path.c_str()) == VJSemanticPackAggregateValidation::NOT_REQUIRED);
        Restored restored(root.c_str());
        auto* original_block = restored.arena->current;
        const auto original_used = original_block->used;
        const auto original_types = restored.types.type_count;
        VJ_TEST_REQUIRE(!module_semantic_pack_load(restored.loader, &restored.types, path.c_str(), fingerprint.c_str()));
        VJ_TEST_REQUIRE(restored.arena->current == original_block && original_block->used == original_used &&
                        restored.types.type_count == original_types);
        VJ_TEST_REQUIRE(restored.loader->cache->module_count == 0 && restored.loader->semantic_pack_owners == nullptr);
    }
    std::cout << "ordinary semantic body admission: two declaration-edge retargets and non-variable binder reject under valid envelopes before publication\n";
    std::cout << "generic signature variables: canonical, phantom, nullable/default roundtrip, substitution and 8 authenticated malformed packs passed\n";
    {
        using namespace vj::engine::cpp;
        const std::string decoded_module =
            "enum Choice { Empty, Number(int), Other(int) } "
            "export func selected(value: Choice) -> int { match value { Choice::Number(n) => { return n; } _ => { return 0; } } return 0; } "
            "export func wrap<T>(value: T) -> T { let read: func() -> T = () => { return value; }; return read(); } "
            "export func increment(value: int) -> int { let add: func(int) -> int = (delta: int) => value + delta; return add(1); } "
            "export func main() -> int { if wrap<string>(\"yes\") != \"yes\" { return -1; } "
            "mut sum: int = 0; for index in 0..2 { sum = sum + index; } if sum != 1 { return -2; } "
            "if selected(Choice::Number(7)) != 7 { return -3; } return wrap<int>(20) + increment(20) + sum; }";
        fixture.write("dependency.vj", decoded_module);
        const std::string decoded_entry = "import dependency from \"./dependency.vj\"; func main() -> int { return dependency.main(); }";
        fixture.write("entry.vj", decoded_entry);
        auto producer_owner = CheckedSourceOwner::check(decoded_entry, (fixture.root / "entry.vj").string(), error);
        if (!producer_owner) std::cerr << error << '\n'; VJ_TEST_REQUIRE(producer_owner);
        auto* producer_loader = static_cast<VJModuleLoader*>(producer_owner->graph().nodes()[0].analyzer->module_loader);
        VJ_TEST_REQUIRE(producer_loader); producer_loader->config.project_root = root.c_str();
        const auto decoded_pack = fixture.root / "decoded.vjsi";
        VJ_TEST_REQUIRE(module_semantic_pack_write(producer_loader, decoded_pack.c_str(), producer.c_str(),
            fingerprint.c_str(), VJSemanticPackKind::APPLICATION));
        producer_owner.reset();
        // Application semantic packs validate filesystem/manifest witnesses.
        // Retain those inputs while destroying every producer AST/type owner.
        VJ_TEST_REQUIRE(fs::exists(fixture.root / "dependency.vj") && fs::exists(fixture.root / "entry.vj"));
        auto decoded_owner = std::make_shared<Restored>(root.c_str());
        VJ_TEST_REQUIRE(module_semantic_pack_load(decoded_owner->loader, &decoded_owner->types, decoded_pack.c_str(), fingerprint.c_str()));
        const auto* module = module_loader_get_semantic_ready_module(decoded_owner->loader, (fixture.root / "dependency.vj").c_str());
        VJ_TEST_REQUIRE(module && !module->semantic_analyzer && module->checked_body_store);
        auto* table = static_cast<SymbolTable*>(module->semantic_symbol_table);
        std::vector<const Symbol*> functions;
        for (const char* name : {"main", "wrap", "increment", "selected"}) {
            auto* binding = symbol_table_lookup(table, name); VJ_TEST_REQUIRE(binding && binding->declaration);
            // Only interface identity/name metadata remains. No execution union
            // or source declaration parameter count can supply decoded facts.
            auto& f = binding->declaration->as.func;
            f.body = nullptr; f.checked_formals = nullptr; f.checked_formal_count = 0;
            f.checked_formals_published = false; f.type_param_count = SIZE_MAX;
            f.is_async = !f.is_async; f.is_variadic = true; f.is_activity = true;
            functions.push_back(binding);
        }
        static_assert(!std::is_default_constructible_v<CheckedPackageBodyBindings> &&
            !std::is_copy_constructible_v<CheckedPackageBodyBindings> &&
            !std::is_move_constructible_v<CheckedPackageBodyBindings>);
        std::shared_ptr<const CheckedPackageBodyBindings> bindings;
        const auto main_body = materialize_checked_package_body(*functions[0], bindings, error);
        if (!main_body) std::cerr << error << '\n'; VJ_TEST_REQUIRE(main_body && bindings);
        {
            auto scope_owner=vj::semantic::CheckedSourceOwner::check("func main() -> int { return 0; }",
                (fixture.root/"scope.vj").string(),error);VJ_TEST_REQUIRE(scope_owner);
            auto first=CheckedPackageReferenceScope::admit(scope_owner->graph(),error);
            auto second=CheckedPackageReferenceScope::admit(scope_owner->graph(),error);VJ_TEST_REQUIRE(first && second && first!=second);
            std::shared_ptr<const CheckedPackageBodyBindings> scoped;
            VJ_TEST_REQUIRE(materialize_checked_package_body(*functions[0],scoped,error,first));
            VJ_TEST_REQUIRE(!materialize_checked_package_body(*functions[0],scoped,error,second));
            VJ_TEST_REQUIRE(error.find("another admitted store")!=std::string::npos);
            // A host first encountered by discovery must still root its canonical type.
            auto* host=symbol_table_lookup(scope_owner->graph().nodes()[0].analyzer->symbol_table,"assert");
            VJ_TEST_REQUIRE(host && host->compiler_host_identity);
            auto discovery_store=*module->checked_body_store;
            auto discovery_types=std::make_shared<vj::semantic::SemanticBodyBindings>(*discovery_store.bindings);
            discovery_types->types.push_back(host->type);discovery_store.bindings=discovery_types;
            vj::semantic::body_image::SymbolRow host_row;
            host_row.name=host->name;host_row.kind=SYMBOL_FUNCTION;
            host_row.type={static_cast<std::uint32_t>(discovery_types->types.size())};
            host_row.host_identity=host->compiler_host_identity;host_row.flags=host->flags;
            host_row.effects=host->function_effects;host_row.visibility=static_cast<std::uint32_t>(host->visibility);
            host_row.overload_index=host->overload_index;
            discovery_store.catalogue.symbols.push_back(host_row);
            discovery_store.catalogue.universe.symbols=static_cast<std::uint32_t>(discovery_store.catalogue.symbols.size());
            discovery_store.catalogue.universe.types=static_cast<std::uint32_t>(discovery_types->types.size());
            const auto main_ref=discovery_store.declarations.at(functions[0]->declaration);
            for(auto& image:discovery_store.catalogue.bodies) {
                image.universe=discovery_store.catalogue.universe;
                if(image.entry.owner==main_ref)
                    image.discovery_bindings.push_back({discovery_store.catalogue.universe.symbols});
            }
            const auto* prior=module->checked_body_store;
            const_cast<VJModule*>(module)->checked_body_store=&discovery_store;
            std::shared_ptr<const CheckedPackageBodyBindings> discovery_cache;
            const auto discovery_body=materialize_checked_package_body(*functions[0],discovery_cache,error,first);
            const_cast<VJModule*>(module)->checked_body_store=prior;
            VJ_TEST_REQUIRE(discovery_body &&
                std::find(discovery_body->discovery_bindings.begin(),discovery_body->discovery_bindings.end(),host)!=discovery_body->discovery_bindings.end() &&
                std::find(discovery_body->discovery_roots.begin(),discovery_body->discovery_roots.end(),host->type)!=discovery_body->discovery_roots.end());
            std::cout << "canonical host discovery: discovery-only binding retains exact compiler signature root\n";
            std::cout << "canonical package reference cache: equal rows cannot cross compiler scope identity\n";
        }
        const auto* original_store = module->checked_body_store;
        Symbol copied = *functions[0];
        VJ_TEST_REQUIRE(!materialize_checked_package_body(copied, bindings, error));
        VJ_TEST_REQUIRE(error.find("package membership") != std::string::npos);
        for (unsigned mutation = 0; mutation < 6; ++mutation) {
            auto bad = *original_store;
            const auto owner_ref = bad.declarations.at(functions[0]->declaration);
            auto body = std::find_if(bad.catalogue.bodies.begin(), bad.catalogue.bodies.end(),
                [&](const auto& item) { return item.entry.owner == owner_ref; });
            VJ_TEST_REQUIRE(body != bad.catalogue.bodies.end() && !body->expressions.empty());
            if (mutation == 0) { auto duplicate = *body; bad.catalogue.bodies.push_back(std::move(duplicate)); }
            if (mutation == 1) body->entry.statement = {static_cast<std::uint32_t>(body->statements.size())};
            if (mutation == 2) body->expressions[0].binding = {bad.catalogue.universe.symbols + 1};
            if (mutation == 3) bad.catalogue.bodies.erase(body);
            if (mutation == 4) body->hosts.push_back({UINT32_MAX, body->entry.signature});
            std::shared_ptr<const CheckedPackageBodyBindings> fresh;
            if (mutation == 5) fresh = bindings; // Equal rows cannot substitute a different store capability.
            const_cast<VJModule*>(module)->checked_body_store = &bad;
            const auto rejected = materialize_checked_package_body(*functions[0], fresh, error);
            const_cast<VJModule*>(module)->checked_body_store = original_store;
            VJ_TEST_REQUIRE(!rejected && !error.empty());
        }
        for (const auto identity : {VJCompilerHostIdentity::ClockUnixSeconds, VJCompilerHostIdentity::EnvironmentGeneration}) {
            auto bad = *original_store;
            auto row = std::find_if(bad.catalogue.symbols.begin(), bad.catalogue.symbols.end(),
                [](const auto& value) { return value.name == "main" && value.kind == SYMBOL_FUNCTION; });
            VJ_TEST_REQUIRE(row != bad.catalogue.symbols.end());
            row->host_identity = static_cast<std::uint32_t>(identity);
            std::shared_ptr<const CheckedPackageBodyBindings> fresh;
            const_cast<VJModule*>(module)->checked_body_store = &bad;
            const auto rejected = materialize_checked_package_body(*functions[0], fresh, error);
            const_cast<VJModule*>(module)->checked_body_store = original_store;
            VJ_TEST_REQUIRE(!rejected && error.find("authenticated compiler binding") != std::string::npos);
        }
        {
            auto bad = *original_store;
            auto row = std::find_if(bad.catalogue.symbols.begin(), bad.catalogue.symbols.end(),
                [](const auto& value) { return value.kind == SYMBOL_ENUM_MEMBER && value.name == "Choice::Number"; });
            VJ_TEST_REQUIRE(row != bad.catalogue.symbols.end());
            row->enum_discriminant = 2; // Other(int) has the same payload signature.
            std::shared_ptr<const CheckedPackageBodyBindings> fresh;
            const_cast<VJModule*>(module)->checked_body_store = &bad;
            const auto rejected = materialize_checked_package_body(*functions[0], fresh, error);
            const_cast<VJModule*>(module)->checked_body_store = original_store;
            VJ_TEST_REQUIRE(!rejected && !error.empty());
        }
        auto lowered = CheckedSourceProgram::lower(functions, *functions[0], error);
        if (!lowered) std::cerr << error << '\n'; VJ_TEST_REQUIRE(lowered);
        const auto instances = lowered->lowering_context()->instances;
        std::shared_ptr<const void> shared_metadata;
        std::shared_ptr<const CheckedTypedBody> closure_body, increment_body;
        for (const auto& instance : instances->functions) {
            const auto body = instances->typed_body_for(&instance->definition->declaration->as.func, error);
            VJ_TEST_REQUIRE(body && body->metadata_owner && !body->function_entry.root &&
                body->expression_index.empty() && body->statement_structure_index.empty() && body->lambda_structure_index.empty());
            if (!shared_metadata) shared_metadata = body->metadata_owner;
            VJ_TEST_REQUIRE(shared_metadata == body->metadata_owner);
            for (const auto& expression : body->expression_structures)
                VJ_TEST_REQUIRE(!expression.expression && !expression.lambda_identity);
            if (!body->discovery_lambdas.empty()) closure_body = body;
            if (instance->definition == functions[2]) increment_body = body;
        }
        VJ_TEST_REQUIRE(closure_body);
        for (unsigned mutation = 0; mutation < 3; ++mutation) {
            auto bad = *closure_body;
            if (mutation == 0) bad.discovery_lambdas[0].expression_index = UINT32_MAX;
            if (mutation == 1) {
                const auto other = std::find_if(bad.expressions.begin(), bad.expressions.end(),
                    [](const auto& e) { return e.kind != ASTExprType::EXPR_LAMBDA; });
                VJ_TEST_REQUIRE(other != bad.expressions.end());
                bad.discovery_lambdas[0].expression_index = static_cast<std::uint32_t>(other - bad.expressions.begin());
            }
            if (mutation == 2) bad.discovery_lambdas.push_back(bad.discovery_lambdas[0]);
            CheckedBodyDiscovery discovery; CheckedInstanceTypeView view;
            VJ_TEST_REQUIRE(!discovery.scan_body(bad, error, view) && !error.empty());
        }
        VJ_TEST_REQUIRE(increment_body && increment_body->discovery_lambdas.size() == 1);
        {
            CheckedExpressionCfg::LambdaIdentities wrong_owner;
            wrong_owner.emplace(CheckedLambdaIdentity{main_body.get(), increment_body->discovery_lambdas[0].expression_index}, 0);
            std::vector<VjCppScalarCfgCapture> captures;
            VJ_TEST_REQUIRE(!CheckedExpressionCfg::lower_function(*increment_body, *increment_body->function_entry.signature,
                error, nullptr, nullptr, nullptr, &wrong_owner, &captures));
            VJ_TEST_REQUIRE(error.find("closure lacks checked program ownership") != std::string::npos);
        }
        CheckedExpressionCfg::LambdaIdentities keys;
        keys.emplace(CheckedLambdaIdentity{main_body.get(), 0}, 7);
        VJ_TEST_REQUIRE(!keys.contains(CheckedLambdaIdentity{closure_body.get(), 0}));
        lowered->attach_source_generation(decoded_owner);
        auto published = std::move(*lowered).publish(error);
        if (!published) std::cerr << error << '\n'; VJ_TEST_REQUIRE(published);
        decoded_owner.reset();
        const auto code = CheckedComponentProgram::freeze(published, 4096, error);
        if (!code) std::cerr << error << '\n'; VJ_TEST_REQUIRE(code);
        const auto session = ComponentProductSession::create(code, 64, 65536, error); VJ_TEST_REQUIRE(session);
        const auto result = session->execute(error);
        if (!result) std::cerr << error << '\n';
        const auto scalar = result ? result->scalar(error) : std::nullopt;
        if (!scalar || scalar->bits != 42) std::cerr << "decoded checked result=" <<
            (scalar ? std::to_string(scalar->bits) : "none") << " diagnostic=" << error << '\n';
        VJ_TEST_REQUIRE(scalar && scalar->bits == 42 && session->close(error));
        std::cout << "decoded checked body execution: ordinary pack scalar/generic/string/loop/enum payload and two closure forms return42 after producer arena destruction; one shared metadata projection\n";
        std::cout << "decoded checked body rejection: seven package entry/reference/membership, two same-signature forged hosts and three indexed lambda controls reject; equal indices in different bodies remain distinct\n";
        std::cout << "decoded checked body identity: same-signature enum retarget and wrong-body lambda placement reject; projection cannot be forged or copied\n";
    }

}
