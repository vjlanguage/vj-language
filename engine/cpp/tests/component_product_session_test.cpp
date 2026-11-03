#include "vj/checked_source_construction.hpp"
#include "vj/checked_module_initialization.hpp"
#include "vj/checked_module_initialization_codec.hpp"
#include "../src/native_code_status.hpp"
#include <asmjit/a64.h>
#include "vj/component_product_session.hpp"
#include "vj/component_native_operations.hpp"
#include "vj/component_timer_service.hpp"
#include "vj/component_collection.hpp"
#include "vj/string_unicode.hpp"
#include "support/component_json_program.hpp"
#include "support/component_http_program.hpp"
#include "vj/checked_executable_body_jobs.hpp"
#include "vj/component_runtime_generation.hpp"
#include "vj/checked_typed_body.hpp"
#include "vj/checked_source_owner.hpp"
#include "vj/package_compilation.hpp"
#include "vj/checked_program_artifact.hpp"
#include "vj/checked_program_artifact_file.hpp"
#include "vj/checked_storage_unit_codec.hpp"
#include "vj/checked_function_construction.hpp"
#include "vj/checked_storage_unit_capture.hpp"
#include "vj/checked_optimized_generation.hpp"
#include "support/require.hpp"
#include "support/generic_signature_parameters.hpp"
#include "support/packed_dependencies.hpp"
#include "support/semantic_pack_transaction.hpp"
#include "support/semantic_pack_reload.hpp"
#include "support/checked_call_instantiation.hpp"
#include "support/checked_body_image.hpp"
#include "support/checked_body_catalogue.hpp"
#include "support/checked_callable_entry.hpp"
#include "support/host_linker_probe.hpp"
#include "support/component_environment_program.hpp"
#include "vj/runtime/env_file.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <initializer_list>
#include <mutex>
#include <thread>
#include <future>
#include <fstream>
#include <utility>
#include <vector>
#include <barrier>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace vj::engine::cpp;

template<class Owner>
static bool run_test_native(const Owner& code,std::uint32_t function,ComponentNativeFrame& frame,
    ComponentNativeCursor& cursor,ComponentNativeControl& control,std::string& error,
    ComponentNativeEntryTier tier=ComponentNativeEntryTier::Baseline){
    const auto plan=code->program()->function_plan(function,error);
    return plan && code->run(function,frame,cursor,control,error,tier,*plan);
}
void crypto_uuid_entropy_cache_tests();
static bool await_test_baseline(const std::shared_ptr<const ComponentExecutionTiers>& tiers,
                                std::string& error) {
    if (!tiers) { error="baseline test requires a tier owner"; return false; }
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    do {
        if (tiers->prepare_native_baseline(error)) return true;
        if (!error.empty()) return false;
        std::this_thread::yield();
    } while (std::chrono::steady_clock::now()<deadline);
    error="baseline publication did not complete before the test deadline";
    return false;
}
static void authenticated_reference_leaf_batches_preserve_validation() {
    struct BatchProbe final {
        unsigned singleCalls=0;
        unsigned batchCalls=0;
        static bool validate(void*,const CheckedValueLayouts&,std::uint32_t,
            VjValue value,std::string& error) {
            if(value.payload==11)return true;
            error="reference payload rejected";
            return false;
        }
        static bool validate_leaf(void* opaque,const CheckedValueLayouts& shapes,
            IRTypeKind,std::uint32_t shape,VjValue value,std::string& error) {
            auto& self=*static_cast<BatchProbe*>(opaque);
            ++self.singleCalls;
            if(shape>=shapes.graph().nodes().size()){
                error="reference shape rejected";
                return false;
            }
            return validate(opaque,shapes,shape,value,error);
        }
        static bool validate_batch(void* opaque,const CheckedValueLayouts& shapes,
            std::span<const std::uint64_t> words,
            std::span<const ComponentReferenceTransferLeaf> leaves,std::string& error) {
            auto& self=*static_cast<BatchProbe*>(opaque);
            ++self.batchCalls;
            for(const auto& leaf:leaves){
                if(leaf.source_offset>=words.size() || leaf.source_shape>=shapes.graph().nodes().size()){
                    error="reference leaf bounds rejected";
                    return false;
                }
                if(leaf.reference && words[leaf.source_offset]!=11){
                    error="reference payload rejected";
                    return false;
                }
                if(!leaf.reference && leaf.kind==IR_TYPE_I1 && words[leaf.source_offset]>1){
                    error="component Bool payload is invalid";
                    return false;
                }
            }
            return true;
        }
    };
    CheckedTypeNode stringType;stringType.kind=IR_TYPE_STRING;
    CheckedTypeNode boolType;boolType.kind=IR_TYPE_I1;
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({stringType,boolType},{0,1},error);
    VJ_TEST_REQUIRE(graph);
    auto built=CheckedValueLayouts::build(std::move(*graph),64,error);
    VJ_TEST_REQUIRE(built);
    auto shapes=std::make_shared<const CheckedValueLayouts>(std::move(*built));
    auto context=std::make_shared<BatchProbe>();
    const ComponentReferenceTransferLeaf leaves[]{
        {0,0,0,0,IR_TYPE_STRING,true},
        {1,1,1,1,IR_TYPE_I1,false}};
    const std::uint64_t validWords[]{11,1};
    const std::uint64_t invalidWords[]{12,2};
    ComponentReferenceOwner batched{7,9,context,BatchProbe::validate,
        BatchProbe::validate_leaf,BatchProbe::validate_batch};
    const bool batchAccepted=batched.validate_authenticated_leaves(*shapes,validWords,leaves,error);
    if(!batchAccepted)std::cerr<<"reference batch test fixture rejected its valid input: "<<error<<'\n';
    VJ_TEST_REQUIRE(batchAccepted&&error.empty());
    VJ_TEST_REQUIRE(context->batchCalls==1&&context->singleCalls==0);
    VJ_TEST_REQUIRE(!batched.validate_authenticated_leaves(*shapes,invalidWords,leaves,error));
    VJ_TEST_REQUIRE(error=="reference payload rejected"&&context->batchCalls==2&&context->singleCalls==0);
    error.clear();
    ComponentReferenceOwner legacy{7,9,context,BatchProbe::validate,BatchProbe::validate_leaf};
    VJ_TEST_REQUIRE(legacy.validate_authenticated_leaves(*shapes,validWords,
        std::span<const ComponentReferenceTransferLeaf>(leaves,1),error));
    VJ_TEST_REQUIRE(context->singleCalls==1&&context->batchCalls==2);
}
static void checked_exports_define_public_execution_roots() {
    struct Case final { const char* source; std::vector<std::string> names; };
    const Case cases[]{
        {"func helper() -> int { return 42; } export func leaf() -> int { return helper(); } "
         "func unused() -> int { return 9; } func main() -> int { return 0; }",
         {"helper", "leaf", "main"}},
        {"func hidden() -> int { return 42; } export { hidden as value }; "
         "func main() -> int { return 0; }", {"hidden", "main"}},
        {"export func pick(value: int) -> int { return value; } "
         "export func pick(value: string) -> string { return value; } "
         "func main() -> int { return 0; }", {"main", "pick", "pick"}},
        {"export func echo<T>(value: T) -> T { return value; } "
         "export func dynamic(value: any) -> any { return value; } "
         "func main() -> int { return 0; }", {"main"}},
        {"export struct Box<T> { value: T } "
         "impl<T> Box<T> { pub func constant() -> int { return 42; } } "
         "func main() -> int { return 0; }", {"main"}},
        {"export struct Box { value: int } "
         "impl Box { pub func constant() -> int { return 42; } "
         "func privateLeaf() -> int { return 7; } } "
         "func main() -> int { return 0; }", {"Box::constant", "main"}},
    };
    for (const auto& item : cases) {
        std::string error;
        auto compiler = vj::semantic::CheckedSourceOwner::check(item.source,
            std::filesystem::absolute("tests/publicExecutionRoots.vj").string(), error);
        if (!compiler) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(compiler);
        const auto* entry = symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table, "main");
        VJ_TEST_REQUIRE(entry);
        auto source = CheckedSourceProgram::lower_admitted_graph(compiler->graph(), *entry, error);
        if (!source) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(source);
        std::vector<std::string> names;
        for (const auto& origin : source->source_function_origins()) {
            VJ_TEST_REQUIRE(origin.kind == CheckedSourceProgram::SourceFunctionOrigin::Kind::Instance);
            VJ_TEST_REQUIRE(origin.definition && origin.definition->name);
            names.emplace_back(origin.definition->name);
        }
        std::sort(names.begin(), names.end());
        if (names != item.names) {
            std::cerr << "public root source: " << item.source << "\nobserved:";
            for (const auto& name : names) std::cerr << ' ' << name;
            std::cerr << '\n';
        }
        VJ_TEST_REQUIRE(names == item.names);
    }
    std::cout << "checked public execution roots: named exports, overloads, helpers, methods and template separation passed\n";
}
// Explicit test fixture layouts; production callers supply sealed compiler metadata.
static CheckedSourceProgram::StorageSource fixture_storage(CheckedPackageId id,
    std::array<std::uint8_t,32> fingerprint,std::shared_ptr<const CheckedSourceProgram> owner) {
    auto layout=owner->linked_metadata();
    if (!layout) {
        std::string error; auto value=std::make_shared<CheckedLinkedProgramMetadata>();
        VJ_TEST_REQUIRE(value->add_package(id,error));
        for (std::uint32_t slot=0;slot<owner->functions().size();++slot) VJ_TEST_REQUIRE(value->add_body({id,slot},error));
        value->set_primary_package(id,static_cast<std::uint32_t>(owner->functions().size())); layout=std::move(value);
    }
    return {fingerprint,std::move(owner),std::move(layout)};
}
static std::vector<CheckedProgramTablesLinker::StorageInput> fixture_storage_inputs(
    const std::vector<CheckedSourceProgram::StorageSource>& owners) {
    std::vector<CheckedProgramTablesLinker::StorageInput> inputs;
    for (const auto& owner : owners) inputs.push_back({&owner.program->owned_tables(),owner.layout->body_order()});
    return inputs;
}
static void artifact_acquisition_keeps_admitted_provider_identity() {
    std::string error;
    auto compiler = vj::semantic::CheckedSourceOwner::check(
        "func main() -> int { return 42; }",
        std::filesystem::absolute("tests/providerFileIdentity.vj").string(), error);
    VJ_TEST_REQUIRE(compiler);
    const auto* entry = symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table, "main");
    VJ_TEST_REQUIRE(entry);
    auto lowered = CheckedSourceProgram::lower_admitted_graph(compiler->graph(), *entry, error);
    VJ_TEST_REQUIRE(lowered);
    lowered->attach_source_generation(compiler);
    auto source = std::move(*lowered).publish(error);
    auto component = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(component);
    CheckedProgramArtifact::Digest producer{};
    const auto bytes = CheckedProgramArtifact::encode(*component, "original.vj", producer, {}, error);
    const auto replacement = CheckedProgramArtifact::encode(*component, "replacement.vj", producer, {}, error);
    VJ_TEST_REQUIRE(bytes && replacement && *bytes != *replacement);
    char name[] = "/tmp/vjProviderIdentityXXXXXX";
    const int descriptor = ::mkstemp(name);
    VJ_TEST_REQUIRE(descriptor >= 0 && ::close(descriptor) == 0);
    struct InputCleanup final { const char* path; ~InputCleanup() { ::unlink(path); } } cleanup{name};
    VJ_TEST_REQUIRE(write_checked_artifact_file(name, *bytes, error));
    const auto admitted = vj::checked_artifact_format::FileFingerprint::capture(*bytes);
    VJ_TEST_REQUIRE(read_checked_artifact_file(name, producer, {}, error, nullptr, nullptr, nullptr, &admitted));
    auto invalid = admitted;
    invalid.hash ^= 1;
    VJ_TEST_REQUIRE(!read_checked_artifact_file(name, producer, {}, error, nullptr, nullptr, nullptr, &invalid));
    VJ_TEST_REQUIRE(error == "checked executable provider differs from its admitted semantic interface");
    invalid = admitted;
    ++invalid.size;
    VJ_TEST_REQUIRE(!read_checked_artifact_file(name, producer, {}, error, nullptr, nullptr, nullptr, &invalid));
    VJ_TEST_REQUIRE(write_checked_artifact_file(name, *replacement, error));
    // This is a valid same-producer artifact. Producer/content checks alone
    // must not substitute it for the earlier semantic admission capability.
    VJ_TEST_REQUIRE(read_checked_artifact_file(name, producer, {}, error));
    VJ_TEST_REQUIRE(!read_checked_artifact_file(name, producer, {}, error, nullptr, nullptr, nullptr, &admitted));
    VJ_TEST_REQUIRE(error == "checked executable provider differs from its admitted semantic interface");
    const auto renewed = vj::checked_artifact_format::FileFingerprint::capture(*replacement);
    VJ_TEST_REQUIRE(read_checked_artifact_file(name, producer, {}, error, nullptr, nullptr, nullptr, &renewed));
    std::cout << "artifact acquisition: admitted exact file required across valid same-producer replacement\n";
}
static void external_instances_require_registered_use_aliases() {
    std::string error;
    const auto owner_path = std::filesystem::absolute("tests/providerAuthority.vj").string();
    VJModule canonical_owner{};
    canonical_owner.resolved_path = owner_path.c_str();
    auto compiler = vj::semantic::CheckedSourceOwner::check(
        "func leaf() -> int { return 42; } func main() -> int { return leaf(); }",
        std::filesystem::absolute("tests/providerAuthority.vj").string(), error);
    VJ_TEST_REQUIRE(compiler);
    const auto& graph = compiler->graph();
    auto* table = graph.nodes()[0].analyzer->symbol_table;
    const auto* entry = symbol_table_lookup(table, "main");
    auto* leaf = symbol_table_lookup(table, "leaf");
    VJ_TEST_REQUIRE(entry && leaf);
    // In-memory source checking has no loader-owned module. Supply one only
    // as test metadata to isolate the retired owner-spelling heuristics.
    leaf->definition_owner = &canonical_owner;
    const Symbol* definitions[]{entry};
    {
        std::unordered_map<const Symbol*, std::uint32_t> external{{leaf, 3}};
        CheckedExecutionInstances instances(&graph, error);
        VJ_TEST_REQUIRE(instances.collect(definitions, *entry, {}, &external));
        VJ_TEST_REQUIRE(error.empty());
    }
    for (unsigned authority = 0; authority < 3; ++authority) {
        Symbol unregistered = *leaf;
        VJModule unrelated_owner = *leaf->definition_owner;
        const auto unrelated_path = (std::filesystem::path("/unrelated/provider") /
            std::filesystem::path(leaf->definition_owner->resolved_path).filename()).string();
        if (authority >= 1) unregistered.declaration = nullptr;
        if (authority == 2) {
            unrelated_owner.resolved_path = unrelated_path.c_str();
            unregistered.definition_owner = &unrelated_owner;
        }
        std::unordered_map<const Symbol*, std::uint32_t> external{{&unregistered, 3}};
        CheckedExecutionInstances instances(&graph, error);
        error.clear();
        VJ_TEST_REQUIRE(!instances.collect(definitions, *entry, {}, &external));
        VJ_TEST_REQUIRE(error.find("external callable is absent from the authenticated package export index:") != std::string::npos);
    }
    std::cout << "external instances: exact checked use accepted; declaration/path/stem guesses rejected\n";
}
static void instance_type_snapshot_preserves_concrete_outputs() {
    const auto arena = std::unique_ptr<Arena, decltype(&arena_destroy)>(arena_create(4096), arena_destroy);
    TypeContext context{};
    VJ_TEST_REQUIRE(arena && type_context_init(&context, arena.get()));
    Type* variable = type_var_new(&context, "T");
    // An overlapping A->B, B->Int environment is not a concrete execution
    // instantiation and must be rejected before constructing its type view.
    const Type* invalid_arguments[]{variable, type_int(&context)};
    std::string admission_error;
    VJ_TEST_REQUIRE(!CheckedTypeGraph::capture_source(invalid_arguments, admission_error));
    VJ_TEST_REQUIRE(!admission_error.empty());
    Type* array = type_array(&context, variable, -1);
    Type* fixed_inner = type_array(&context, type_string(&context), -1);
    Type* fixed_outer = type_array(&context, fixed_inner, -1);
    TypeField fields[]{{"payload",7,variable,false,false},{"next",4,type_int(&context),false,false}};
    Type* node=type_struct(&context,"Node",4,fields,2);
    Type* next=type_pointer(&context,node,false);
    VJ_TEST_REQUIRE(node && next);
    node->as.structure.fields[1].type=next;
    Type* parameters[]{array,array,fixed_outer,node};
    Type* function = type_function(&context, parameters, 4, variable, false);
    CheckedInstanceTypeView::Argument argument{variable, type_int(&context)};
    CheckedInstanceTypeView view(context, std::span(&argument, 1));
    const Type* concrete_function = view.resolve(function);
    const Type* concrete_array = concrete_function?concrete_function->as.function.param_types[0]:nullptr;
    const Type* concrete_result = concrete_function?concrete_function->as.function.return_type:nullptr;
    VJ_TEST_REQUIRE(concrete_function && concrete_array && concrete_result);
    const auto snapshot = view.lowering_snapshot();
    VJ_TEST_REQUIRE(snapshot && snapshot->resolve(concrete_function) == concrete_function);
    VJ_TEST_REQUIRE(snapshot->resolve(concrete_array) == concrete_array);
    VJ_TEST_REQUIRE(snapshot->resolve(concrete_result) == concrete_result);
    VJ_TEST_REQUIRE(snapshot->resolve(fixed_inner)==fixed_inner && snapshot->resolve(fixed_outer)==fixed_outer);
    VJ_TEST_REQUIRE(concrete_function->as.function.param_types[0]==concrete_function->as.function.param_types[1]);
    const Type* concrete_node=concrete_function->as.function.param_types[3];
    const Type* concrete_next=concrete_node->as.structure.fields[1].type;
    VJ_TEST_REQUIRE(snapshot->resolve(node)==concrete_node && snapshot->resolve(concrete_next)==concrete_next);
    VJ_TEST_REQUIRE(concrete_next->as.pointer.pointee_type==concrete_node && concrete_node->as.structure.fields[0].type==type_int(&context));
    VJ_TEST_REQUIRE(snapshot->resolve(function) == concrete_function && !snapshot->failed());
    Type* unseen = type_pointer(&context, variable, false);
    VJ_TEST_REQUIRE(unseen && !snapshot->resolve(unseen) && snapshot->failed());
    CheckedInstanceTypeView::Argument nested_argument{variable,fixed_outer};
    CheckedInstanceTypeView nested(context,std::span(&nested_argument,1));
    const auto* nested_function=nested.resolve(function);
    const auto nested_snapshot=nested.lowering_snapshot();
    VJ_TEST_REQUIRE(nested_snapshot && nested_function->as.function.return_type==fixed_outer);
    VJ_TEST_REQUIRE(nested_snapshot->resolve(fixed_inner)==fixed_inner);
    CheckedInstanceTypeView retry(context,std::span(&argument,1));
    auto* retry_function=const_cast<Type*>(retry.resolve(function));
    const auto saved_result=retry_function->as.function.return_type;
    retry_function->as.function.return_type=nullptr;
    VJ_TEST_REQUIRE(!retry.lowering_snapshot());
    retry_function->as.function.return_type=saved_result;
    VJ_TEST_REQUIRE(retry.bind_body(std::make_shared<const CheckedTypedBody>()));
    VJ_TEST_REQUIRE(retry.lowering_snapshot() && !retry.failed());
    const Type* keys[]{variable};Type* values[]{type_int(&context)};
    TypeSubstitution environment{};environment.count=1;environment.parameter_variables=keys;environment.param_types=values;
    vj::semantic::TypeSubstitutionGraph graph(context,environment);
    VJ_TEST_REQUIRE(graph.resolve(array));
    std::unordered_map<const Type*,const Type*> conflicting{{array,type_string(&context)}};
    const auto before=conflicting;
    VJ_TEST_REQUIRE(!graph.capture_resolutions(conflicting) && conflicting==before);
    type_context_destroy(&context);
    std::cout << "instance snapshot: root-only, shared, unaffected and recursive output closure survives freezing; unseen source rejected\n";
    std::cout << "instance snapshot admission: replacement child closure retained; malformed capture retries without freezing; conflicting mapping rejects transactionally\n";
}
static void canonical_nominal_parameter_variables_are_distinct() {
    struct Fixture {
        std::filesystem::path root;
        Fixture() {char name[]="/tmp/vj-nominal-binders-XXXXXX";const auto* path=::mkdtemp(name);VJ_TEST_REQUIRE(path);root=std::filesystem::canonical(path);}
        ~Fixture() {std::error_code error;std::filesystem::remove_all(root,error);}
    } fixture;
    const std::string source="struct First<T> { value: T; func read(self: First<T>) -> T { return self.value; } } "
        "struct Second<T> { value: T; func read(self: Second<T>) -> T { return self.value; } } "
        "type Alias<T> = First<T> func main() -> int { return 0; }";
    {std::ofstream file(fixture.root/"vj.json");file<<R"({"manifestVersion":1,"name":"nominal-binders","version":"1.0.0","entry":"entry.vj","exports":{".":"entry.vj"}})";VJ_TEST_REQUIRE(file.good());}
    {std::ofstream file(fixture.root/"entry.vj");file<<source;VJ_TEST_REQUIRE(file.good());}
    std::string error;
    auto owner=vj::semantic::CheckedSourceOwner::check(source,(fixture.root/"entry.vj").string(),error);
    if (!owner) std::cerr<<error<<'\n';VJ_TEST_REQUIRE(owner);
    const auto* analyzer=owner->graph().nodes()[0].analyzer;
    const auto* first=symbol_table_lookup(analyzer->symbol_table,"First");
    const auto* second=symbol_table_lookup(analyzer->symbol_table,"Second");
    const auto* alias=symbol_table_lookup(analyzer->symbol_table,"Alias");
    VJ_TEST_REQUIRE(first && second && alias && first->declaration && second->declaration && alias->declaration);
    const auto* a=analyzer->declarations.parameter_variable(&first->declaration->as.struct_decl.type_params[0]);
    const auto* b=analyzer->declarations.parameter_variable(&second->declaration->as.struct_decl.type_params[0]);
    const auto* c=analyzer->declarations.parameter_variable(&alias->declaration->as.type_alias.type_params[0]);
    VJ_TEST_REQUIRE(a && b && c && a!=b && a!=c && b!=c);
    VJ_TEST_REQUIRE(a->as.var.origin==a && b->as.var.origin==b && c->as.var.origin==c);
    VJ_TEST_REQUIRE(first->type->as.structure.fields[0].type==a && second->type->as.structure.fields[0].type==b);
    const auto* first_read=symbol_table_lookup(analyzer->symbol_table,"First::read");
    const auto* second_read=symbol_table_lookup(analyzer->symbol_table,"Second::read");
    VJ_TEST_REQUIRE(first_read && second_read && first_read->type && second_read->type);
    VJ_TEST_REQUIRE(type_function_return(first_read->type)==a &&
        type_function_return(second_read->type)==b);
    VJ_TEST_REQUIRE(!symbol_table_lookup(analyzer->symbol_table,"T"));
    const std::string escaped="struct First<T> { value: T } func escaped() -> T { return 0; }";
    {std::ofstream file(fixture.root/"escaped.vj");file<<escaped;VJ_TEST_REQUIRE(file.good());}
    VJ_TEST_REQUIRE(!vj::semantic::CheckedSourceOwner::check(escaped,(fixture.root/"escaped.vj").string(),error));
    VJ_TEST_REQUIRE(error.find("Unknown return type")!=std::string::npos ||
        error.find("Undefined return type")!=std::string::npos);
    std::cout<<"checked method parameters: enclosing variables match exact signature owners; equal names stay distinct and cannot escape\n";
    VJ_TEST_REQUIRE(alias->type->kind==TypeKind::TYPE_ALIAS);
    const auto* aliased=alias->type->as.alias.aliased_type;
    VJ_TEST_REQUIRE(aliased && aliased->kind==TypeKind::TYPE_STRUCT && aliased->as.structure.fields[0].type==c);
    std::cout<<"nominal declaration binders: struct fields and alias body share exact declaration variables; equal spellings remain distinct\n";
}
static void canonical_type_optional_edges_are_checked() {
    const auto arena = std::unique_ptr<Arena, decltype(&arena_destroy)>(arena_create(4096), arena_destroy);
    TypeContext context{};
    VJ_TEST_REQUIRE(arena && type_context_init(&context, arena.get()));
    unsigned rejected_valid_cases = 0;
    for (unsigned mask = 0; mask < 4; ++mask) {
        Type* variable = type_var_new(&context, "T");
        TypeParam metadata{"T", 1, mask & 1 ? variable : nullptr,
                                      mask & 2 ? variable : nullptr};
        Type* arguments[]{variable};
        Type* source = type_function_generic(&context, &metadata, 1, arguments, 1, variable, false);
        VJ_TEST_REQUIRE(source && source->kind == TypeKind::TYPE_FUNCTION);
        const Type* keys[]{variable};
        Type* replacements[]{type_int(&context)};
        TypeSubstitution substitution{};
        substitution.count = 1;
        substitution.parameter_variables = keys;
        substitution.param_types = replacements;
        Type* result = type_substitute(&context, source, &substitution);
        if (!result || result->kind != TypeKind::TYPE_FUNCTION) {
            ++rejected_valid_cases;
            std::cerr << "valid optional parameter edges rejected: mask " << mask << '\n';
            continue;
        }
        VJ_TEST_REQUIRE(type_function_param(result, 0) == type_int(&context));
        VJ_TEST_REQUIRE(type_function_return(result) == type_int(&context));
        VJ_TEST_REQUIRE(result->as.function.type_param_count == 1);
        VJ_TEST_REQUIRE(result->as.function.type_params[0].constraint == (mask & 1 ? type_int(&context) : nullptr));
        VJ_TEST_REQUIRE(result->as.function.type_params[0].default_type == (mask & 2 ? type_int(&context) : nullptr));
        VJ_TEST_REQUIRE(source->as.function.param_types[0] == variable && source->as.function.return_type == variable);
        VJ_TEST_REQUIRE(source->as.function.type_params[0].constraint == metadata.constraint &&
                        source->as.function.type_params[0].default_type == metadata.default_type);
    }
    const char* names[]{"T"};
    size_t lengths[]{1};
    Type* replacements[]{type_int(&context)};
    const auto* substitution = type_substitution_create(&context, names, lengths, replacements, 1);
    VJ_TEST_REQUIRE(substitution);
    Type* parameters[]{type_int(&context)};
    // Present malformed metadata must fail preflight even if the requested
    // substitution does not affect this graph. This pointer is not read.
    auto* malformed = reinterpret_cast<Type*>(static_cast<std::uintptr_t>(1));
    bool malformed_rejected = true;
    for (unsigned field = 0; field < 2; ++field) {
        TypeParam invalid{"U", 1, field == 0 ? malformed : nullptr, field == 1 ? malformed : nullptr};
        Type* source = type_function_generic(&context, &invalid, 1, parameters, 1, type_int(&context), false);
        VJ_TEST_REQUIRE(source);
        malformed_rejected &= type_substitute(&context, source, substitution) == type_error(&context);
    }
    if (!malformed_rejected) std::cerr << "present malformed optional edge was admitted\n";
    TypeParam optional{"U", 1, nullptr, nullptr};
    Type* source = type_function_generic(&context, &optional, 1, parameters, 1, type_int(&context), false);
    VJ_TEST_REQUIRE(source);
    source->as.function.param_types[0] = nullptr;
    VJ_TEST_REQUIRE(type_substitute(&context, source, substitution) == type_error(&context));
    source = type_function_generic(&context, &optional, 1, parameters, 1, type_int(&context), false);
    VJ_TEST_REQUIRE(source);
    source->as.function.return_type = nullptr;
    VJ_TEST_REQUIRE(type_substitute(&context, source, substitution) == type_error(&context));

    Type* variable = type_var_new(&context, "T");
    TypeField fields[]{{"payload", 7, variable, false, false},
                       {"next", 4, type_int(&context), false, false}};
    Type* node = type_struct(&context, "Node", 4, fields, 2);
    VJ_TEST_REQUIRE(node);
    Type* next = type_pointer(&context, node, false);
    VJ_TEST_REQUIRE(next);
    node->as.structure.fields[1].type = next;
    TypeParam recursive{"T", 1, nullptr, node};
    Type* arguments[]{variable};
    source = type_function_generic(&context, &recursive, 1, arguments, 1, variable, false);
    VJ_TEST_REQUIRE(source);
    Type* folded = type_substitute(&context, source, substitution);
    VJ_TEST_REQUIRE(folded && folded->kind == TypeKind::TYPE_FUNCTION);
    Type* result_node = folded->as.function.type_params[0].default_type;
    VJ_TEST_REQUIRE(result_node && result_node != node && result_node->kind == TypeKind::TYPE_STRUCT);
    VJ_TEST_REQUIRE(result_node->as.structure.fields[0].type == type_int(&context));
    VJ_TEST_REQUIRE(result_node->as.structure.fields[1].type->as.pointer.pointee_type == result_node);
    VJ_TEST_REQUIRE(node->as.structure.fields[0].type == variable &&
                    node->as.structure.fields[1].type == next && next->as.pointer.pointee_type == node);
    type_context_destroy(&context);
    VJ_TEST_REQUIRE(rejected_valid_cases == 0 && malformed_rejected);
    std::cout << "canonical type substitution: four optional-edge combinations and malformed/required edges passed\n";
}
static std::uint64_t attribution_test_clock() { return 0; }
static void native_code_capacity_status_is_typed() {
    std::string error;
    VJ_TEST_REQUIRE(!native_code_error(asmjit::Error::kOk, "test", error) && error.empty());
    bool oom = false;
    try { (void)native_code_error(asmjit::Error::kOutOfMemory, "test", error); }
    catch (const std::bad_alloc&) { oom = true; }
    VJ_TEST_REQUIRE(oom && error.empty());
    VJ_TEST_REQUIRE(native_code_error(asmjit::Error::kInvalidState, "test", error) && !error.empty());
    const auto first_diagnostic = error;
    oom = false;
    try { (void)native_code_error(asmjit::Error::kOutOfMemory, "test", error); }
    catch (const std::bad_alloc&) { oom = true; }
    VJ_TEST_REQUIRE(oom && error == first_diagnostic);
    error.clear();
    NativeCodeErrorHandler handler(error, "test emitter");
    asmjit::CodeHolder code;
    // The test deliberately attaches an AArch64 emitter even on x86 hosts.
    // Keep the CodeHolder environment aligned with that emitter so the
    // error-handler contract is independent of host ISA.
    VJ_TEST_REQUIRE(code.init(asmjit::Environment(asmjit::Arch::kAArch64)) == asmjit::Error::kOk);
    asmjit::a64::Assembler emitter;
    emitter.set_error_handler(&handler);
    VJ_TEST_REQUIRE(code.attach(&emitter) == asmjit::Error::kOk);
    oom = false;
    try { (void)emitter.report_error(asmjit::Error::kOutOfMemory); }
    catch (const std::bad_alloc&) { oom = true; }
    VJ_TEST_REQUIRE(oom && error.empty());
    VJ_TEST_REQUIRE(emitter.report_error(asmjit::Error::kInvalidState) == asmjit::Error::kInvalidState);
    VJ_TEST_REQUIRE(!error.empty());
}
static void tier_attribution_records_actual_entry_and_committed_trace() {
    const auto file = std::unique_ptr<std::FILE, decltype(&std::fclose)>(std::tmpfile(), std::fclose);
    VJ_TEST_REQUIRE(file);
    ComponentCostProfile profile(file.get(), attribution_test_clock, 1);
    const std::string names[]{"f0"};
    profile.bind(names, 0);
    profile.record_native_run();
    profile.record_native_run(); // Setup without a catalog does not count as entry.
    profile.record_rooted_native_entry(ComponentCostProfile::RootedNativeTier::Baseline);
    profile.record_rooted_native_entry(ComponentCostProfile::RootedNativeTier::Jit);
    profile.record_rooted_native_entry(ComponentCostProfile::RootedNativeTier::Optimized);
    profile.record_native_trace_attempt(0);
    profile.record_native_trace_attempt(0);
    profile.record_native_trace_exit(0);
    profile.record_native_trace_exit(0);
    profile.record_native_trace_completion(1);
    profile.record_native_trace_completion(1);
    profile.close();
    VJ_TEST_REQUIRE(std::fseek(file.get(), 0, SEEK_SET) == 0);
    std::string output;
    char buffer[4096];
    while (const auto count = std::fread(buffer, 1, sizeof(buffer), file.get()))
        output.append(buffer, count);
    VJ_TEST_REQUIRE(!std::ferror(file.get()));
    VJ_TEST_REQUIRE(output.find(",,") == std::string::npos);
    VJ_TEST_REQUIRE(output.find("\"nativeRuns\":2") != std::string::npos);
    VJ_TEST_REQUIRE(output.find("\"rootedNativeEntryAttempts\":{\"baseline\":1,\"jit\":1,\"optimized\":1}") != std::string::npos);
    VJ_TEST_REQUIRE(output.find("\"nativeTraceCompletedInstructions\":2") != std::string::npos);
    VJ_TEST_REQUIRE(output.find("\"nativeTraceAttempts\":2") != std::string::npos);
    VJ_TEST_REQUIRE(output.find("\"nativeTraceExits\":2") != std::string::npos);
    VJ_TEST_REQUIRE(output.find("\"checkedInstructionsByFunction\":{}") != std::string::npos);
}

static void conversion_body_admission_rejects_unknown_opcode() {
    VjCppScalarCfgInstruction instructions[]{
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_INT_TO_FLOAT,.result=1,.result_type=VJ_CPP_SCALAR_FLOAT,.left=0}};
    const VjCppScalarCfgBlock blocks[]{{.instruction_count=2,
        .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_FLOAT}}};
    VjCppScalarCfgFunctionView view{};
    view.value_count = 2; view.result_type = VJ_CPP_SCALAR_FLOAT;
    view.blocks = blocks; view.block_count = 1;
    view.instructions = instructions; view.instruction_count = 2;
    std::string error;
    std::vector<ScalarType> value_types;
    auto function = admit_cfg_function(&view, error, value_types, true, nullptr, 0, true);
    VJ_TEST_REQUIRE(function && value_types == std::vector<ScalarType>({ScalarType::Int, ScalarType::Float}));
    VJ_TEST_REQUIRE(function->blocks[0].instructions[1].opcode == Opcode::IntToFloat);
    instructions[1].opcode = VJ_CPP_OPCODE_INT_TO_FLOAT + 1;
    VJ_TEST_REQUIRE(!admit_cfg_function(&view, error, value_types, true, nullptr, 0, true));
    VJ_TEST_REQUIRE(error == "typed-slot CFG instruction identity or operand range is invalid");
}
static void shared_environment_file_parser_keeps_literal_values(){
    std::ifstream file("tests/fixtures/env/portable.env",std::ios::binary);VJ_TEST_REQUIRE(file);
    const std::string bytes{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
    std::map<std::string,std::string> values;std::string error;
    VJ_TEST_REQUIRE(vj::runtime::parse_env_file(bytes,values,error));
    VJ_TEST_REQUIRE(values.size()==12);
    VJ_TEST_REQUIRE(values["ENV_CONTRACT_PLAIN"]=="hello" && values["ENV_CONTRACT_HASH"]=="prefix");
    VJ_TEST_REQUIRE(values["ENV_CONTRACT_SINGLE"]==" a=b#c " && values["ENV_CONTRACT_DOUBLE"]=="line1\nline2");
    VJ_TEST_REQUIRE(values["ENV_CONTRACT_MULTI"]=="first\nsecond" && values["ENV_CONTRACT_UNICODE"]=="厨房");
    VJ_TEST_REQUIRE(values["ENV_CONTRACT_EMPTY"].empty() && values["ENV_CONTRACT_DUPLICATE"]=="last");
    VJ_TEST_REQUIRE(values["ENV_CONTRACT_LITERAL"]=="${ENV_CONTRACT_PLAIN}" && values["ENV_CONTRACT_OVERRIDE"]=="file");
    VJ_TEST_REQUIRE(values["__proto__"]=="literal" && values["constructor"]=="plain");
    for(const auto invalid:{"VALID=ok\nmissing", "VALID=ok\n1BAD=no", "KEY='unterminated", "KEY='value' extra", "KEY=\x80"}){
        VJ_TEST_REQUIRE(!vj::runtime::parse_env_file(invalid,values,error) && values.empty());
    }
    VJ_TEST_REQUIRE(!vj::runtime::parse_env_file("VALID=ok\nmissing",values,error));
    VJ_TEST_REQUIRE(error=="invalid environment assignment at line 2" && values.empty());
    VJ_TEST_REQUIRE(!vj::runtime::parse_env_file(std::string_view("K=a\0b",5),values,error));
    VJ_TEST_REQUIRE(vj::runtime::parse_env_file("\xef\xbb\xbf" "A=one\r\nB=two\r\n",values,error));
    VJ_TEST_REQUIRE(values["A"]=="one" && values["B"]=="two");
    VJ_TEST_REQUIRE(vj::runtime::parse_env_file("export =ordinary\nexport KEY=exported\n",values,error));
    VJ_TEST_REQUIRE(values["export"]=="ordinary" && values["KEY"]=="exported");
    VJ_TEST_REQUIRE(vj::runtime::parse_env_file("__proto__=literal\nconstructor=plain\n",values,error));
    VJ_TEST_REQUIRE(values.size()==2 && values["__proto__"]=="literal" && values["constructor"]=="plain");
    VJ_TEST_REQUIRE(!vj::runtime::parse_env_file("export\tKEY=value\n",values,error));
    const auto env_path=std::filesystem::temp_directory_path()/"vj-shared-env-loader-test.env";
    {
        std::ofstream output(env_path,std::ios::binary);
        VJ_TEST_REQUIRE(output);
        output << "ENV_CONTRACT_OVERRIDE=file\nENV_CONTRACT_LOADER=loaded\n";
    }
    const auto previous_override=std::getenv("ENV_CONTRACT_OVERRIDE")
        ? std::optional<std::string>(std::getenv("ENV_CONTRACT_OVERRIDE")) : std::nullopt;
    const auto previous_loader=std::getenv("ENV_CONTRACT_LOADER")
        ? std::optional<std::string>(std::getenv("ENV_CONTRACT_LOADER")) : std::nullopt;
#if defined(_WIN32)
    _putenv_s("ENV_CONTRACT_OVERRIDE","process");
    _putenv_s("ENV_CONTRACT_LOADER","");
#else
    setenv("ENV_CONTRACT_OVERRIDE","process",1);
    unsetenv("ENV_CONTRACT_LOADER");
#endif
    VJ_TEST_REQUIRE(vj::runtime::load_env_file(env_path,true,error));
    VJ_TEST_REQUIRE(std::string(std::getenv("ENV_CONTRACT_OVERRIDE"))=="process");
    VJ_TEST_REQUIRE(std::string(std::getenv("ENV_CONTRACT_LOADER"))=="loaded");
    const auto previous_required=std::getenv("ENV_CONTRACT_REQUIRED")
        ? std::optional<std::string>(std::getenv("ENV_CONTRACT_REQUIRED")) : std::nullopt;
#if defined(_WIN32)
    _putenv_s("ENV_CONTRACT_REQUIRED","");
#else
    unsetenv("ENV_CONTRACT_REQUIRED");
#endif
    auto required= vj::runtime::require_environment_variable("ENV_CONTRACT_REQUIRED",error);
    VJ_TEST_REQUIRE(!required && error=="required environment variable is not set: ENV_CONTRACT_REQUIRED");
#if defined(_WIN32)
    _putenv_s("ENV_CONTRACT_REQUIRED","");
#else
    setenv("ENV_CONTRACT_REQUIRED","",1);
#endif
    required=vj::runtime::require_environment_variable("ENV_CONTRACT_REQUIRED",error);
    VJ_TEST_REQUIRE(required && required->empty() && error.empty());
#if defined(_WIN32)
    if(previous_required)_putenv_s("ENV_CONTRACT_REQUIRED",previous_required->c_str());else _putenv_s("ENV_CONTRACT_REQUIRED","");
    if(previous_override)_putenv_s("ENV_CONTRACT_OVERRIDE",previous_override->c_str());else _putenv_s("ENV_CONTRACT_OVERRIDE","");
    if(previous_loader)_putenv_s("ENV_CONTRACT_LOADER",previous_loader->c_str());else _putenv_s("ENV_CONTRACT_LOADER","");
#else
    if(previous_required)setenv("ENV_CONTRACT_REQUIRED",previous_required->c_str(),1);else unsetenv("ENV_CONTRACT_REQUIRED");
    if(previous_override)setenv("ENV_CONTRACT_OVERRIDE",previous_override->c_str(),1);else unsetenv("ENV_CONTRACT_OVERRIDE");
    if(previous_loader)setenv("ENV_CONTRACT_LOADER",previous_loader->c_str(),1);else unsetenv("ENV_CONTRACT_LOADER");
#endif
    std::error_code remove_error;std::filesystem::remove(env_path,remove_error);
}
static thread_local int fail_after=-1;
static void canonical_package_references_use_checked_declarations() {
    struct Fixture {
        std::filesystem::path root;
        Fixture() {char name[]="/tmp/vj-reference-scope-XXXXXX";const auto* p=::mkdtemp(name);VJ_TEST_REQUIRE(p);root=std::filesystem::canonical(p);}
        ~Fixture() {std::error_code error;std::filesystem::remove_all(root,error);}
        void write(const char* name,const char* text) {std::ofstream out(root/name);out<<text;VJ_TEST_REQUIRE(out.good());}
    } fixture;
    fixture.write("vj.json",R"({"manifestVersion":1,"name":"reference-scope","version":"1.0.0","entry":"entry.vj","exports":{".":"entry.vj"}})");
    fixture.write("helper.vj","export func first() -> int { return 7; } export func second() -> int { return 9; } export func text() -> string { return \"ok\"; } "
        "struct Counter { value: int; func read(self: Counter) -> int { return self.value; } }");
    const char* source="import helper from \"./helper.vj\"; func main() -> int { return helper.first(); }";
    fixture.write("entry.vj",source);
    std::string error;
    auto owner=vj::semantic::CheckedSourceOwner::check(source,(fixture.root/"entry.vj").string(),error);VJ_TEST_REQUIRE(owner);
    const auto module=std::find_if(owner->graph().nodes().begin(),owner->graph().nodes().end(),[&](const auto& node) {
        return node.definition_owner && node.definition_owner->resolved_path==(fixture.root/"helper.vj").string();
    });
    VJ_TEST_REQUIRE(module!=owner->graph().nodes().end() && module->analyzer);
    const auto* first=symbol_table_lookup(module->analyzer->symbol_table,"first");
    const auto* second=symbol_table_lookup(module->analyzer->symbol_table,"second");
    const auto* text=symbol_table_lookup(module->analyzer->symbol_table,"text");VJ_TEST_REQUIRE(first && second && text);
    auto scope=CheckedPackageReferenceScope::admit(owner->graph(),error);VJ_TEST_REQUIRE(scope);
    static_assert(!std::is_default_constructible_v<CheckedPackageReferenceScope>);
    static_assert(!std::is_copy_constructible_v<CheckedPackageReferenceScope>);
    static_assert(!std::is_move_constructible_v<CheckedPackageReferenceScope>);
    vj::PackageTypedProduct product;VJ_TEST_REQUIRE(product.publish_module(module->definition_owner->resolved_path,
        const_cast<VJModule*>(module->definition_owner)));
    VJ_TEST_REQUIRE(product.seal(static_cast<VJModuleLoader*>(module->analyzer->module_loader),module->definition_owner->resolved_path));
    const auto* counter=symbol_table_lookup(module->analyzer->symbol_table,"Counter");
    VJ_TEST_REQUIRE(counter && counter->declaration && counter->declaration->type==ASTDeclType::DECL_STRUCT);
    const auto& structure=counter->declaration->as.struct_decl;
    VJ_TEST_REQUIRE(structure.method_count==1 && structure.methods && structure.methods[0] &&
        structure.methods[0]->type==ASTDeclType::DECL_FUNCTION);
    const auto* method=&structure.methods[0]->as.func;
    auto* analyzer=const_cast<SemanticAnalyzer*>(module->analyzer);
    auto missing=analyzer->checked_body_summaries.extract(method);
    VJ_TEST_REQUIRE(!missing.empty());
    vj::PackageTypedProduct missing_product;
    VJ_TEST_REQUIRE(missing_product.publish_module(module->definition_owner->resolved_path,
        const_cast<VJModule*>(module->definition_owner)));
    VJ_TEST_REQUIRE(!missing_product.seal(static_cast<VJModuleLoader*>(analyzer->module_loader),module->definition_owner->resolved_path));
    VJ_TEST_REQUIRE(std::string_view(missing_product.error())=="typed package product has an uncertified executable body");
    VJ_TEST_REQUIRE(analyzer->checked_body_summaries.insert(std::move(missing)).inserted);
    ASTFuncDecl foreign=*method;
    VJ_TEST_REQUIRE(analyzer->checked_body_summaries.emplace(&foreign,
        analyzer->checked_body_summaries.at(method)).second);
    vj::PackageTypedProduct foreign_product;
    VJ_TEST_REQUIRE(foreign_product.publish_module(module->definition_owner->resolved_path,
        const_cast<VJModule*>(module->definition_owner)));
    VJ_TEST_REQUIRE(!foreign_product.seal(static_cast<VJModuleLoader*>(analyzer->module_loader),module->definition_owner->resolved_path));
    VJ_TEST_REQUIRE(std::string_view(foreign_product.error())=="typed package product contains a body summary outside the checked owner graph");
    VJ_TEST_REQUIRE(analyzer->checked_body_summaries.erase(&foreign)==1);
    std::cout<<"structure method certification: uncalled body admitted; missing summary and foreign owner reject\n";
    const auto* declared=product.declaration(first->declaration);VJ_TEST_REQUIRE(declared);
    const auto witness=checked_construction_module_owner(product.modules()[0],{product.packages()[declared->package_index].identity},error);VJ_TEST_REQUIRE(witness);
    vj::semantic::SemanticBodyStore store;
    auto bindings=std::make_shared<vj::semantic::SemanticBodyBindings>();bindings->types.push_back(first->type);
    bindings->module_paths.emplace("helper",module->definition_owner->resolved_path);store.bindings=bindings;
    vj::semantic::body_image::DeclarationRow row;row.identity=declared->identity;row.module="helper";row.generation=witness->generation;
    row.kind=static_cast<std::uint32_t>(ASTDeclType::DECL_FUNCTION);row.signature={1};store.catalogue.declarations.push_back(row);
    vj::semantic::body_image::SymbolRow reference;reference.name=first->name;reference.link_name=first->link_name?first->link_name:"";
    reference.kind=SYMBOL_FUNCTION;reference.type={1};reference.declaration={1};reference.overload_index=first->overload_index;reference.effects=first->function_effects;
    VJ_TEST_REQUIRE(scope->resolve(store,reference,error)==first);
    reference.name="localFirst";reference.link_name=first->name;
    VJ_TEST_REQUIRE(scope->resolve(store,reference,error)==first);
    reference.link_name=second->name;
    VJ_TEST_REQUIRE(!scope->resolve(store,reference,error));
    reference.name=first->name;reference.link_name=first->link_name?first->link_name:"";
    store.catalogue.declarations[0].identity=product.declaration(second->declaration)->identity;
    VJ_TEST_REQUIRE(type_equal(first->type,second->type) && !scope->resolve(store,reference,error));
    store.catalogue.declarations[0]=row;store.catalogue.declarations[0].generation[0]^=1;
    VJ_TEST_REQUIRE(!scope->resolve(store,reference,error));
    store.catalogue.declarations[0]=row;bindings->types[0]=text->type;
    VJ_TEST_REQUIRE(!scope->resolve(store,reference,error));
    bindings->types[0]=first->type;reference.host_identity=static_cast<std::uint32_t>(VJCompilerHostIdentity::WriteStdout);
    VJ_TEST_REQUIRE(!scope->resolve(store,reference,error));
    auto* root_analyzer=const_cast<SemanticAnalyzer*>(owner->graph().nodes()[0].analyzer);
    auto* core=symbol_table_lookup(root_analyzer->symbol_table,"assert");
    VJ_TEST_REQUIRE(core && !core->declaration && core->compiler_host_identity==static_cast<std::uint32_t>(VJCompilerHostIdentity::Assert));
    const auto certified=root_analyzer->declarations.compiler_hosts().find(core->compiler_host_identity);
    VJ_TEST_REQUIRE(certified!=root_analyzer->declarations.compiler_hosts().end() && certified->second.symbol==core);
    bindings->types.push_back(core->type);
    vj::semantic::body_image::SymbolRow host;
    host.name=core->name;host.kind=core->kind;host.flags=core->flags;host.effects=core->function_effects;
    host.host_identity=core->compiler_host_identity;host.visibility=static_cast<std::uint32_t>(core->visibility);
    host.overload_index=core->overload_index;host.type={2};
    VJ_TEST_REQUIRE(scope->resolve_host(store,host,error)==core);
    unsigned host_rejections=0;
    for(unsigned control=0;control<12;++control) {
        auto forged=host;
        switch(control) {
        case 0:forged.host_identity=static_cast<std::uint32_t>(VJCompilerHostIdentity::StringConcat);break;
        case 1:forged.name="differentAssert";break;
        case 2:forged.link_name="assertAlias";break;
        case 3:forged.type={1};break;
        case 4:forged.effects^=1;break;
        case 5:forged.flags^=SYMBOL_FLAG_BUILTIN;break;
        case 6:forged.visibility^=1;break;
        case 7:forged.overload_index+=1;break;
        case 8:forged.enum_discriminant=1;break;
        case 9:forged.source_offset=1;break;
        case 10:forged.declaration={1};break;
        case 11:forged.lexical_owner={1};break;
        }
        VJ_TEST_REQUIRE(!scope->resolve_host(store,forged,error));++host_rejections;
    }
    const auto* saved_owner=core->module_path;core->module_path="std.forged";
    VJ_TEST_REQUIRE(!scope->resolve_host(store,host,error));core->module_path=saved_owner;
    const auto* saved_type=core->type;core->type=second->type;
    VJ_TEST_REQUIRE(!scope->resolve_host(store,host,error));core->type=const_cast<Type*>(saved_type);
    static_assert(!std::is_copy_constructible_v<vj::semantic::SemanticDeclarationCatalogue>);
    static_assert(!std::is_move_constructible_v<vj::semantic::SemanticDeclarationCatalogue>);
    auto* saved_definition_owner=core->definition_owner;core->definition_owner=const_cast<VJModule*>(module->definition_owner);
    VJ_TEST_REQUIRE(!scope->resolve_host(store,host,error));core->definition_owner=saved_definition_owner;
    auto* saved_module=core->module;core->module=const_cast<VJModule*>(module->definition_owner);
    VJ_TEST_REQUIRE(!scope->resolve_host(store,host,error));core->module=saved_module;
    auto* saved_scope=core->declaring_scope;core->declaring_scope=nullptr;
    VJ_TEST_REQUIRE(!scope->resolve_host(store,host,error));core->declaring_scope=saved_scope;
    const auto* saved_name=core->name;core->name=nullptr;
    VJ_TEST_REQUIRE(!CheckedPackageReferenceScope::admit(owner->graph(),error));core->name=saved_name;
    Symbol copied_host=*core;
    VJ_TEST_REQUIRE(hashtable_set(root_analyzer->symbol_table->global_scope->symbols,"assert",&copied_host));
    VJ_TEST_REQUIRE(!CheckedPackageReferenceScope::admit(owner->graph(),error));
    VJ_TEST_REQUIRE(!scope->resolve_host(store,host,error));
    VJ_TEST_REQUIRE(hashtable_set(root_analyzer->symbol_table->global_scope->symbols,"assert",core));
    VJ_TEST_REQUIRE(scope->resolve_host(store,host,error)==core && host_rejections==12);
    std::cout<<"compiler host references: exact published assert binding restored; twelve row forgeries, changed path/definition/module/type, null name and detached copied symbol reject\n";
    std::cout<<"canonical package references: actual checked binding and local alias restored; linkage, same-signature retarget, generation, type and host-ID forgery reject\n";
}

static void sealed_declaration_construction_precedes_lowering() {
    std::string error;
    const std::string text="mut state = 40; export func read() -> int { return state; } "
        "export func echo<T>(value: T) -> T { return value; } "
        "export struct Box<T> { value: T } "
        "impl<T> Box<T> { pub func constant() -> int { return 42; } } "
        "func main() -> int { return 0; }";
    const auto path=std::filesystem::absolute("tests/declarationConstruction.vj").string();
    auto owner=vj::semantic::CheckedSourceOwner::check(text,path,error);VJ_TEST_REQUIRE(owner);
    const auto* analyzer=owner->graph().nodes()[0].analyzer;
    VJModule module{};module.status=MODULE_STATUS_LOADED;module.compile_phase=MODULE_COMPILE_PHASE_FINALIZED;
    module.ast=const_cast<ASTProgram*>(analyzer->checked_module_program);
    module.semantic_analyzer=const_cast<SemanticAnalyzer*>(analyzer);
    module.semantic_symbol_table=analyzer->symbol_table;module.source=text.c_str();module.source_length=text.size();
    module.resolved_path=path.c_str();
    VJ_TEST_REQUIRE(module_is_body_complete_owner(&module));
    auto* loader=static_cast<VJModuleLoader*>(analyzer->module_loader);
    vj::PackageTypedProduct product;VJ_TEST_REQUIRE(product.publish_module(path,&module));
    VJ_TEST_REQUIRE(product.declaration(module.ast->declarations[0])==nullptr);
    if(!product.seal(loader,path)) std::cerr << product.error() << '\n';
    VJ_TEST_REQUIRE(product.sealed() && !product.declarations().empty());
    std::size_t methods=0,templates=0,globals=0;
    std::vector<std::array<std::uint8_t,32>> keys;
    for(const auto& record:product.declarations()) {
        VJ_TEST_REQUIRE(product.declaration(record.declaration)==&record &&
            record.module_index<product.modules().size() && record.package_index<product.packages().size());
        if (record.canonical_binding &&
            (record.canonical_binding->kind==SYMBOL_FUNCTION || record.canonical_binding->kind==SYMBOL_VARIABLE ||
             record.canonical_binding->kind==SYMBOL_CONSTANT)) {
            VJ_TEST_REQUIRE(checked_construction_declaration(owner->graph(),product,record,error));
            auto copied=record;
            VJ_TEST_REQUIRE(!checked_construction_declaration(owner->graph(),product,copied,error));
        }
        const auto& indices=product.packages()[record.package_index].declarations;
        const auto index=static_cast<std::size_t>(&record-product.declarations().data());
        VJ_TEST_REQUIRE(std::count(indices.begin(),indices.end(),index)==1);
        if(record.enclosing && record.declaration->type==ASTDeclType::DECL_FUNCTION &&
            record.enclosing->type==ASTDeclType::DECL_IMPL) ++methods;
        if(record.declaration->type==ASTDeclType::DECL_FUNCTION && record.declaration->as.func.type_param_count) ++templates;
        if(record.declaration->type==ASTDeclType::DECL_VARIABLE) {
            ++globals;const auto& inventory=product.packages()[record.package_index].global_declarations;
            VJ_TEST_REQUIRE(std::count(inventory.begin(),inventory.end(),index)==1);
        }
        keys.push_back(record.identity);
    }
    VJ_TEST_REQUIRE(methods==1 && templates==1 && globals==1);
    ASTDecl foreign{};VJ_TEST_REQUIRE(!product.declaration(&foreign) && !product.declaration(nullptr));
    const std::string other_text="func helper() -> int { return 9; }";
    const auto other_path=std::filesystem::absolute("tests/anotherConstruction.vj").string();
    auto other_owner=vj::semantic::CheckedSourceOwner::check(other_text,other_path,error);VJ_TEST_REQUIRE(other_owner);
    for (const auto& record:product.declarations()) if (record.canonical_binding) {
        VJ_TEST_REQUIRE(!checked_construction_declaration(other_owner->graph(),product,record,error));
    }
    const auto* other_analyzer=other_owner->graph().nodes()[0].analyzer;
    VJModule other{};other.status=MODULE_STATUS_LOADED;other.compile_phase=MODULE_COMPILE_PHASE_FINALIZED;
    other.ast=const_cast<ASTProgram*>(other_analyzer->checked_module_program);
    other.semantic_analyzer=const_cast<SemanticAnalyzer*>(other_analyzer);other.semantic_symbol_table=other_analyzer->symbol_table;
    other.source=other_text.c_str();other.source_length=other_text.size();other.resolved_path=other_path.c_str();
    vj::PackageTypedProduct reordered;VJ_TEST_REQUIRE(reordered.publish_module(other_path,&other) && reordered.publish_module(path,&module));
    VJ_TEST_REQUIRE(reordered.seal(loader,other_path));
    VJ_TEST_REQUIRE(product.modules()[0].checked_context_identity.size()==64 &&
        reordered.modules()[1].checked_context_identity==product.modules()[0].checked_context_identity);
    VJ_TEST_REQUIRE(reordered.packages()[reordered.modules()[1].package_index].identity==
        product.packages()[product.modules()[0].package_index].identity);
    for(std::size_t i=0;i<product.declarations().size();++i)
        VJ_TEST_REQUIRE(reordered.declaration(product.declarations()[i].declaration)->identity==keys[i]);
    product.reset();VJ_TEST_REQUIRE(!product.sealed() && product.declarations().empty() &&
        !product.declaration(module.ast->declarations[0]));
    VJ_TEST_REQUIRE(product.publish_module(path,&module) && product.seal(loader,path));
    for(std::size_t i=0;i<keys.size();++i)VJ_TEST_REQUIRE(product.declarations()[i].identity==keys[i]);
    for(unsigned invalid=0;invalid<3;++invalid) {
        auto malformed=module;
        if(invalid==0) malformed.source=nullptr;
        if(invalid==1) malformed.source_length=0;
        if(invalid==2) --malformed.source_length;
        vj::PackageTypedProduct rejected;VJ_TEST_REQUIRE(rejected.publish_module(path,&malformed));
        VJ_TEST_REQUIRE(!rejected.seal(loader,path) && !rejected.sealed() && rejected.declarations().empty() &&
            std::string_view(rejected.error()).find("retained source snapshot")!=std::string_view::npos);
    }
    for(const bool mutate:{false,true}) {
        const auto source=text+(mutate?" // changed source generation":"");
        auto generation=vj::semantic::CheckedSourceOwner::check(source,path,error);VJ_TEST_REQUIRE(generation);
        const auto* fresh=generation->graph().nodes()[0].analyzer;
        auto snapshot=module;snapshot.ast=const_cast<ASTProgram*>(fresh->checked_module_program);
        snapshot.semantic_analyzer=const_cast<SemanticAnalyzer*>(fresh);snapshot.semantic_symbol_table=fresh->symbol_table;
        snapshot.source=source.c_str();snapshot.source_length=source.size();
        vj::PackageTypedProduct rebuilt;VJ_TEST_REQUIRE(rebuilt.publish_module(path,&snapshot) &&
            rebuilt.seal(static_cast<VJModuleLoader*>(fresh->module_loader),path));
        VJ_TEST_REQUIRE(rebuilt.declarations().size()==keys.size());
        VJ_TEST_REQUIRE((rebuilt.modules()[0].checked_context_identity==
            product.modules()[0].checked_context_identity)==!mutate);
        VJ_TEST_REQUIRE((rebuilt.packages()[rebuilt.modules()[0].package_index].identity==
            product.packages()[product.modules()[0].package_index].identity)==!mutate);
        for(std::size_t j=0;j<keys.size();++j) {
            VJ_TEST_REQUIRE(rebuilt.declarations()[j].declaration!=product.declarations()[j].declaration);
            VJ_TEST_REQUIRE((rebuilt.declarations()[j].identity==keys[j])==!mutate);
        }
    }
    unsigned failures=0;bool recovered=false;
    for(int budget=0;budget<=8192;budget=budget?budget*2:1) {
        vj::PackageTypedProduct staged;VJ_TEST_REQUIRE(staged.publish_module(path,&module));
        bool sealed=false,oom=false;fail_after=budget;
        try {sealed=staged.seal(loader,path);} catch(const std::bad_alloc&) {oom=true;}
        fail_after=-1;
        if(oom) {
            ++failures;VJ_TEST_REQUIRE(!staged.sealed() && staged.declarations().empty() && staged.packages().empty() &&
                staged.modules()[0].checked_context_identity.empty());
            VJ_TEST_REQUIRE(staged.seal(loader,path));
        } else {VJ_TEST_REQUIRE(sealed);recovered=true;break;}
        VJ_TEST_REQUIRE(staged.declaration(module.ast->declarations[0])->identity==keys[0]);
    }
    VJ_TEST_REQUIRE(recovered && failures>0);
    std::cout << "sealed declaration construction: exact package/method/template/global inventory, stable input order, reset, source rejection and allocation rollback passed\n";
}
static void module_generations_follow_outgoing_checked_dependencies() {
    struct Fixture final {
        std::filesystem::path root;
        Fixture() {
            char name[]="/tmp/vj-module-generation-XXXXXX";
            const auto* created=::mkdtemp(name);VJ_TEST_REQUIRE(created);
            root=std::filesystem::canonical(created);
        }
        ~Fixture() { std::error_code ignored;std::filesystem::remove_all(root,ignored); }
        void write(const char* name,const char* text) const {
            std::ofstream stream(root/name);stream << text;VJ_TEST_REQUIRE(stream.good());
        }
    } fixture;
    auto active_root=fixture.root;
    const auto write_to=[](const std::filesystem::path& root,const char* name,const char* text) {
        std::ofstream stream(root/name);stream << text;VJ_TEST_REQUIRE(stream.good());
    };
    fixture.write("leaf.vj","export func value() -> int { return 41; }");
    fixture.write("middle.vj","import { value } from \"./leaf.vj\"; export func read() -> int { return value(); }");
    fixture.write("unrelated.vj","export func extra() -> int { return 9; }");
    fixture.write("vj.json",R"({"manifestVersion":1,"name":"generation-fixture","version":"1.0.0","entry":"left.vj","exports":{".":"left.vj"}})");
    struct Snapshot final {
        std::map<std::string,std::string> contexts;
        std::map<std::string,std::vector<std::array<std::uint8_t,32>>> declarations;
        std::map<std::string,std::array<std::uint8_t,32>> namespaces,physical_modules;
    };
    const auto capture=[&](const char* entry,const char* source,bool negatives) {
        std::string error;
        write_to(active_root,entry,source);
        auto owner=vj::semantic::CheckedSourceOwner::check(source,(active_root/entry).string(),error);
        if (!owner) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(owner);
        auto* loader=static_cast<VJModuleLoader*>(owner->graph().nodes()[0].analyzer->module_loader);
        vj::PackageTypedProduct product;
        std::vector<const VJModule*> modules;
        for (const auto& node:owner->graph().nodes()) {
            if (!node.definition_owner) continue;
            auto* module=const_cast<VJModule*>(node.definition_owner);
            VJ_TEST_REQUIRE(!node.external_executable_owner && product.publish_module(module->resolved_path,module));
            modules.push_back(module);
        }
        VJ_TEST_REQUIRE(product.seal(loader,(active_root/entry).string()));
        std::vector<std::string> batch;
        VJ_TEST_REQUIRE(module_loader_checked_context_identities(loader,modules,batch,error));
        VJ_TEST_REQUIRE(batch.size()==modules.size());
        Snapshot result;
        for (std::size_t i=0;i<modules.size();++i) {
            std::string single;
            VJ_TEST_REQUIRE(module_loader_checked_context_identity(loader,modules[i],single,error) && single==batch[i]);
        }
        for (const auto& module:product.modules()) {
            const auto name=std::filesystem::path(module.canonical_path).filename().string();
            result.contexts[name]=module.checked_context_identity;
            const auto package=product.packages()[module.package_index].identity;
            result.namespaces[name]=package;
            const auto witness=checked_construction_module_owner(module,{package},error);VJ_TEST_REQUIRE(witness);
            result.physical_modules[name]=witness->identity;
        }
        for (const auto& declaration:product.declarations()) {
            const auto& module=product.modules()[declaration.module_index];
            result.declarations[std::filesystem::path(module.canonical_path).filename().string()].push_back(declaration.identity);
        }
        if (negatives) {
            const auto* module=modules.front();
            const std::vector<std::string> retained{"retained previous batch"};
            batch=retained;
            const std::array<const VJModule*,2> incomplete{module,nullptr};
            VJ_TEST_REQUIRE(!module_loader_checked_context_identities(loader,incomplete,batch,error) && batch==retained);
            auto invalid=*module;invalid.checked_context_identity="invalid";
            std::string single="retained previous identity";
            VJ_TEST_REQUIRE(!module_loader_checked_context_identity(loader,&invalid,single,error) &&
                single=="retained previous identity");
            vj::PackageTypedProduct rejected;
            VJ_TEST_REQUIRE(rejected.publish_module(module->resolved_path,&invalid) && !rejected.seal(loader,module->resolved_path));
            VJ_TEST_REQUIRE(rejected.packages().empty() && rejected.declarations().empty() &&
                rejected.modules()[0].checked_context_identity.empty());
            invalid=*module;invalid.resolved_path="/mismatched/module.vj";
            vj::PackageTypedProduct wrong_path;
            VJ_TEST_REQUIRE(wrong_path.publish_module(module->resolved_path,&invalid) &&
                !wrong_path.seal(loader,module->resolved_path));
            for (const auto* current:modules) {
                auto& edges=current->semantic_analyzer->checked_module_edges;
                if (edges.empty()) continue;
                struct Restore final {
                    CheckedModuleEdge& edge;const VJModule* owner;
                    ~Restore() { edge.definition_owner=owner; }
                } restore{edges.front(),edges.front().definition_owner};
                edges.front().definition_owner=current;
                VJ_TEST_REQUIRE(!module_loader_checked_context_identity(loader,current,single,error) &&
                    error.find("cycle")!=std::string::npos);
                break;
            }
        }
        return result;
    };
    const auto first=capture("left.vj","import { read } from \"./middle.vj\"; func main() -> int { return read(); }",true);
    const auto other=capture("right.vj","import { extra } from \"./unrelated.vj\"; import { read } from \"./middle.vj\"; func main() -> int { return read()+extra(); }",false);
    VJ_TEST_REQUIRE(other.contexts.size()==first.contexts.size()+1);
    for (const auto& [name,context]:first.contexts) {
        VJ_TEST_REQUIRE(other.contexts.at(name)==context && other.declarations.at(name)==first.declarations.at(name) &&
            other.namespaces.at(name)==first.namespaces.at(name));
    }
    fixture.write("leaf.vj","export func value() -> int { return 42; }");
    const auto changed=capture("left.vj","import { read } from \"./middle.vj\"; func main() -> int { return read(); }",false);
    for (const auto& [name,context]:first.contexts) {
        VJ_TEST_REQUIRE(changed.contexts.at(name)!=context && changed.declarations.at(name)!=first.declarations.at(name) &&
            changed.namespaces.at(name)==first.namespaces.at(name) && changed.physical_modules.at(name)!=first.physical_modules.at(name));
    }
    VJ_TEST_REQUIRE(changed.contexts.size()==2);
    fixture.write("vj.json",R"({"manifestVersion":1,"name":"generation-fixture","version":"1.0.1","entry":"left.vj","exports":{".":"left.vj"}})");
    const auto manifest_changed=capture("left.vj","import { read } from \"./middle.vj\"; func main() -> int { return read(); }",false);
    for (const auto& [name,context]:changed.contexts) {
        VJ_TEST_REQUIRE(manifest_changed.contexts.at(name)!=context && manifest_changed.namespaces.at(name)!=changed.namespaces.at(name) &&
            manifest_changed.physical_modules.at(name)!=changed.physical_modules.at(name));
    }
    char relocated_name[]="/tmp/vj-module-generation-relocated-XXXXXX";
    const auto* relocated_created=::mkdtemp(relocated_name);VJ_TEST_REQUIRE(relocated_created);
    const std::filesystem::path relocated_root=std::filesystem::canonical(relocated_created);
    struct RelocatedCleanup final {
        std::filesystem::path root;
        ~RelocatedCleanup() {std::error_code ignored;std::filesystem::remove_all(root,ignored);}
    } relocated_cleanup{relocated_root};
    write_to(relocated_root,"leaf.vj","export func value() -> int { return 41; }");
    write_to(relocated_root,"middle.vj","import { value } from \"./leaf.vj\"; export func read() -> int { return value(); }");
    write_to(relocated_root,"unrelated.vj","export func extra() -> int { return 9; }");
    write_to(relocated_root,"vj.json",R"({"manifestVersion":1,"name":"generation-fixture","version":"1.0.0","entry":"left.vj","exports":{".":"left.vj"}})");
    active_root=relocated_root;
    const auto relocated=capture("left.vj","import { read } from \"./middle.vj\"; func main() -> int { return read(); }",false);
    for (const auto& [name,context]:first.contexts) {
        const bool same_context=relocated.contexts.at(name)==context;
        const bool same_declarations=relocated.declarations.at(name)==first.declarations.at(name);
        const bool same_namespace=relocated.namespaces.at(name)==first.namespaces.at(name);
        if (!same_context || !same_declarations || !same_namespace)
            std::cerr << "relocation mismatch " << name << " context=" << same_context
                << " declarations=" << same_declarations << " namespace=" << same_namespace << '\n';
        VJ_TEST_REQUIRE(same_context && same_declarations && same_namespace);
    }
    std::cout << "package namespaces: named module subsets and unrelated entries stable; source/dependency edits change declarations and owner generation; manifest edits change namespace and owner generation passed\n";
    std::cout << "module generations: importer independence, transitive dependency invalidation, package relocation, batch equivalence, atomic failure, malformed cache, canonical owner and cycle rejection passed\n";
}
static const auto allocation_test_thread = std::this_thread::get_id();
static std::atomic<bool> fail_background_allocation{false};
static std::atomic<bool> fail_compiler_worker_allocation{false};
struct BackgroundAllocationPause {
    std::atomic<bool> armed{false};
    std::mutex mutex;
    std::condition_variable changed;
    bool entered = false, released = false;
    void wait_if_armed() {
        if (!armed.load() || std::this_thread::get_id() == allocation_test_thread || !armed.exchange(false)) return;
        std::unique_lock lock(mutex);
        entered = true;
        changed.notify_all();
        changed.wait(lock, [&] { return released; });
    }
} background_allocation_pause;

struct PausedTierCompilation {
    std::mutex mutex;
    std::condition_variable changed;
    bool entered = false, released = false, baseline_published = false;
    unsigned published = 0;
    unsigned released_jobs = 0;
    static void observe(void* opaque, const char* phase, double) {
        auto& gate = *static_cast<PausedTierCompilation*>(opaque);
        std::unique_lock lock(gate.mutex);
        if (std::string_view(phase) == "cpp.component-baseline.compile.f0" ||
            std::string_view(phase) == "cpp.component-optimized.compile.f0") {
            gate.entered = true;
            gate.changed.notify_all();
            gate.changed.wait(lock, [&] { return gate.released; });
        }
        if (std::string_view(phase) == "cpp.component-tier.jit-published") {
            ++gate.published;
            gate.changed.notify_all();
        }
        if (std::string_view(phase) == "cpp.component-tier.native-baseline-published") {
            gate.baseline_published = true;
            gate.changed.notify_all();
        }
        if (std::string_view(phase) == "cpp.component-tier.background-job-released") {
            ++gate.released_jobs;
            gate.changed.notify_all();
        }
    }
    void release() {
        std::lock_guard lock(mutex);
        released = true;
        changed.notify_all();
    }
};
void* operator new(std::size_t size){background_allocation_pause.wait_if_armed();if(fail_background_allocation.load() && std::this_thread::get_id()!=allocation_test_thread && fail_background_allocation.exchange(false))throw std::bad_alloc{};if(fail_compiler_worker_allocation.load() && CheckedComponentProgram::CompilerPool::on_compiler_worker() && fail_compiler_worker_allocation.exchange(false))throw std::bad_alloc{};if(fail_after>=0 && fail_after--==0){fail_after=-1;throw std::bad_alloc{};}if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc{};}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
static void canonical_cfg_topology_preserves_structural_and_dominance_contracts() {
    std::string error;
    std::size_t cases = 0;
    for (unsigned mask = 0; mask < 512; ++mask) {
        std::array<std::vector<std::uint32_t>, 3> edges;
        bool supported = true;
        for (std::uint32_t from = 0; from < 3; ++from) {
            for (std::uint32_t to = 0; to < 3; ++to)
                if (mask & (1u << (3 * from + to))) edges[from].push_back(to);
            supported &= edges[from].size() <= 2;
        }
        if (!supported) continue;
        const auto reaches = [&](std::uint32_t target, std::uint32_t removed) {
            std::array<bool, 3> seen{};
            std::vector<std::uint32_t> work;
            if (removed != 0) { seen[0] = true; work.push_back(0); }
            while (!work.empty()) {
                const auto from = work.back(); work.pop_back();
                for (const auto to : edges[from])
                    if (to != removed && !seen[to]) { seen[to] = true; work.push_back(to); }
            }
            return seen[target];
        };
        for (std::uint32_t definition = 0; definition < 3; ++definition)
            for (std::uint32_t use = 0; use < 3; ++use) {
                Function function{};
                function.value_count = 5; function.entry_block = 0; function.result_type = ScalarType::Void;
                function.parameters.push_back({3, ScalarType::Bool, 0}); function.local_count = 1;
                for (std::uint32_t id = 0; id < 3; ++id) {
                    CfgBlock block{}; block.id = id;
                    block.terminator.kind = TerminatorKind::Return; block.terminator.value = UINT32_MAX;
                    if (edges[id].size() == 1) {
                        block.terminator.kind = TerminatorKind::Branch;
                        block.terminator.first_block = edges[id][0];
                    } else if (edges[id].size() == 2) {
                        block.terminator.kind = TerminatorKind::ConditionalBranch; block.terminator.value = 3;
                        block.terminator.first_block = edges[id][0]; block.terminator.second_block = edges[id][1];
                    }
                    Instruction constant{}; constant.opcode = Opcode::IntConstant;
                    constant.result = id; constant.result_type = ScalarType::Int;
                    block.instructions.push_back(constant);
                    if (id == use) {
                        Instruction negate{}; negate.opcode = Opcode::NegateInt;
                        negate.result = 4; negate.result_type = ScalarType::Int; negate.left = definition;
                        block.instructions.push_back(negate);
                    }
                    function.blocks.push_back(std::move(block));
                }
                const bool expected = !reaches(use, UINT32_MAX) ||
                    (reaches(definition, UINT32_MAX) && !reaches(use, definition));
                for (bool reversed : {false, true}) {
                    if (reversed) std::reverse(function.blocks.begin(), function.blocks.end());
                    auto topology = CheckedCfgTopology::build(std::span<const CfgBlock>(function.blocks), 0, error);
                    VJ_TEST_REQUIRE(topology && topology->matches(std::span<const CfgBlock>(function.blocks), 0));
                    for (std::uint32_t target = 0; target < 3; ++target) {
                        std::vector<std::uint32_t> expected_predecessors;
                        for (std::uint32_t from = 0; from < 3; ++from)
                            if (std::find(edges[from].begin(), edges[from].end(), target) != edges[from].end())
                                expected_predecessors.push_back(from);
                        const auto actual = topology->predecessors(target);
                        VJ_TEST_REQUIRE(std::vector<std::uint32_t>(actual.begin(), actual.end()) == expected_predecessors);
                        VJ_TEST_REQUIRE(function.blocks[topology->position(target)].id == target);
                    }
                    VJ_TEST_REQUIRE(validate_cfg_dominance(function, *topology, error) == expected);
                    ++cases;
                }
            }
    }
    VJ_TEST_REQUIRE(cases == 6174);
    std::array<CfgBlock, 2> blocks{};
    blocks[0].id = 0; blocks[1].id = 1;
    blocks[0].terminator = {TerminatorKind::ConditionalBranch, 0, 1, 1};
    blocks[1].terminator = {TerminatorKind::Return, UINT32_MAX};
    auto topology = CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 0, error);
    VJ_TEST_REQUIRE(topology && topology->predecessors(1).size() == 1 && topology->predecessors(1)[0] == 0);
    const auto original = blocks;
    blocks[0].terminator.second_block = UINT32_MAX;
    VJ_TEST_REQUIRE(!topology->matches(std::span<const CfgBlock>(blocks), 0));
    VJ_TEST_REQUIRE(!CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 0, error));
    blocks = original; std::reverse(blocks.begin(), blocks.end());
    VJ_TEST_REQUIRE(!topology->matches(std::span<const CfgBlock>(blocks), 0));
    blocks = original; blocks[1].id = 0;
    VJ_TEST_REQUIRE(!CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 0, error));
    blocks = original; blocks[1].id = 2;
    VJ_TEST_REQUIRE(!CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 0, error));
    blocks = original;
    VJ_TEST_REQUIRE(!CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 2, error));
    blocks[0].terminator.first_block = UINT32_MAX;
    VJ_TEST_REQUIRE(!CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 0, error));
    blocks = original; blocks[0].terminator.kind = static_cast<TerminatorKind>(255);
    VJ_TEST_REQUIRE(!CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 0, error));
    blocks = original; blocks[0].terminator.kind = TerminatorKind::Suspend;
    auto suspended = CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 0, error);
    VJ_TEST_REQUIRE(suspended && suspended->successors(0)[0] == 1 && suspended->predecessors(1).size() == 1);
    blocks = original;
    bool completed = false; unsigned failures = 0;
    for (int budget = 0; budget < 16; ++budget) {
        fail_after = budget;
        bool oom = false;
        try { (void)CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 0, error); }
        catch (const std::bad_alloc&) { oom = true; }
        fail_after = -1;
        if (!oom) { completed = true; break; }
        ++failures;
        auto retried = CheckedCfgTopology::build(std::span<const CfgBlock>(blocks), 0, error);
        VJ_TEST_REQUIRE(retried && retried->matches(std::span<const CfgBlock>(blocks), 0));
    }
    VJ_TEST_REQUIRE(completed && failures >= 3);
    VjCppScalarCfgInstruction instructions[]{
        {.opcode=VJ_CPP_OPCODE_BOOL_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_BOOL},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=2,.result_type=VJ_CPP_SCALAR_INT,.phi_input_count=1}};
    const VjCppScalarCfgBlock raw_blocks[]{
        {.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.value=0,.first_block=1,.second_block=1}},
        {.id=1,.first_instruction=2,.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    VjCppScalarCfgPhiInput incoming[]{{0, 1}, {0, 1}};
    VjCppScalarCfgFunctionView view{};
    view.value_count = 3; view.result_type = VJ_CPP_SCALAR_INT;
    view.blocks = raw_blocks; view.block_count = 2;
    view.instructions = instructions; view.instruction_count = 3;
    view.phi_inputs = incoming; view.phi_input_count = 2;
    std::vector<ScalarType> types;
    VJ_TEST_REQUIRE(admit_cfg_function(&view, error, types, true, nullptr, 0, true));
    instructions[2].phi_input_count = 2;
    VJ_TEST_REQUIRE(!admit_cfg_function(&view, error, types, true, nullptr, 0, true));
    instructions[2].phi_input_count = 1; incoming[0].predecessor = 1;
    VJ_TEST_REQUIRE(!admit_cfg_function(&view, error, types, true, nullptr, 0, true));
    const VjCppScalarCfgParameter failure_parameter{0, VJ_CPP_SCALAR_BOOL, 0};
    const VjCppScalarCfgInstruction failure_constant{
        .opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT};
    VjCppScalarCfgBlock failure_blocks[]{
        {.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.value=0,.first_block=1,.second_block=2}},
        {.id=1,.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=3}},
        {.id=2,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=3}},
        {.id=3,.terminator={.kind=VJ_CPP_TERMINATOR_FAILURE,.value=1,.result_type=VJ_CPP_SCALAR_INT}}};
    VjCppScalarCfgFunctionView failure_view{};
    failure_view.parameters = &failure_parameter; failure_view.parameter_count = 1;
    failure_view.local_count = 1; failure_view.value_count = 2;
    failure_view.result_type = VJ_CPP_SCALAR_VOID;
    failure_view.blocks = failure_blocks; failure_view.block_count = 4;
    failure_view.instructions = &failure_constant; failure_view.instruction_count = 1;
    VJ_TEST_REQUIRE(!admit_cfg_function(&failure_view, error, types, true, nullptr, 0, true));
    VJ_TEST_REQUIRE(error == "checked CFG value definition does not dominate its use");
    failure_blocks[0].instruction_count = 1; failure_blocks[1].instruction_count = 0;
    VJ_TEST_REQUIRE(admit_cfg_function(&failure_view, error, types, true, nullptr, 0, true));
    std::cout << "canonical CFG topology: 6174 oracle comparisons, invalid/stale/parallel/suspend/PHI and allocation cases passed\n";
}
static void generation_readers_share_publication_boundary() {
    std::string error;
    auto record = fixture::node(IR_TYPE_STRUCT, {0});
    record.field_names = {"value"};
    auto graph = CheckedTypeGraph::admit_owned(
        {fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_FUNCTION, {0}), record}, {1,2}, error);
    VJ_TEST_REQUIRE(graph);
    std::array<CheckedPackageId,2> ids{};
    std::array<std::shared_ptr<const CheckedSourceProgram>,2> owners;
    auto storage_sources = std::make_shared<std::vector<CheckedSourceProgram::StorageSource>>();
    auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    std::vector<CheckedProgramTablesLinker::StorageInput> inputs;
    for (unsigned n = 0; n < 2; ++n) {
        ids[n].digest[0] = static_cast<std::uint8_t>(191 + n);
        CheckedProgramTables tables; tables.checked_types_ = *graph;
        tables.function_signatures_ = {*graph->identity(1)};
        tables.function_results_ = {*graph->identity(0)};
        tables.function_names_ = {"generationValue"}; tables.functions_.resize(1);
        auto& body = tables.functions_[0]; body.descriptor.value_count = 1;
        body.descriptor.result_type = VJ_CPP_SCALAR_INT;
        body.value_type_roots = {*graph->identity(0)};
        body.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=42+n}};
        body.blocks = {{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
        auto local = std::make_shared<CheckedLinkedProgramMetadata>();
        VJ_TEST_REQUIRE(local->add_package(ids[n], error) && local->add_body({ids[n],0}, error));
        local->set_primary_package(ids[n],1);
        owners[n] = CheckedSourceProgram::publish_tables(std::move(tables), error, nullptr,
            CheckedSourceProgram::PublicationTier::Baseline, nullptr, {}, {}, {}, local);
        VJ_TEST_REQUIRE(owners[n]); storage_sources->push_back(fixture_storage(ids[n],{},owners[n]));
        inputs.push_back({&owners[n]->owned_tables(),owners[n]->linked_metadata()->body_order(),&owners[n]->admitted_storage_types(),&owners[n]->admitted_types()});
        VJ_TEST_REQUIRE(metadata->add_package(ids[n], error) && metadata->add_body({ids[n],0}, error));
    }
    metadata->set_primary_package(ids[0],1);
    auto linked = CheckedSourceProgram::publish_linked_storage(inputs,*metadata,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,storage_sources);
    VJ_TEST_REQUIRE(linked);
    for (unsigned lane = 0; lane < 4; ++lane) {
        std::future<std::shared_ptr<const CheckedSourceProgram>> reading;
        std::promise<void> entered; auto started = entered.get_future();
        {
            const auto held = owners[lane == 2 ? 1 : 0]->publication_view();
            reading = std::async(std::launch::async,[&,lane] {
                entered.set_value(); std::string own_error;
                if (lane == 0) return CheckedSourceProgram::publish_linked_storage(inputs,*metadata,own_error,nullptr,
                    CheckedSourceProgram::PublicationTier::Baseline,storage_sources);
                if (lane == 1) return owners[0]->republish_optimized(own_error);
                if (lane == 2) return linked->republish_optimized(own_error);
                return owners[0]->refresh_materialized_admission(own_error) ? owners[0] : std::shared_ptr<const CheckedSourceProgram>{};
            });
            VJ_TEST_REQUIRE(started.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
            const auto status = reading.wait_for(std::chrono::milliseconds(100));
            if (status != std::future_status::timeout) std::cerr << "generation reader ignored publication lock: lane " << lane << '\n';
            VJ_TEST_REQUIRE(status == std::future_status::timeout);
        }
        VJ_TEST_REQUIRE(reading.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
        auto result = reading.get(); VJ_TEST_REQUIRE(result && result->functions()[0].instructions[0].immediate == 42);
    }
    auto reversed_inputs = inputs; std::reverse(reversed_inputs.begin(), reversed_inputs.end());
    auto reversed_sources = std::make_shared<std::vector<CheckedSourceProgram::StorageSource>>(*storage_sources);
    std::reverse(reversed_sources->begin(), reversed_sources->end());
    auto reversed_metadata = *metadata; reversed_metadata.set_primary_package(ids[1],1);
    for (unsigned round = 0; round < 16; ++round) {
        auto forward = std::async(std::launch::async,[&] {
            std::string own_error; return CheckedSourceProgram::publish_linked_storage(inputs,*metadata,own_error,nullptr,
                CheckedSourceProgram::PublicationTier::Baseline,storage_sources);
        });
        auto reverse = std::async(std::launch::async,[&] {
            std::string own_error; return CheckedSourceProgram::publish_linked_storage(reversed_inputs,reversed_metadata,own_error,nullptr,
                CheckedSourceProgram::PublicationTier::Baseline,reversed_sources);
        });
        VJ_TEST_REQUIRE(forward.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
        VJ_TEST_REQUIRE(reverse.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
        auto a = forward.get(); auto b = reverse.get();
        VJ_TEST_REQUIRE(a && b && a->functions()[0].instructions[0].immediate == 42 && b->functions()[0].instructions[0].immediate == 43);
    }
    auto duplicate_sources = std::make_shared<std::vector<CheckedSourceProgram::StorageSource>>(*storage_sources);
    duplicate_sources->push_back((*storage_sources)[0]);
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_linked_storage(inputs,*metadata,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,duplicate_sources) && !error.empty());
    unsigned link_failures = 0; bool link_completed = false;
    for (int budget = 0; budget < 512; ++budget) {
        bool failed = false; std::shared_ptr<const CheckedSourceProgram> result;
        fail_after = budget;
        try { result = CheckedSourceProgram::publish_linked_storage(inputs,*metadata,error,nullptr,
            CheckedSourceProgram::PublicationTier::Baseline,storage_sources); }
        catch (const std::bad_alloc&) { failed = true; }
        fail_after = -1;
        if (!result && error.find("out of memory") != std::string::npos) failed = true;
        if (failed) {
            ++link_failures;
            { const auto unlocked = owners[0]->publication_view(); }
            { const auto unlocked = owners[1]->publication_view(); }
        } else { VJ_TEST_REQUIRE(result); link_completed = true; break; }
    }
    VJ_TEST_REQUIRE(link_completed && link_failures > 1);
    const auto old_values = owners[0]->admitted_types().values;
    const auto old_locals = owners[0]->admitted_types().locals;
    const auto old_storage = owners[0]->admitted_storage_types();
    const auto layout_identity = owners[0]->layout_plan().layout(2);
    VJ_TEST_REQUIRE(layout_identity && owners[0]->layout_plan().descriptors().size() == 1);
    const auto check_layout = [&] {
        const auto& plan = owners[0]->layout_plan();
        VJ_TEST_REQUIRE(plan.layout(2) == layout_identity && plan.descriptors().size() == 1);
        const auto& descriptor = plan.descriptors()[0];
        VJ_TEST_REQUIRE(descriptor.kind == AggregateKind::Record && descriptor.members.size() == 1 &&
            descriptor.members[0].kind == ValueKind::Int && descriptor.members[0].layout == 0 &&
            descriptor.members[0].signature == 0 && !descriptor.fixed_length && descriptor.alternatives.empty());
    };
    check_layout();
    unsigned refresh_failures = 0; bool refresh_completed = false;
    for (int budget = 0; budget < 256; ++budget) {
        bool failed = false; bool refreshed = false;
        fail_after = budget;
        try { refreshed = owners[0]->refresh_materialized_admission(error); }
        catch (const std::bad_alloc&) { failed = true; }
        fail_after = -1;
        if (!refreshed && error.find("out of memory") != std::string::npos) failed = true;
        check_layout();
        VJ_TEST_REQUIRE(owners[0]->admitted_types().values == old_values &&
            owners[0]->admitted_types().locals == old_locals && owners[0]->admitted_storage_types() == old_storage);
        if (failed) { ++refresh_failures; const auto unlocked = owners[0]->publication_view(); }
        else { VJ_TEST_REQUIRE(refreshed); refresh_completed = true; break; }
    }
    VJ_TEST_REQUIRE(refresh_completed && refresh_failures > 1);
    for (unsigned round = 0; round < 32; ++round) {
        auto lazy_tables = owners[0]->owned_tables();
        auto complete = lazy_tables.functions_[0];
        lazy_tables.functions_[0] = {};
        lazy_tables.functions_[0].descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
        lazy_tables.functions_[0].descriptor.result_type = VJ_CPP_SCALAR_INT;
        auto lazy = CheckedSourceProgram::publish_tables(std::move(lazy_tables),error,nullptr,
            CheckedSourceProgram::PublicationTier::Baseline,nullptr,{},{},{},owners[0]->linked_metadata());
        VJ_TEST_REQUIRE(lazy);
        auto racing_sources = std::make_shared<std::vector<CheckedSourceProgram::StorageSource>>(*storage_sources);
        (*racing_sources)[0].program = lazy;
        auto racing_inputs = inputs;
        racing_inputs[0] = {&lazy->owned_tables(),lazy->linked_metadata()->body_order(),&lazy->admitted_storage_types(),&lazy->admitted_types()};
        std::promise<void> start; auto barrier = start.get_future().share();
        auto writer = std::async(std::launch::async,[&] {
            barrier.wait(); std::string own_error;
            auto literals=std::make_shared<CheckedProgramLiterals>();
            VJ_TEST_REQUIRE(literals->append("concurrent private pool growth",own_error));
            return lazy->publish_materialized_body(0,complete,{literals,{},{}},own_error);
        });
        auto reader = std::async(std::launch::async,[&] {
            barrier.wait(); std::string own_error;
            return CheckedSourceProgram::publish_linked_storage(racing_inputs,*metadata,own_error,nullptr,
                CheckedSourceProgram::PublicationTier::Baseline,racing_sources);
        });
        start.set_value();
        VJ_TEST_REQUIRE(writer.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
        VJ_TEST_REQUIRE(reader.wait_for(std::chrono::seconds(5)) == std::future_status::ready && writer.get());
        auto snapshot = reader.get(); VJ_TEST_REQUIRE(snapshot);
        const auto second_location=snapshot->locate_storage_function(1);
        VJ_TEST_REQUIRE(second_location && second_location->bases.literal==snapshot->literal_count());
        VJ_TEST_REQUIRE(!snapshot->locate_storage_function(2));
        const auto& body = snapshot->functions()[0];
        if (body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY)
            VJ_TEST_REQUIRE(body.instructions.empty() && snapshot->admitted_types().values[0].empty());
        else VJ_TEST_REQUIRE(body.instructions.size() == 1 && body.instructions[0].immediate == 42 &&
            snapshot->admitted_types().values[0].size() == 1 && snapshot->admitted_storage_types()[0] == old_storage[0]);
    }
    std::cout << "generation read boundary: four held-view lanes, 16 reverse-order pairs, duplicate owner, 32 publication races; "
        << link_failures << " link and " << refresh_failures << " refresh allocation failures recovered\n";
}
static void ordered_body_publication_is_transactional() {
    unsigned failures = 0;
    for (const bool populated : {false, true}) {
        bool completed = false;
        for (int budget = 0; budget < 64; ++budget) {
            std::string error; CheckedLinkedProgramMetadata metadata;
            CheckedPackageId package{}; package.digest[0] = 204;
            VJ_TEST_REQUIRE(metadata.add_package(package, error));
            if (populated) VJ_TEST_REQUIRE(metadata.add_body({package,0}, error));
            const auto before = metadata.body_order();
            const CheckedFunctionId next{package, populated ? 1u : 0u};
            fail_after = budget; bool oom = false;
            try { VJ_TEST_REQUIRE(metadata.add_body(next, error)); }
            catch (const std::bad_alloc&) { oom = true; }
            fail_after = -1;
            if (oom) {
                ++failures;
                VJ_TEST_REQUIRE(!metadata.contains_body(next) && metadata.body_order() == before &&
                    metadata.bodies().size() == before.size());
                VJ_TEST_REQUIRE(metadata.add_body(next, error));
            } else completed = true;
            VJ_TEST_REQUIRE(metadata.body_order().size() == before.size() + 1);
            const auto stable = metadata.body_order();
            VJ_TEST_REQUIRE(!metadata.add_body(next, error) && metadata.body_order() == stable);
            VJ_TEST_REQUIRE(!metadata.replace_body_order({}, error) && metadata.body_order() == stable);
            if (populated) {
                VJ_TEST_REQUIRE(!metadata.replace_body_order({next,next}, error) && metadata.body_order() == stable);
                VJ_TEST_REQUIRE(metadata.replace_body_order({next,{package,0}}, error));
            }
            if (completed) break;
        }
        VJ_TEST_REQUIRE(completed);
    }
    bool reordered = false;
    for (int budget = 0; budget < 64; ++budget) {
        std::string error; CheckedLinkedProgramMetadata metadata;
        CheckedPackageId package{}; package.digest[0] = 206;
        VJ_TEST_REQUIRE(metadata.add_package(package, error));
        for (unsigned symbol = 0; symbol < 3; ++symbol)
            VJ_TEST_REQUIRE(metadata.add_body({package,symbol}, error));
        const auto stable = metadata.body_order();
        auto replacement = stable; std::reverse(replacement.begin(), replacement.end());
        fail_after = budget; bool oom = false;
        try { VJ_TEST_REQUIRE(metadata.replace_body_order(std::move(replacement), error)); }
        catch (const std::bad_alloc&) { oom = true; }
        fail_after = -1;
        if (oom) {
            ++failures;
            VJ_TEST_REQUIRE(metadata.body_order() == stable && metadata.bodies().size() == 3);
        } else {
            reordered = true;
            VJ_TEST_REQUIRE(metadata.body_order().front() == stable.back());
            break;
        }
    }
    VJ_TEST_REQUIRE(reordered && failures > 1);
    std::string error; auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    CheckedPackageId package{}; package.digest[0] = 207;
    VJ_TEST_REQUIRE(metadata->add_package(package, error) && metadata->add_body({package,0}, error) &&
                    metadata->add_body({package,1}, error));
    auto linked = CheckedLinkedProgram::from_metadata(metadata, error);
    VJ_TEST_REQUIRE(linked);
    const auto order = metadata->body_order();
    VJ_TEST_REQUIRE(linked->bind_function_index(order[0], 1, error) &&
                    linked->bind_function_index(order[1], 0, error));
    VJ_TEST_REQUIRE(!linked->freeze(error));
    std::cout << "ordered body publication: " << failures << " allocation failures rolled back\n";
}
static void single_package_permuted_slots_keep_signatures() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_FUNCTION,{0}), fixture::node(IR_TYPE_I1),
        fixture::node(IR_TYPE_FUNCTION,{2})}, {1,3}, error);
    VJ_TEST_REQUIRE(graph);
    CheckedPackageId package{}; package.digest[0] = 205;
    auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    VJ_TEST_REQUIRE(metadata->add_package(package, error) && metadata->add_body({package,1}, error) &&
                    metadata->add_body({package,0}, error));
    metadata->set_primary_package(package, 2);
    const CheckedFunctionExport exported{std::string(64,'a'), "integerValue", 0, {package,0}};
    VJ_TEST_REQUIRE(metadata->add_export(exported,error));
    VJ_TEST_REQUIRE(!metadata->add_export(exported,error));
    VJ_TEST_REQUIRE(metadata->merge_export(exported,error));
    auto conflicting_export = exported;
    conflicting_export.target = {package,1};
    VJ_TEST_REQUIRE(!metadata->merge_export(conflicting_export,error));
    auto invalid_export=exported; invalid_export.link_name="missing"; invalid_export.target.symbol=99;
    VJ_TEST_REQUIRE(!metadata->add_export(invalid_export,error));
    VJ_TEST_REQUIRE(metadata->exports().size()==1 && metadata->find_export(exported.module_context,
        exported.link_name,0)==std::optional{exported.target});
    VJ_TEST_REQUIRE(!metadata->find_export(std::string(64,'b'),exported.link_name,0));
    VJ_TEST_REQUIRE(!metadata->find_export(exported.module_context,exported.link_name,1));
    CheckedProgramTables tables; tables.checked_types_ = *graph; tables.entry_ = 1;
    tables.function_signatures_ = {*graph->identity(3), *graph->identity(1)};
    tables.function_results_ = {*graph->identity(2), *graph->identity(0)};
    tables.function_names_ = {"booleanValue", "integerValue"}; tables.functions_.resize(2);
    for (unsigned index = 0; index < 2; ++index) {
        auto& body = tables.functions_[index]; body.descriptor.value_count = 1;
        const auto type = index == 0 ? VJ_CPP_SCALAR_BOOL : VJ_CPP_SCALAR_INT;
        body.descriptor.result_type = type;
        body.instructions = {{.opcode=index == 0 ? VJ_CPP_OPCODE_BOOL_CONSTANT : VJ_CPP_OPCODE_INT_CONSTANT,
            .result=0, .result_type=type, .immediate=index == 0 ? 1 : 41}};
        body.blocks = {{.instruction_count=1, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=0, .result_type=type}}};
        body.value_type_roots = {tables.function_results_[index]};
    }
    auto source = CheckedSourceProgram::publish_tables(tables, error, nullptr,
        CheckedSourceProgram::PublicationTier::Baseline, nullptr, {}, {}, {}, metadata);
    VJ_TEST_REQUIRE(source);
    auto component = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(component && component->linked_program()->function_index({package,0}) == 1);
    const auto unit = component->package_unit(package);
    VJ_TEST_REQUIRE(unit && unit->signature_word(0) == *graph->identity(1) &&
                    unit->signature_word(1) == *graph->identity(3));
    auto encoded = CheckedLinkedProgramCodec::encode_local(*component, package, error);
    VJ_TEST_REQUIRE(encoded); auto decoded = CheckedLinkedProgramCodec::decode(*encoded, error);
    VJ_TEST_REQUIRE(decoded);
    VJ_TEST_REQUIRE((*decoded)->exports().size()==1 && (*decoded)->find_export(exported.module_context,
        exported.link_name,0)==std::optional{exported.target});
    auto invalid_export_bytes=*encoded; invalid_export_bytes.back()=255;
    VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(invalid_export_bytes,error));
    auto restored = CheckedComponentProgram::freeze(source, 4096, error, nullptr, *decoded);
    VJ_TEST_REQUIRE(restored && restored->package_unit(package)->signature_word(0) == *graph->identity(1));
    unsigned cancellation_polls = 0;
    VJ_TEST_REQUIRE(!source->republish_optimized(error, nullptr,
        [&] { return ++cancellation_polls >= 4; }));
    VJ_TEST_REQUIRE(error == "optimized publication cancelled" && source->execution_admitted());
    for (unsigned pass = 0; pass < 3; ++pass) {
        auto private_tables = tables.functions_;
        unsigned polls = 0;
        const std::function<bool()> cancelled = [&] { return ++polls >= 2; };
        if (pass == 0) (void)fold_checked_forwarding_calls(private_tables, cancelled);
        else if (pass == 1) (void)fold_checked_leaf_inlines(private_tables, nullptr, cancelled);
        else (void)fold_checked_region_inlines(private_tables, nullptr, {}, cancelled);
        VJ_TEST_REQUIRE(polls >= 2);
    }
    auto optimized = source->republish_optimized(error);
    VJ_TEST_REQUIRE(optimized && optimized->linked_metadata());
    VJ_TEST_REQUIRE(optimized->linked_metadata()->exports().size() == 1 &&
        optimized->linked_metadata()->find_export(exported.module_context,
            exported.link_name, exported.overload) == std::optional{exported.target});
    auto optimized_component = CheckedComponentProgram::freeze(optimized, 4096, error);
    VJ_TEST_REQUIRE(optimized_component && optimized_component->linked_program()->function_index(exported.target) == 1);
    auto optimized_bytes = CheckedLinkedProgramCodec::encode_local(*optimized_component, package, error);
    VJ_TEST_REQUIRE(optimized_bytes);
    auto optimized_metadata = CheckedLinkedProgramCodec::decode(*optimized_bytes, error);
    VJ_TEST_REQUIRE(optimized_metadata && (*optimized_metadata)->find_export(exported.module_context,
        exported.link_name, exported.overload) == std::optional{exported.target});
    std::cout << "single-package explicit slots: permuted int/bool signatures, optimized exports and codec passed\n";
}
static void interleaved_logical_function_layout_is_preserved() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned(
        {fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_FUNCTION, {0})}, {1}, error);
    VJ_TEST_REQUIRE(graph);
    std::array<CheckedPackageId, 3> packages{};
    for (unsigned index = 0; index < packages.size(); ++index)
        packages[index].digest[0] = static_cast<std::uint8_t>(201 + index);
    const std::array<CheckedFunctionId, 5> identities{{
        {packages[0], UINT64_MAX-1}, {packages[1], 0x8000000000000001ULL}, {packages[0], 7}, {packages[2], UINT64_MAX}, {packages[1], 0xfedcba9876543210ULL}}};
    auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    for (const auto& package : packages) VJ_TEST_REQUIRE(metadata->add_package(package, error));
    for (const auto& identity : identities) VJ_TEST_REQUIRE(metadata->add_body(identity, error));
    metadata->set_primary_package(packages[0], 2);
    const CheckedFunctionExport dependency_export{std::string(64, 'd'), "foreignValue", 0, identities[4]};
    VJ_TEST_REQUIRE(metadata->add_export(dependency_export, error));
    CheckedProgramTables tables; tables.checked_types_ = *graph;
    for (unsigned index = 0; index < identities.size(); ++index) {
        tables.function_signatures_.push_back(*graph->identity(1));
        tables.function_results_.push_back(*graph->identity(0));
        tables.function_names_.push_back("interleavedValue");
        CheckedFunctionTables body; body.descriptor.value_count = 1;
        body.descriptor.result_type = VJ_CPP_SCALAR_INT;
        body.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=0,
            .result_type=VJ_CPP_SCALAR_INT, .immediate=index == 4 ? 44 : 11}};
        body.blocks = {{.instruction_count=1, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=0, .result_type=VJ_CPP_SCALAR_INT}}};
        body.value_type_roots = {*graph->identity(0)};
        tables.functions_.push_back(std::move(body));
    }
    auto& entry = tables.functions_[0];
    entry.descriptor.value_count = 2;
    entry.instructions = {{.opcode=VJ_CPP_OPCODE_FUNCTION_ID, .result=0,
        .result_type=VJ_CPP_SCALAR_FUNCTION, .immediate=4, .target_function=4},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT, .result=1,
        .result_type=VJ_CPP_SCALAR_INT, .left=0, .target_function=4}};
    entry.value_type_roots = {*graph->identity(1), *graph->identity(0)};
    entry.blocks[0].instruction_count = 2; entry.blocks[0].terminator.value = 1;
    VJ_TEST_REQUIRE(metadata->add_relocation({identities[0], identities[4], 0,
        *graph->identity(1), 0, false, CheckedFunctionReferenceKind::FunctionValue}, error));
    VJ_TEST_REQUIRE(metadata->add_relocation({identities[0], identities[4], 1,
        *graph->identity(1), 0, false}, error));
    const CheckedProgramTablesLinker::StorageInput storage{&tables, identities};
    auto linked_storage = CheckedProgramTablesLinker::link_closure(std::span(&storage, 1), *metadata, error);
    if (!linked_storage) std::cerr << "shared semantic storage link: " << error << '\n';
    VJ_TEST_REQUIRE(linked_storage);
    auto source = CheckedSourceProgram::publish_linked_storage(std::span(&storage, 1), *metadata, error);
    if (!source) std::cerr << "interleaved source admission: " << error << '\n';
    VJ_TEST_REQUIRE(source);
    const auto validate = [&](const std::shared_ptr<const CheckedSourceProgram>& owner,
                              const std::shared_ptr<const CheckedLinkedProgramMetadata>& layout) {
        auto component = CheckedComponentProgram::freeze(owner, 4096, error, nullptr, layout);
        if (!component) std::cerr << "interleaved layout: " << error << '\n';
        VJ_TEST_REQUIRE(component && component->linked_program());
        const auto& exports = component->linked_program()->exports();
        VJ_TEST_REQUIRE(exports.size() == 1 && exports[0].target == dependency_export.target &&
            exports[0].module_context == dependency_export.module_context &&
            exports[0].link_name == dependency_export.link_name &&
            exports[0].overload == dependency_export.overload);
        for (unsigned index = 0; index < identities.size(); ++index) {
            VJ_TEST_REQUIRE(component->linked_program()->function_identity(index) == identities[index]);
            VJ_TEST_REQUIRE(component->linked_program()->function_index(identities[index]) == index);
        }
        for (const auto& identity : identities) {
            const auto unit = component->package_unit(identity.package);
            VJ_TEST_REQUIRE(unit && unit->program() == owner && unit->signature_word(identity.symbol) == *graph->identity(1));
        }
        auto session = ComponentProductSession::create(component, 32, 4096, error);
        VJ_TEST_REQUIRE(session && session->execute(error));
        auto result = session->submit(0, error);
        VJ_TEST_REQUIRE(result && result->scalar(error)->bits == 44 && session->close(error));
        return component;
    };
    // Storage ownership is independent of package membership. B0 and B1
    // occupy distinct chunks; the first chunk also contains A0 and A1.
    auto first = tables, second = tables;
    first.functions_.resize(3); first.function_signatures_.resize(3);
    first.function_results_.resize(3); first.function_names_.resize(3);
    first.functions_[0].instructions[0].target_function = 1u << 24;
    first.functions_[0].instructions[0].immediate = 1u << 24;
    first.functions_[0].instructions[1].target_function = 1u << 24;
    second.functions_.erase(second.functions_.begin(), second.functions_.begin()+3);
    second.function_signatures_.erase(second.function_signatures_.begin(), second.function_signatures_.begin()+3);
    second.function_results_.erase(second.function_results_.begin(), second.function_results_.begin()+3);
    second.function_names_.erase(second.function_names_.begin(), second.function_names_.begin()+3);
    const std::array<CheckedProgramTablesLinker::StorageInput,2> chunks{{
        {&first,std::span(identities).first(3)}, {&second,std::span(identities).subspan(3)}}};
    auto split = CheckedSourceProgram::publish_linked_storage(chunks, *metadata, error);
    if (!split) std::cerr << "split semantic storage: " << error << '\n';
    VJ_TEST_REQUIRE(split); (void)validate(split, split->linked_metadata());
    auto second_graph = CheckedTypeGraph::admit_owned(
        {fixture::node(IR_TYPE_I1),fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_FUNCTION,{1})}, {2}, error);
    VJ_TEST_REQUIRE(second_graph);
    second.checked_types_ = *second_graph;
    for (std::size_t index=0;index<second.functions_.size();++index) {
        second.function_signatures_[index] = *second_graph->identity(2);
        second.function_results_[index] = *second_graph->identity(1);
        second.functions_[index].value_type_roots = {*second_graph->identity(1)};
    }
    auto mixed_metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    for (const auto& package : packages) VJ_TEST_REQUIRE(mixed_metadata->add_package(package,error));
    for (const auto& id : identities) VJ_TEST_REQUIRE(mixed_metadata->add_body(id,error));
    mixed_metadata->set_primary_package(packages[0],2);
    VJ_TEST_REQUIRE(mixed_metadata->add_export(dependency_export, error));
    for (auto reference : metadata->relocations()) {
        reference.signature_word = *second_graph->identity(2);
        VJ_TEST_REQUIRE(mixed_metadata->add_relocation(reference,error));
    }
    auto mixed = CheckedSourceProgram::publish_linked_storage(chunks, *mixed_metadata, error);
    VJ_TEST_REQUIRE(mixed);
    for (const auto& reference : mixed->linked_metadata()->relocations())
        VJ_TEST_REQUIRE(reference.signature_word == mixed->function_signature_indices()[4]);
    (void)validate(mixed, mixed->linked_metadata());
    auto mixed_optimized = mixed->republish_optimized(error);
    VJ_TEST_REQUIRE(mixed_optimized); (void)validate(mixed_optimized,mixed_optimized->linked_metadata());
    auto malformed = chunks;
    malformed[1].function_identities = std::span(identities).subspan(3,1);
    VJ_TEST_REQUIRE(!CheckedProgramTablesLinker::link_closure(malformed, *metadata, error));
    malformed = chunks; malformed[1].tables = &first;
    VJ_TEST_REQUIRE(!CheckedProgramTablesLinker::link_closure(malformed, *metadata, error));
    auto wrong_ids = identities; wrong_ids[4] = identities[0];
    const CheckedProgramTablesLinker::StorageInput duplicate{&tables,wrong_ids};
    VJ_TEST_REQUIRE(!CheckedProgramTablesLinker::link_closure(std::span(&duplicate,1), *metadata, error));
    wrong_ids[4] = {packages[1],99};
    VJ_TEST_REQUIRE(!CheckedProgramTablesLinker::link_closure(std::span(&duplicate,1), *metadata, error));
    const CheckedProgramTablesLinker::StorageInput retained_input{&source->owned_tables(),metadata->body_order()};
    auto retained_owners = std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
        std::vector<CheckedSourceProgram::StorageSource>{{{},source,metadata}});
    auto retained = CheckedSourceProgram::publish_linked_storage(std::span(&retained_input,1), *metadata,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,retained_owners);
    if (!retained) std::cerr << "shared retained storage: " << error << '\n';
    VJ_TEST_REQUIRE(retained); (void)validate(retained,retained->linked_metadata());
    const auto location=retained->locate_storage_function(4);
    VJ_TEST_REQUIRE(location && location->local==4 && location->index==0 && location->source->layout->body_order()[4]==identities[4]);
    auto retained_optimized=retained->republish_optimized(error);
    VJ_TEST_REQUIRE(retained_optimized); (void)validate(retained_optimized,retained_optimized->linked_metadata());
    const auto& frozen_remaps=retained->storage_type_remaps();
    VJ_TEST_REQUIRE(frozen_remaps && frozen_remaps->size()==1 &&
        frozen_remaps==retained_optimized->storage_type_remaps());
    VJ_TEST_REQUIRE((*frozen_remaps)[0].size()==source->checked_types().nodes().size());
    for (std::uint32_t raw=0;raw<(*frozen_remaps)[0].size();++raw) {
        const auto target=(*frozen_remaps)[0][raw];
        VJ_TEST_REQUIRE(target<retained->checked_types().nodes().size());
        VJ_TEST_REQUIRE(source->checked_types().nodes()[raw].kind==retained->checked_types().nodes()[target].kind);
    }
    // Different source node orders must use the actual publication maps.
    std::vector<std::vector<std::uint32_t>> mixed_remaps;
    auto mixed_tables=CheckedProgramTablesLinker::link_closure(chunks,*mixed_metadata,error,
        nullptr,nullptr,&mixed_remaps);
    VJ_TEST_REQUIRE(mixed_tables && mixed_remaps.size()==2 &&
        mixed_remaps[0].size()==2 && mixed_remaps[1].size()==3);
    const std::array<const CheckedTypeGraph*,2> original_graphs{&first.checked_types_,&second.checked_types_};
    for (std::size_t input=0;input<original_graphs.size();++input) {
        for (std::size_t raw=0;raw<mixed_remaps[input].size();++raw) {
            const auto& original=original_graphs[input]->nodes()[raw];
            const auto& relocated=mixed_tables->checked_types_.nodes()[mixed_remaps[input][raw]];
            VJ_TEST_REQUIRE(original.kind==relocated.kind && original.children.size()==relocated.children.size());
            for (std::size_t child=0;child<original.children.size();++child)
                VJ_TEST_REQUIRE(relocated.children[child]==mixed_remaps[input][original.children[child]]);
        }
    }
    const auto saved_remaps=mixed_remaps;
    VJ_TEST_REQUIRE(!CheckedProgramTablesLinker::link_closure(std::span(&duplicate,1),*metadata,error,
        nullptr,nullptr,&mixed_remaps));
    VJ_TEST_REQUIRE(mixed_remaps==saved_remaps);

    auto reassigned=std::make_shared<CheckedLinkedProgramMetadata>(*metadata);
    auto wrong_rows=identities; std::swap(wrong_rows[1],wrong_rows[4]);
    VJ_TEST_REQUIRE(reassigned->replace_body_order({wrong_rows.begin(),wrong_rows.end()},error));
    auto wrong_storage=std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
        std::vector<CheckedSourceProgram::StorageSource>{{{},source,reassigned}});
    const CheckedProgramTablesLinker::StorageInput wrong_input{&source->owned_tables(),reassigned->body_order()};
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_linked_storage(std::span(&wrong_input,1),*reassigned,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,wrong_storage));
    auto component = validate(source, metadata);
    auto encoded = CheckedLinkedProgramCodec::encode_local(*component, packages[0], error);
    VJ_TEST_REQUIRE(encoded);
    auto decoded = CheckedLinkedProgramCodec::decode(*encoded, error, packages[0]);
    VJ_TEST_REQUIRE(decoded); (void)validate(source, *decoded);
    for (unsigned version=1;version<8;++version) {
        auto old_version = *encoded; old_version[4] = static_cast<std::uint8_t>(version);
        VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(old_version,error));
    }
    auto wrong_count = *encoded; wrong_count[48 + packages.size() * 32] = 1;
    VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(wrong_count, error));
    auto huge_symbol = *encoded;
    const auto symbol_start = 48 + packages.size() * 32 + 8 + 4;
    for (unsigned index = 0; index < 8; ++index) huge_symbol[symbol_start + index] = 255;
    VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(huge_symbol, error));
    auto wrong_primary = std::make_shared<CheckedLinkedProgramMetadata>(*metadata);
    wrong_primary->set_primary_package(packages[0], 1);
    VJ_TEST_REQUIRE(!CheckedComponentProgram::freeze(source, 4096, error, nullptr, wrong_primary));
    const auto wide_unit=component->package_unit(packages[0]);
    VJ_TEST_REQUIRE(wide_unit && wide_unit->physical_slot(UINT64_MAX-1)==0 && wide_unit->physical_slot(7)==2 &&
        !wide_unit->contains_symbol(0) && !wide_unit->signature_word(UINT64_MAX));
    VJ_TEST_REQUIRE(!CheckedPackageUnit::create_view(packages[0], source, {{4,0},{5,0}}, error));
    VJ_TEST_REQUIRE(!CheckedPackageUnit::create_view(packages[0], source, {{4,0},{4,1}}, error));
    VJ_TEST_REQUIRE(!CheckedPackageUnit::create_view(packages[0], source, {{4,5}}, error));
    auto optimized = source->republish_optimized(error);
    VJ_TEST_REQUIRE(optimized); (void)validate(optimized, optimized->linked_metadata());
    std::cout << "explicit function layout: interleaved five-body/three-package result44, codec and optimized generation passed\n";
}
static void function_values_link_beyond_two_packages() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_FUNCTION,{0})}, {1}, error);
    VJ_TEST_REQUIRE(graph);
    std::array<CheckedProgramTables,3> tables;
    std::array<CheckedPackageId,3> ids{};
    for (unsigned n=0;n<3;++n) {
        ids[n].digest[0]=static_cast<std::uint8_t>(180+n);
        auto& t=tables[n];t.checked_types_=*graph;t.function_signatures_={*graph->identity(1)};
        t.function_results_={*graph->identity(0)};t.function_names_={"ownedValue"};t.functions_.resize(1);
        auto& b=t.functions_[0];b.descriptor.value_count=1;b.descriptor.result_type=VJ_CPP_SCALAR_INT;
        b.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=static_cast<std::int64_t>(42+n)}};
        b.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
        b.value_type_roots={*graph->identity(0)};
    }
    auto& caller=tables[0].functions_[0];caller.descriptor.value_count=2;
    caller.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=1u<<24,.target_function=1u<<24},
        {.opcode=VJ_CPP_OPCODE_CALL_INDIRECT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.left=0}};
    caller.blocks[0].instruction_count=2;caller.blocks[0].terminator.value=1;
    caller.value_type_roots={*graph->identity(1),*graph->identity(0)};
    CheckedLinkedProgramMetadata metadata;
    std::vector<CheckedProgramTablesLinker::StorageInput> inputs;
    for (unsigned n=0;n<3;++n) { VJ_TEST_REQUIRE(metadata.add_package(ids[n],error));VJ_TEST_REQUIRE(metadata.add_body({ids[n],0},error)); }
    for (unsigned n=0;n<3;++n)
        inputs.push_back({&tables[n],std::span(metadata.body_order()).subspan(n,1)});
    metadata.set_primary_package(ids[0],1);
    VJ_TEST_REQUIRE(metadata.add_relocation({{ids[0],0},{ids[2],0},0,*graph->identity(1),0,false,CheckedFunctionReferenceKind::FunctionValue},error));
    auto linked=CheckedProgramTablesLinker::link_closure(inputs,metadata,error);
    if (!linked) std::cerr << "three-package function-value baseline: " << error << '\n';
    VJ_TEST_REQUIRE(linked && linked->functions_[0].instructions[0].target_function==2);
    auto source=CheckedSourceProgram::publish_linked_storage(inputs,metadata,error);
    if (!source) std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto component=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(component);
    auto session=ComponentProductSession::create(component,32,4096,error);VJ_TEST_REQUIRE(session && session->execute(error));
    auto result=session->submit(0,error);VJ_TEST_REQUIRE(result);auto value=result->scalar(error);VJ_TEST_REQUIRE(value && value->bits==44);
    VJ_TEST_REQUIRE(session->close(error));
    auto encoded=CheckedLinkedProgramCodec::encode_local(*component,ids[0],error);
    VJ_TEST_REQUIRE(encoded);
    auto decoded=CheckedLinkedProgramCodec::decode(*encoded,error,ids[0]);
    VJ_TEST_REQUIRE(decoded && (*decoded)->reference_kind({ids[0],0},0)==CheckedFunctionReferenceKind::FunctionValue);
    VJ_TEST_REQUIRE(*(*decoded)->relocation_target({ids[0],0},0)==CheckedFunctionId(ids[2],0));
    for (unsigned mode=0;mode<8;++mode) {
        auto bad=*encoded;
        if (mode<3) bad[4]=static_cast<std::uint8_t>(mode+1);
        if (mode==3) bad[bad.size()-7]=2;
        if (mode==4) bad[bad.size()-8]=2;
        if (mode==5) bad[bad.size()-6]=1;
        if (mode==6) bad[44]=1;
        if (mode==7) bad.push_back(0);
        VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(bad,error));
    }
    for (std::size_t length=0;length<encoded->size();++length)
        VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(std::span<const std::uint8_t>(*encoded).first(length),error));
    std::swap(inputs[1],inputs[2]);
    auto permuted=CheckedProgramTablesLinker::link_closure(inputs,metadata,error);
    VJ_TEST_REQUIRE(permuted && permuted->functions_[0].instructions[0].target_function==1);
    // A late body and its proof belong to the source generation, not to the
    // first component. A second freeze may overlap the source transaction.
    std::swap(inputs[1], inputs[2]);
    CheckedLinkedProgramMetadata lazy_metadata;
    for (unsigned n = 0; n < 3; ++n) {
        VJ_TEST_REQUIRE(lazy_metadata.add_package(ids[n], error));
        VJ_TEST_REQUIRE(lazy_metadata.add_body({ids[n], 0}, error));
    }
    lazy_metadata.set_primary_package(ids[0], 1);
    const auto complete_body = linked->functions_[0];
    auto& lazy = tables[0].functions_[0];
    lazy = {}; lazy.descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
    lazy.descriptor.result_type = VJ_CPP_SCALAR_INT;
    unsigned publication_failures = 0;
    for (int budget = 0; budget < 256; ++budget) {
        auto owners = std::make_shared<std::vector<CheckedSourceProgram::StorageSource>>();
        for (unsigned n = 0; n < 3; ++n) {
            auto local = CheckedSourceProgram::publish_tables(tables[n], error);
            VJ_TEST_REQUIRE(local);
            owners->push_back(fixture_storage(ids[n],{},std::move(local)));
        }
        auto late_source = CheckedSourceProgram::publish_linked_storage(fixture_storage_inputs(*owners), lazy_metadata, error,
            nullptr, CheckedSourceProgram::PublicationTier::Baseline, owners);
        VJ_TEST_REQUIRE(late_source);
        auto first = CheckedComponentProgram::freeze(late_source, 4096, error);
        VJ_TEST_REQUIRE(first);
        auto proof = std::make_shared<const CheckedFunctionRelocationCatalog>(
            CheckedFunctionRelocationCatalog{{{ids[0],0},{ids[2],0},0,
                first->functions()[2].signature,0,false,CheckedFunctionReferenceKind::FunctionValue}});
        fail_after = budget; bool failed = false;
        try { VJ_TEST_REQUIRE(late_source->publish_materialized_body(0, complete_body, {}, error, true, proof)); }
        catch (const std::bad_alloc&) { failed = true; }
        fail_after = -1;
        if (failed) {
            ++publication_failures;
            const auto absent = late_source->published_materialization(0);
            VJ_TEST_REQUIRE(!absent.body && !absent.references && late_source->function_is_lazy(0));
            VJ_TEST_REQUIRE(late_source->publish_materialized_body(0, complete_body, {}, error, true, proof));
        }
        const auto published = late_source->published_materialization(0);
        VJ_TEST_REQUIRE(published.body && published.references == proof);
        VJ_TEST_REQUIRE(first->publish_deferred_body(0, {published.body, {}, false, {}}, error));
        auto second = CheckedComponentProgram::freeze(late_source, 4096, error);
        if (!second) std::cerr << "second component reference publication: " << error << '\n';
        const auto second_body=second ? second->body_certificate(0)->body : nullptr;
        // Freeze owns an immutable body snapshot; publication identity is
        // authenticated by the retained certificate and reference catalog,
        // not by aliasing the mutable source registry pointer.
        VJ_TEST_REQUIRE(second && second_body && second_body != published.body &&
            second_body->descriptor.value_count == published.body->descriptor.value_count &&
            second_body->instructions.size() == published.body->instructions.size() &&
            second_body->blocks.size() == published.body->blocks.size() &&
            second->body_certificate(0)->references == proof &&
            first->body_certificate(0)->references == proof);
        auto reused_session = ComponentProductSession::create(second, 32, 4096, error);
        VJ_TEST_REQUIRE(reused_session && reused_session->execute(error));
        auto reused_result = reused_session->submit(0, error);
        VJ_TEST_REQUIRE(reused_result && reused_result->scalar(error)->bits == 44);
        VJ_TEST_REQUIRE(reused_session->close(error));
        if (!failed) {
            auto registry_source = CheckedSourceProgram::publish_linked_storage(fixture_storage_inputs(*owners), lazy_metadata, error,
                nullptr, CheckedSourceProgram::PublicationTier::Baseline, owners);
            VJ_TEST_REQUIRE(registry_source);
            auto demanding = CheckedComponentProgram::freeze(registry_source, 4096, error);
            VJ_TEST_REQUIRE(demanding);
            const auto compiler_body = std::make_shared<const CheckedFunctionTables>(complete_body);
            const auto lowered = demanding->request_executable_body(0, {},
                [compiler_body](const CheckedBodyRequest&) {
                    return CheckedExecutableBodyJobRegistry::Result{compiler_body, {}, false, {}};
                });
            VJ_TEST_REQUIRE(lowered.succeeded() && demanding->ensure_function_plan(0, error));
            const auto canonical = registry_source->published_materialization(0);
            VJ_TEST_REQUIRE(canonical.body && canonical.body != compiler_body);
            auto registry_reuse = CheckedComponentProgram::freeze(registry_source, 4096, error);
            if (!registry_reuse) std::cerr << "registry component reuse: " << error << '\n';
            const auto registry_body=registry_reuse ? registry_reuse->body_certificate(0)->body : nullptr;
            VJ_TEST_REQUIRE(registry_reuse && registry_body && registry_body != canonical.body &&
                registry_body->descriptor.value_count == canonical.body->descriptor.value_count &&
                registry_body->instructions.size() == canonical.body->instructions.size() &&
                registry_body->blocks.size() == canonical.body->blocks.size() &&
                registry_reuse->body_certificate(0)->references == canonical.references);
            VJ_TEST_REQUIRE(registry_source->executable_body_jobs()->published_body({ids[0],0}) == compiler_body);
            auto newer_generation = std::array<std::uint8_t,32>{}; newer_generation[0] = 93;
            const auto jobs = registry_source->executable_body_jobs();
            VJ_TEST_REQUIRE(jobs->register_generation(ids[0], newer_generation, error));
            CheckedBodyRequest newer{}; newer.package = ids[0]; newer.function = {ids[0],0};
            newer.package_generation = newer_generation;
            VJ_TEST_REQUIRE(jobs->get_or_lower(newer, [compiler_body](const CheckedBodyRequest&) {
                return CheckedExecutableBodyJobRegistry::Result{compiler_body, {}, false, {}};
            }).succeeded());
            VJ_TEST_REQUIRE(!CheckedComponentProgram::freeze(registry_source, 4096, error) &&
                error.find("stale package generation") != std::string::npos);
            for (unsigned mismatch = 0; mismatch < 6; ++mismatch) {
                auto bad_source = CheckedSourceProgram::publish_linked_storage(fixture_storage_inputs(*owners), lazy_metadata, error,
                    nullptr, CheckedSourceProgram::PublicationTier::Baseline, owners);
                VJ_TEST_REQUIRE(bad_source);
                auto bad_rows = std::make_shared<CheckedFunctionRelocationCatalog>(*proof);
                if (mismatch == 0) (*bad_rows)[0].kind = CheckedFunctionReferenceKind::DirectCall;
                if (mismatch == 1) ++(*bad_rows)[0].argument_count;
                if (mismatch == 2) (*bad_rows)[0].asynchronous = true;
                if (mismatch == 3) (*bad_rows)[0].signature_word = 0;
                if (mismatch == 4) bad_rows->clear();
                if (mismatch == 5) bad_rows->push_back((*bad_rows)[0]);
                VJ_TEST_REQUIRE(bad_source->publish_materialized_body(0, complete_body, {}, error, true, bad_rows));
                VJ_TEST_REQUIRE(!CheckedComponentProgram::freeze(bad_source, 4096, error) && !error.empty());
            }
            // Freeze can linearize before or after the paired publication.
            auto concurrent_source = CheckedSourceProgram::publish_linked_storage(fixture_storage_inputs(*owners), lazy_metadata, error,
                nullptr, CheckedSourceProgram::PublicationTier::Baseline, owners);
            VJ_TEST_REQUIRE(concurrent_source);
            std::promise<void> start; auto ready = start.get_future();
            auto freezing = std::async(std::launch::async, [&] {
                ready.wait(); std::string own_error;
                return CheckedComponentProgram::freeze(concurrent_source, 4096, own_error);
            });
            start.set_value();
            VJ_TEST_REQUIRE(concurrent_source->publish_materialized_body(0, complete_body, {}, error, true, proof));
            VJ_TEST_REQUIRE(freezing.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
            const auto concurrent = freezing.get(); VJ_TEST_REQUIRE(concurrent);
            VJ_TEST_REQUIRE(concurrent->ensure_function_plan(0, error));
            VJ_TEST_REQUIRE(concurrent->body_certificate(0)->references == proof);
            break;
        }
    }
    VJ_TEST_REQUIRE(publication_failures > 1);
    std::cout << "source reference/body publication: reuse, concurrent freeze and "
        << publication_failures << " allocation failures recovered\n";
    // Equal signatures are insufficient: the declared package identity wins.
    std::cout<<"three-package explicit function owner: result44, permutation, VJLK6 and strict negative/truncation cases passed\n";
}
static void compact_storage_extraction_is_transactional() {
    std::vector<Function> functions(2);
    functions[0].value_types = {ScalarType::Int, ScalarType::Float};
    functions[1].value_types = {ScalarType::Function, ScalarType::Handle};
    const std::vector<std::vector<ScalarType>> expected{functions[0].value_types, functions[1].value_types};
    fail_after = 0; bool failed = false;
    try { (void)extract_cfg_storage_types(functions); }
    catch (const std::bad_alloc&) { failed = true; }
    fail_after = -1;
    VJ_TEST_REQUIRE(failed && functions[0].value_types == expected[0] && functions[1].value_types == expected[1]);
    VJ_TEST_REQUIRE(extract_cfg_storage_types(functions) == expected);
    VJ_TEST_REQUIRE(functions[0].value_types.empty() && functions[1].value_types.empty());
}
static void canonical_type_identity_uses_its_existing_owner() {
    static_assert(noexcept(std::declval<const CheckedTypeGraph&>().canonical_node(0)));
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_VOID)}, {0, 1, 2}, error);
    VJ_TEST_REQUIRE(graph && graph->identity(0) == graph->identity(1));
    const auto verify = [](const CheckedTypeGraph& source) {
        const auto previous = [&](std::uint32_t word) -> std::optional<std::uint32_t> {
            if (!word) return std::nullopt;
            for (std::uint32_t node = 0; node < source.nodes().size(); ++node)
                if (source.identity(node) == word) return node;
            return std::nullopt;
        };
        for (std::uint32_t node = 0; node < source.nodes().size(); ++node) {
            VJ_TEST_REQUIRE(source.canonical_node(node + 1) == previous(node + 1));
            const auto identity = source.identity(node);
            VJ_TEST_REQUIRE(identity && source.canonical_node(*identity) == previous(*identity));
        }
        for (const auto invalid : {0u, UINT32_MAX, UINT32_MAX - 1})
            VJ_TEST_REQUIRE(!source.canonical_node(invalid));
    };
    verify(*graph);
    VJ_TEST_REQUIRE(!graph->canonical_node(2)); // Raw alias node is not an identity.
    auto copy = *graph;
    verify(copy);
    fail_after = 0;
    VJ_TEST_REQUIRE(copy.canonical_node(1) == 0 && !copy.canonical_node(2));
    fail_after = -1;
    auto cycle = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_ARRAY, {0}),
        fixture::node(IR_TYPE_ARRAY, {1}), fixture::node(IR_TYPE_I64)}, {0, 1, 2}, error);
    VJ_TEST_REQUIRE(cycle && cycle->equivalent(0, 1));
    verify(*cycle);
    auto left = fixture::node(IR_TYPE_STRUCT, {0});
    left.field_names = {"value"}; left.name = "HostRecord"; left.nominal_declaration_id = 1;
    left.defining_module = "host-fixture"; left.has_declaration_offset = true; left.declaration_offset = 1;
    auto right = left; right.nominal_declaration_id = 2; right.declaration_offset = 2;
    auto hosts = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),
        std::move(left), std::move(right)}, {0, 1, 2}, error);
    VJ_TEST_REQUIRE(hosts && !hosts->equivalent(1, 2));
    verify(*hosts);
    VJ_TEST_REQUIRE(hosts->canonical_node(3) == 2);
    VJ_TEST_REQUIRE(hosts->merge_representatives(1, 2));
    verify(*hosts);
    VJ_TEST_REQUIRE(!hosts->canonical_node(3) && hosts->canonical_node(2) == 1);
    VJ_TEST_REQUIRE(copy.canonical_node(3) == 2); // Other graph keeps its own identity.
}
enum class CounterInitializerFailure { None, Pump, Terminal };
static std::shared_ptr<const CheckedComponentProgram> counter_program(bool converting=false,
    CounterInitializerFailure initializer_failure=CounterInitializerFailure::None,
    bool floating_arithmetic=false){
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_VOID),
        fixture::node(IR_TYPE_FUNCTION,{0}),fixture::node(IR_TYPE_FUNCTION,{1}),fixture::node(IR_TYPE_FUNCTION,{0,0}),
        fixture::node(IR_TYPE_F64),fixture::node(IR_TYPE_FUNCTION,{5}),fixture::node(IR_TYPE_I1),fixture::node(IR_TYPE_STRING)},{2,3,4,6,7,8},error);VJ_TEST_REQUIRE(graph);
    CheckedProgramTables t;t.checked_types_=*graph;t.function_signatures_={*graph->identity(2),*graph->identity(3),*graph->identity(2),*graph->identity(2),*graph->identity(4)};
    t.function_results_={*graph->identity(0),*graph->identity(1),*graph->identity(0),*graph->identity(0),*graph->identity(0)};
    t.function_names_={"counter","initializeCounter","addTen","uninitializedRead","identity"};t.functions_.resize(5);
    t.global_types_={*graph->identity(0),*graph->identity(0)};t.globals_={{VJ_CPP_SCALAR_INT,0,{}},{VJ_CPP_SCALAR_INT,0,{}}};t.initializers_={1};
    CheckedPackageId counter_data{}; counter_data.digest[0] = 239;
    t.global_bindings_ = {{{counter_data,0},CheckedGlobalRole::Definition},
                          {{counter_data,1},CheckedGlobalRole::Definition}};
    auto& b=t.functions_[0];b.descriptor.value_count=3;b.descriptor.result_type=VJ_CPP_SCALAR_INT;
    b.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL,.result=0,.result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=1},
        {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.left=0,.right=1},
        {.opcode=VJ_CPP_OPCODE_STORE_GLOBAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_INT,.left=2}};
    b.blocks={{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    t.functions_[2]=b;t.functions_[2].instructions[1].immediate=10;
    auto& init=t.functions_[1];init.descriptor.value_count=1;init.descriptor.result_type=VJ_CPP_SCALAR_VOID;
    init.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=100},
        {.opcode=VJ_CPP_OPCODE_STORE_GLOBAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_INT,.left=0}};
    init.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    auto& bad=t.functions_[3];bad.descriptor.value_count=1;bad.descriptor.result_type=VJ_CPP_SCALAR_INT;
    bad.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL,.result=0,.result_type=VJ_CPP_SCALAR_INT,.local_slot=1}};
    bad.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& child=t.functions_[4];child.descriptor.value_count=3;child.descriptor.local_count=1;child.descriptor.result_type=VJ_CPP_SCALAR_INT;
    child.parameters={{0,VJ_CPP_SCALAR_INT,0}};
    child.value_type_roots={0,0,0};child.local_type_roots={0};
    child.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=0},
        {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.left=0,.right=1}};
    child.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    if(initializer_failure!=CounterInitializerFailure::None){
        // The independent entry would succeed, making swallowed pump and
        // terminal failures observable through the same product contract.
        if(initializer_failure==CounterInitializerFailure::Pump){
            init.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL,.result=0,
                .result_type=VJ_CPP_SCALAR_INT,.local_slot=1}};
        }else{
            VJ_TEST_REQUIRE(t.literals_.append("INITIALIZER_FAILURE: "+std::string(128,'x'),error)==0);
            init.descriptor.value_count=2;
            init.instructions={{.opcode=VJ_CPP_OPCODE_BOOL_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_BOOL},
                {.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_STRING},
                {.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID,
                    .host_module_index=vj_core_host_module,
                    .host_function_ordinal=static_cast<unsigned>(VJCompilerHostIdentity::Assert),
                    .host_result_type_index=static_cast<unsigned>(VJCompilerHostType::Void),
                    .call_argument_count=2}};
            init.call_arguments={{0},{1}};
        }
        init.blocks[0].instruction_count=static_cast<unsigned>(init.instructions.size());
        b.descriptor.value_count=1;
        b.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,
            .result_type=VJ_CPP_SCALAR_INT,.immediate=44}};
        b.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    }
    if(converting){
        t.function_signatures_[0]=*graph->identity(6);t.function_results_[0]=*graph->identity(5);
        auto& converted=t.functions_[0];converted.descriptor.value_count=4;converted.descriptor.result_type=VJ_CPP_SCALAR_FLOAT;
        converted.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_TO_FLOAT,.result=3,.result_type=VJ_CPP_SCALAR_FLOAT,.left=2});
        converted.blocks[0].instruction_count=5;converted.blocks[0].terminator.value=3;
        converted.blocks[0].terminator.result_type=VJ_CPP_SCALAR_FLOAT;
        if (floating_arithmetic) {
            converted.descriptor.value_count=10;
            converted.value_type_roots={*graph->identity(0),*graph->identity(0),*graph->identity(0),
                *graph->identity(5),*graph->identity(5),*graph->identity(5),*graph->identity(5),
                *graph->identity(5),*graph->identity(5),*graph->identity(5)};
            converted.instructions.push_back({.opcode=VJ_CPP_OPCODE_FLOAT_CONSTANT,.result=4,
                .result_type=VJ_CPP_SCALAR_FLOAT,.immediate=std::bit_cast<std::int64_t>(2.0)});
            converted.instructions.push_back({.opcode=VJ_CPP_OPCODE_ADD_FLOAT,.result=5,
                .result_type=VJ_CPP_SCALAR_FLOAT,.left=3,.right=4});
            converted.instructions.push_back({.opcode=VJ_CPP_OPCODE_SUBTRACT_FLOAT,.result=6,
                .result_type=VJ_CPP_SCALAR_FLOAT,.left=5,.right=4});
            converted.instructions.push_back({.opcode=VJ_CPP_OPCODE_MULTIPLY_FLOAT,.result=7,
                .result_type=VJ_CPP_SCALAR_FLOAT,.left=6,.right=4});
            converted.instructions.push_back({.opcode=VJ_CPP_OPCODE_DIVIDE_FLOAT,.result=8,
                .result_type=VJ_CPP_SCALAR_FLOAT,.left=7,.right=4});
            converted.instructions.push_back({.opcode=VJ_CPP_OPCODE_NEGATE_FLOAT,.result=9,
                .result_type=VJ_CPP_SCALAR_FLOAT,.left=8});
            converted.blocks[0].instruction_count=11;
            converted.blocks[0].terminator.value=9;
        }
        t.function_signatures_.push_back(*graph->identity(6));t.function_results_.push_back(*graph->identity(5));
        t.function_names_.push_back("callConvertedCounter");t.functions_.emplace_back();
        auto& wrapper=t.functions_.back();wrapper.descriptor.value_count=2;wrapper.descriptor.result_type=VJ_CPP_SCALAR_FLOAT;
        wrapper.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=0},
            {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=1,.result_type=VJ_CPP_SCALAR_FLOAT,.left=0,.target_function=0}};
        wrapper.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_FLOAT}}};
    }
    auto metadata=std::make_shared<CheckedLinkedProgramMetadata>();
    VJ_TEST_REQUIRE(metadata->add_package(counter_data,error));
    for(std::uint32_t i=0;i<t.functions_.size();++i)
        VJ_TEST_REQUIRE(metadata->add_body({counter_data,i},error));
    metadata->set_primary_package(counter_data,static_cast<std::uint32_t>(t.functions_.size()));
    if(converting) {
        VJ_TEST_REQUIRE(metadata->add_relocation({{counter_data,5},{counter_data,0},0,
            t.function_signatures_[0],0,false,CheckedFunctionReferenceKind::FunctionValue},error));
        VJ_TEST_REQUIRE(metadata->add_relocation({{counter_data,5},{counter_data,0},1,
            t.function_signatures_[0],0,false},error));
    }
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,nullptr,{},{},{},metadata);
    if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto code=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(code);
    VJ_TEST_REQUIRE(!code->root_liveness_materialized(0));
    VJ_TEST_REQUIRE(code->root_liveness(0,error));
    const auto first_root_build_millis=code->root_liveness_build_millis(0);
    VJ_TEST_REQUIRE(code->root_liveness_materialized(0));
    VJ_TEST_REQUIRE(first_root_build_millis>=0.0);
    VJ_TEST_REQUIRE(code->root_liveness(0,error));
    VJ_TEST_REQUIRE(code->root_liveness_build_millis(0)==first_root_build_millis);
    return code;
}
static void unicode_trim_ascii_fast_path_preserves_unicode_semantics() {
    constexpr std::string_view header="header-value";
    const auto plain=unicode_trim_space(header);
    VJ_TEST_REQUIRE(plain==header && plain.data()==header.data());
    VJ_TEST_REQUIRE(unicode_trim_space(" \tHeader\r\n")=="Header");
    VJ_TEST_REQUIRE(unicode_trim_space("\xe3\x80\x80hello\xc2\xa0")=="hello");
    VJ_TEST_REQUIRE(unicode_trim_space("\xe3\x80\x80 \t").empty());
    std::cout<<"Unicode trim ASCII fast path and Unicode fallback semantics passed\n";
}
static void native_baseline_lazy_entry_publication_is_thread_safe() {
    constexpr std::size_t thread_count = 8;
    std::string error;
    auto program = counter_program();
    VJ_TEST_REQUIRE(program->ensure_function_plan(4, error) && error.empty());
    const auto& layout = *program->functions()[4].executable->frame;
    auto code = ComponentBaselineCode::compile(program, error);
    VJ_TEST_REQUIRE(code && error.empty());

    std::array<std::vector<std::uint64_t>, thread_count> words;
    std::array<std::vector<std::uint8_t>, thread_count> initialized;
    std::array<std::vector<std::uint64_t>, thread_count> staging;
    std::array<std::vector<std::uint8_t>, thread_count> destinations;
    std::array<ComponentNativeFrame, thread_count> frames{};
    std::array<ComponentNativeCursor, thread_count> cursors{};
    std::array<ComponentNativeControl, thread_count> controls{};
    std::array<std::string, thread_count> errors;
    std::array<bool, thread_count> passed{};
    for (std::size_t i = 0; i < thread_count; ++i) {
        words[i].resize(layout.ranges().words);
        initialized[i].resize(layout.ranges().values.size());
        staging[i].resize(layout.ranges().words);
        destinations[i].resize(layout.ranges().values.size());
        words[i][layout.ranges().values[0].offset] = 42;
        initialized[i][0] = 1;
        frames[i] = ComponentNativeFrame{
            .words = words[i].data(), .initialized = initialized[i].data(),
            .staging = staging[i].data(), .destinations = destinations[i].data(),
            .word_count = words[i].size(), .value_count = initialized[i].size(),
            .helper_context = &errors[i],
            .publish_reference = +[](void*, std::uint32_t, std::uint64_t) noexcept {
                return ComponentNativeHelperStatus::Handoff;
            },
            .parallel_transfer = +[](void*, const ComponentTransfer*, std::uint64_t) noexcept {
                return ComponentNativeHelperStatus::Handoff;
            },
            .synchronous_operation = +[](void*, const ComponentOperationPlan*) noexcept {
                return ComponentNativeHelperStatus::Handoff;
            },
            .synchronous_operation_batch = +[](void*, const ComponentOperationPlan*, std::uint64_t) noexcept {
                return ComponentNativeHelperStatus::Handoff;
            }
        };
        controls[i] = ComponentNativeControl{32};
    }

    std::barrier start(static_cast<std::ptrdiff_t>(thread_count));
    std::array<std::thread, thread_count> workers;
    for (std::size_t i = 0; i < thread_count; ++i) {
        workers[i] = std::thread([&, i] {
            start.arrive_and_wait();
            passed[i] = run_test_native(code,4, frames[i], cursors[i], controls[i], errors[i]) &&
                controls[i].exit == ComponentNativeExit::Return && initialized[i][2] &&
                words[i][layout.ranges().values[2].offset] == 42;
        });
    }
    for (auto& worker : workers) worker.join();
    for (std::size_t i = 0; i < thread_count; ++i)
        VJ_TEST_REQUIRE(passed[i] && errors[i].empty());
    std::cout << "concurrent lazy baseline entry publication preserves owner lifetime and result passed\n";
}
static void initializer_failure_faults_product_before_entry() {
    for(const auto failure:{CounterInitializerFailure::Pump,CounterInitializerFailure::Terminal}){
        std::string error;
        auto session=ComponentProductSession::create(counter_program(false,failure),32,4096,error);
        VJ_TEST_REQUIRE(session && error.empty());
        const auto result=session->execute(error);
        VJ_TEST_REQUIRE(!result);
        VJ_TEST_REQUIRE(error.find("initializer 1: ")==0);
        VJ_TEST_REQUIRE(error.find(failure==CounterInitializerFailure::Pump
            ? "global" : "INITIALIZER_FAILURE")!=std::string::npos);
        VJ_TEST_REQUIRE(!session->execute(error));
        VJ_TEST_REQUIRE(!session->submit(0,error));
        VJ_TEST_REQUIRE(session->close(error) && session->close(error));
    }
    std::cout << "initializer pump and terminal failures prevent entry and session retries passed\n";
}
static void initializer_diagnostic_allocation_failure_cannot_retry() {
    std::string error;
    auto session=ComponentProductSession::create(
        counter_program(false,CounterInitializerFailure::Terminal),32,4096,error);
    VJ_TEST_REQUIRE(session && error.empty());
    struct Probe {std::string* error;unsigned begins=0;bool armed=false;} probe{&error};
    struct Hook {
        Probe& probe;
        static void phase(const char* name,void* opaque){
            auto& value=*static_cast<Probe*>(opaque);
            if(std::string_view(name)=="cpp.initializers.begin")++value.begins;
            if(!value.armed && std::string_view(name)=="cpp.scheduler.advance" &&
                value.error->find("INITIALIZER_FAILURE")!=std::string::npos){
                value.armed=true;
                fail_after=0;
            }
        }
        explicit Hook(Probe& value):probe(value){
            vj::runtime::startup_trace_set_phase_hook(phase,&probe);
        }
        ~Hook(){vj::runtime::startup_trace_clear_phase_hook(phase,&probe);}
    } hook(probe);
    bool oom=false;
    try{(void)session->execute(error);}catch(const std::bad_alloc&){oom=true;}
    fail_after=-1;
    VJ_TEST_REQUIRE(oom && probe.armed && probe.begins==1);
    VJ_TEST_REQUIRE(!session->execute(error) && !session->submit(0,error));
    VJ_TEST_REQUIRE(probe.begins==1);
    VJ_TEST_REQUIRE(session->close(error) && session->close(error));
    std::cout << "initializer failure diagnostic allocation cannot restart initialization passed\n";
}
static void accepted_activation_allocation_failure_cannot_retry() {
    for(const bool resubmission:{false,true}){
        std::string error;
        auto session=ComponentProductSession::create(counter_program(),32,4096,error);
        VJ_TEST_REQUIRE(session && error.empty());
        std::optional<ComponentProductResult> retained;
        if(resubmission){
            retained=session->execute(error);
            VJ_TEST_REQUIRE(retained && retained->scalar(error)->bits==101);
        }
        struct Probe {unsigned accepted=0;bool armed=false;} probe;
        struct Hook {
            Probe& probe;
            static void phase(const char* name,void* opaque){
                auto& value=*static_cast<Probe*>(opaque);
                if(std::string_view(name)=="cpp.scheduler-drive.after-initializers")++value.accepted;
                if(value.accepted && !value.armed && std::string_view(name)=="cpp.scheduler.advance"){
                    value.armed=true;
                    fail_after=0;
                }
            }
            explicit Hook(Probe& value):probe(value){vj::runtime::startup_trace_set_phase_hook(phase,&probe);}
            ~Hook(){vj::runtime::startup_trace_clear_phase_hook(phase,&probe);}
        } hook(probe);
        bool oom=false;
        try{
            if(resubmission)(void)session->submit(2,error);
            else (void)session->execute(error);
        }catch(const std::bad_alloc&){oom=true;}
        fail_after=-1;
        VJ_TEST_REQUIRE(oom && probe.armed && probe.accepted==1);
        const auto retry=resubmission?session->submit(2,error):session->execute(error);
        VJ_TEST_REQUIRE(!retry && probe.accepted==1);
        VJ_TEST_REQUIRE(session->close(error) && session->close(error));
        if(retained)VJ_TEST_REQUIRE(retained->scalar(error)->bits==101);
    }
    std::cout << "accepted root allocation failure prevents execute and submit retries passed\n";
}
static void coalesced_publication_preserves_terminal_kind() {
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_I1),
        fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_VOID),fixture::node(IR_TYPE_F64),
        fixture::node(IR_TYPE_TASK,{2}),fixture::node(IR_TYPE_FUNCTION,{5})},{6,2,3,4,0,1},error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_signatures_={*graph->identity(6)};
    tables.function_results_={*graph->identity(2)};
    tables.function_names_={"returnValue"};tables.functions_.resize(1);
    auto& body=tables.functions_[0];body.descriptor.value_count=1;
    body.descriptor.asynchronous=1;body.descriptor.result_type=VJ_CPP_SCALAR_INT;
    body.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,
        .result_type=VJ_CPP_SCALAR_INT,.immediate=44}};
    body.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);
    VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
    auto runtime=ComponentJobRuntime::create(program,32,4096,error);VJ_TEST_REQUIRE(runtime);
    VJ_TEST_REQUIRE(program->ensure_function_plan(0,error));
    const std::array<std::span<const std::uint64_t>,0> arguments{};
    auto failed=runtime->scheduler().submit_root(0,arguments,error,runtime->tiers(),runtime->operations());
    auto healthy=runtime->scheduler().submit_root(0,arguments,error,runtime->tiers(),runtime->operations());
    VJ_TEST_REQUIRE(failed && healthy);
    using Failure=ComponentTaskStore::FailureKind;
    std::optional<Failure> failed_kind,healthy_kind;
    unsigned callbacks=0;
    std::optional<ComponentJobScheduler::Id> reused_id;
    bool reused_notified=false;
    ComponentJobPump pump(*runtime,{},[&](auto id,auto failure){
        ++callbacks;
        if(id==failed->id)failed_kind=failure;
        else if(id==healthy->id)healthy_kind=failure;
        else {
            VJ_TEST_REQUIRE(reused_id && id==*reused_id && failure==Failure::None && !reused_notified);
            reused_notified=true;
        }
    });
    // Admission and executable metadata are ready before injection. The scalar
    // body has no host/allocation effects; result construction belongs to the
    // scheduler's fused Return settlement, before any advance phase event.
    fail_after=0;
    const auto progressed=pump.pump(ComponentJobRuntime::product_quantum,error);
    const bool injected=fail_after<0;
    fail_after=-1;
    VJ_TEST_REQUIRE(progressed && injected && callbacks==2);
    VJ_TEST_REQUIRE(runtime->tasks()->state(failed->task,error)==ComponentTaskStore::State::Rejected);
    VJ_TEST_REQUIRE(runtime->tasks()->failure_kind(failed->task,error)==Failure::OutOfMemory);
    VJ_TEST_REQUIRE(failed_kind==Failure::OutOfMemory && healthy_kind==Failure::None);
    VJ_TEST_REQUIRE(runtime->tasks()->state(healthy->task,error)==ComponentTaskStore::State::Fulfilled);
    const auto valid_result=[](auto words,std::string&){return words.size()==1 && words[0]==44;};
    VJ_TEST_REQUIRE(runtime->tasks()->borrow_result(healthy->task,valid_result,error));
    auto reused=runtime->scheduler().submit_root(0,arguments,error,runtime->tiers(),runtime->operations());
    VJ_TEST_REQUIRE(reused && reused->id!=failed->id && reused->id!=healthy->id);
    reused_id=reused->id;
    VJ_TEST_REQUIRE(pump.pump(ComponentJobRuntime::product_quantum,error) && callbacks==3 && reused_notified);
    VJ_TEST_REQUIRE(runtime->tasks()->state(reused->task,error)==ComponentTaskStore::State::Fulfilled);
    VJ_TEST_REQUIRE(runtime->tasks()->borrow_result(reused->task,valid_result,error));
    VJ_TEST_REQUIRE(runtime->scheduler().shutdown(error));
    std::cout << "coalesced publication OOM preserves terminal kind, independent root and slot reuse passed\n";
}
static void ordinary_runtime_ignores_retired_tier_selector() {
    struct Environment final {
        std::optional<std::string> previous;
        Environment() {
            if (const char* value=std::getenv("VJ_COMPONENT_TIER_POLICY")) previous=value;
        }
        ~Environment() {
            if (previous) (void)setenv("VJ_COMPONENT_TIER_POLICY",previous->c_str(),1);
            else (void)unsetenv("VJ_COMPONENT_TIER_POLICY");
        }
    } restore;
    std::string error;
    auto program=counter_program();
    const char* values[]{"typed-slot","native-baseline","tiered-jit","trace","full","unknown","",nullptr};
    for (const char* value:values) {
        VJ_TEST_REQUIRE(value ? setenv("VJ_COMPONENT_TIER_POLICY",value,1)==0 :
            unsetenv("VJ_COMPONENT_TIER_POLICY")==0);
        for (const bool aot:{false,true}) {
            auto session=ComponentProductSession::create(program,32,4096,error,{},stdout,{},nullptr,nullptr,aot);
            VJ_TEST_REQUIRE(session && error.empty());
            const auto tiers=session->runtime()->tiers();
            VJ_TEST_REQUIRE(!tiers->promotion_enabled() && !tiers->native_for_progress(0));
            auto first=session->execute(error);
            const auto scalar=first?first->scalar(error):std::nullopt;
            VJ_TEST_REQUIRE(scalar && scalar->bits==101 && tiers->promotion_enabled());
            if (aot) VJ_TEST_REQUIRE(tiers->native_for_progress(0));
            // Unit feedback isolates eligibility. CLI promotion checks use
            // actual execution and verify target JIT/trace instructions.
            tiers->observe_execution(0,static_cast<std::uint64_t>(ComponentExecutionTiers::trace_promotion_threshold)*
                ComponentExecutionTiers::work_feedback_quantum);
            // AOT owns its packaged native catalog and must not manufacture a
            // second JIT publication path. Ordinary source/program sessions
            // still become JIT candidates from the same checked feedback.
            VJ_TEST_REQUIRE(aot ? !tiers->jit_candidate(0) : tiers->jit_candidate(0));
            auto later=session->submit(2,error);
            const auto later_scalar=later?later->scalar(error):std::nullopt;
            VJ_TEST_REQUIRE(later_scalar && later_scalar->bits==111);
            VJ_TEST_REQUIRE(session->close(error));
            tiers->retire();
            tiers->enable_native_promotion();
            VJ_TEST_REQUIRE(!tiers->promotion_enabled() && !tiers->jit_candidate(0) &&
                !tiers->native_for_progress(0) && !tiers->promote_trace_for_invocation(0));
        }
    }
    std::cout << "unified tier admission ignores retired environment selector and preserves initializer effects passed\n";
}
static void cold_aot_uses_packaged_code_without_hot_feedback() {
    std::string error;
    auto program=counter_program();
    auto code=ComponentBaselineCode::compile(program,error,nullptr,nullptr,true);
    VJ_TEST_REQUIRE(code && error.empty());
    using Tiers=ComponentExecutionTiers;
    auto ordinary=Tiers::create(program,code,error);
    auto packaged=Tiers::create(program,code,error,nullptr,nullptr,true);
    VJ_TEST_REQUIRE(ordinary && packaged && error.empty());
    VJ_TEST_REQUIRE(!packaged->promotion_enabled() && !packaged->native_for_progress(0));
    VJ_TEST_REQUIRE(!packaged->promote_native_for_invocation(0) && !packaged->promote_optimized_for_invocation(0));
    ordinary->enable_native_promotion();
    packaged->enable_native_promotion();
    VJ_TEST_REQUIRE(!ordinary->promote_native_for_invocation(0) && !ordinary->native_for_progress(0));
    VJ_TEST_REQUIRE(!ordinary->promote_optimized_for_invocation(0));
    // The AOT owner already pins its checked catalog. Merely enabling use
    // must not demand synthetic invocations or work before its first root.
    VJ_TEST_REQUIRE(packaged->native_for_progress(0));
    VJ_TEST_REQUIRE(packaged->promote_native_for_invocation(0));
    VJ_TEST_REQUIRE(packaged->promote_optimized_for_invocation(0));
    VJ_TEST_REQUIRE(!packaged->jit_candidate(0) && !packaged->promote_trace_for_invocation(0));
    fail_after=0;
    const bool allocation_free=packaged->native_for_progress(0) &&
        packaged->promote_optimized_for_invocation(0) && fail_after==0;
    fail_after=-1;
    VJ_TEST_REQUIRE(allocation_free);
    packaged->retire();
    packaged->enable_native_promotion();
    VJ_TEST_REQUIRE(!packaged->promotion_enabled() && !packaged->native_for_progress(0));
    VJ_TEST_REQUIRE(!packaged->promote_native_for_invocation(0) && !packaged->promote_optimized_for_invocation(0));
    auto session=ComponentProductSession::create(program,32,4096,error,{},stdout,{},nullptr,nullptr,true);
    VJ_TEST_REQUIRE(session && !session->runtime()->tiers()->promotion_enabled());
    struct Probe {const Tiers* tiers;unsigned begins=0,ends=0;bool disabled=true;} probe{session->runtime()->tiers().get()};
    struct Hook {
        Probe& probe;
        static void phase(const char* name,void* opaque){
            auto& state=*static_cast<Probe*>(opaque);
            const std::string_view event(name);
            if(event=="cpp.initializers.begin" || event=="cpp.initializers.complete"){
                if(event=="cpp.initializers.begin")++state.begins;else ++state.ends;
                state.disabled=state.disabled && !state.tiers->promotion_enabled() && !state.tiers->native_for_progress(0);
            }
        }
        explicit Hook(Probe& state):probe(state){vj::runtime::startup_trace_set_phase_hook(phase,&probe);}
        ~Hook(){vj::runtime::startup_trace_clear_phase_hook(phase,&probe);}
    } hook(probe);
    auto first=session->execute(error);
    const auto first_value=first?first->scalar(error):std::nullopt;
    VJ_TEST_REQUIRE(first_value && first_value->bits==101);
    VJ_TEST_REQUIRE(probe.begins==1 && probe.ends==1 && probe.disabled);
    auto later=session->submit(2,error);
    const auto later_value=later?later->scalar(error):std::nullopt;
    VJ_TEST_REQUIRE(later_value && later_value->bits==111);
    VJ_TEST_REQUIRE(probe.begins==1 && probe.ends==1);
    VJ_TEST_REQUIRE(session->close(error));
    const auto retained=first->scalar(error);
    VJ_TEST_REQUIRE(retained && retained->bits==101);
    std::cout << "cold AOT availability, retirement, first root and initializer-once result passed\n";
}
static CheckedStorageUnitId fixture_unit_id(unsigned tag) {
    CheckedStorageUnitId id;id.digest[0]=static_cast<std::uint8_t>(tag);return id;
}
static void module_initialization_graph_preserves_consumer_reachability() {
    std::string error;
    CheckedPackageId package;package.digest[0]=91;
    const auto owner=[&](unsigned tag) {
        CheckedModuleOwner value;value.package=package;
        value.identity[0]=static_cast<std::uint8_t>(tag);value.generation[0]=99;return value;
    };
    const auto app=owner(1),local=owner(2),provider=owner(3),shared=owner(4),
        factory=owner(5),dormant=owner(6),empty=owner(7);
    const CheckedFunctionId local_init{package,1},provider_init{package,2},
        shared_init{package,3},dormant_init{package,4},local_second{package,5};
    CheckedLinkedProgramMetadata metadata;
    VJ_TEST_REQUIRE(metadata.add_package(package,error));
    for (const auto& module:{app,local,provider,shared,factory,dormant,empty})
        VJ_TEST_REQUIRE(metadata.add_module_owner(module,error));
    for (const auto& function:{local_init,provider_init,shared_init,dormant_init,local_second})
        VJ_TEST_REQUIRE(metadata.add_body(function,error));
    // A body-free re-export root preserves the provider's shared dependency.
    std::vector<CheckedModuleInitialization> rows{
        {factory,{dormant,provider},{}},{dormant,{}, {dormant_init}},
        {app,{local,empty},{}},{empty,{provider},{}},
        {local,{shared},{local_init,local_second}},
        {provider,{shared},{provider_init}},{shared,{}, {shared_init}}};
    const std::vector<CheckedInitializerOwner> authority{
        {local_init,local},{provider_init,provider},{shared_init,shared},
        {dormant_init,dormant},{local_second,local}};
    auto admitted=CheckedModuleInitializationGraph::admit(rows,authority,metadata,error);
    VJ_TEST_REQUIRE(admitted);
    const std::vector expected{shared_init,local_init,local_second,provider_init};
    VJ_TEST_REQUIRE(admitted->schedule(app,error)==expected);
    VJ_TEST_REQUIRE(admitted->schedule(factory,error)==
        (std::vector{dormant_init,shared_init,provider_init}));
    VJ_TEST_REQUIRE(admitted->schedule(empty,error)==(std::vector{shared_init,provider_init}));
    auto reversed=rows;std::reverse(reversed.begin(),reversed.end());
    auto reordered=CheckedModuleInitializationGraph::admit(reversed,authority,metadata,error);
    VJ_TEST_REQUIRE(reordered && reordered->modules()==admitted->modules() && reordered->schedule(app,error)==expected);
    auto repeated=rows;repeated.push_back(rows.front());
    VJ_TEST_REQUIRE(CheckedModuleInitializationGraph::admit(repeated,authority,metadata,error));
    auto siblings=rows;siblings[2].dependencies={empty,local};
    auto sibling_order=CheckedModuleInitializationGraph::admit(siblings,authority,metadata,error);
    VJ_TEST_REQUIRE(sibling_order && sibling_order->schedule(app,error)==
        (std::vector{shared_init,provider_init,local_init,local_second}));
    // Repeated import edges are legal, but effects still run once.
    auto duplicate_edge=rows;duplicate_edge[2].dependencies.push_back(local);
    auto duplicate_graph=CheckedModuleInitializationGraph::admit(duplicate_edge,authority,metadata,error);
    VJ_TEST_REQUIRE(duplicate_graph && duplicate_graph->schedule(app,error)==expected);
    auto invalid_root=app;invalid_root.generation[0]^=1;
    VJ_TEST_REQUIRE(!admitted->schedule(invalid_root,error));
    VJ_TEST_REQUIRE(!admitted->schedule(owner(9),error));
    unsigned rejected=0;
    const auto reject=[&](const auto& candidate,const auto& owners) {
        VJ_TEST_REQUIRE(!CheckedModuleInitializationGraph::admit(candidate,owners,metadata,error));
        VJ_TEST_REQUIRE(!error.empty());++rejected;
    };
    auto bad=rows;bad.pop_back();reject(bad,authority); // Missing graph row.
    bad=rows;bad[0].owner.generation[0]^=1;reject(bad,authority);
    bad=rows;bad[0].owner.package.digest[0]^=1;reject(bad,authority);
    bad=rows;bad[0].owner.identity={};reject(bad,authority);
    bad=rows;bad[0].dependencies.push_back(owner(9));reject(bad,authority);
    bad=rows;bad[0].dependencies[0].generation[0]^=1;reject(bad,authority);
    bad=rows;bad[0].dependencies.push_back(factory);reject(bad,authority); // Unreachable cycle.
    bad=rows;bad[6].dependencies.push_back(app);reject(bad,authority); // Reachable cycle.
    bad=rows;bad[4].initializers.push_back(local_init);reject(bad,authority);
    bad=rows;bad[4].initializers[0]=provider_init;reject(bad,authority); // Same package, wrong module.
    bad=rows;bad[4].initializers.pop_back();reject(bad,authority);
    bad=rows;bad.push_back(rows[2]);bad.back().dependencies={empty,local};reject(bad,authority);
    auto wrong_authority=authority;wrong_authority.push_back(authority.front());reject(rows,wrong_authority);
    wrong_authority=authority;wrong_authority[0].module=provider;reject(rows,wrong_authority);
    wrong_authority=authority;wrong_authority[0].function.symbol=999;reject(rows,wrong_authority);
    wrong_authority=authority;wrong_authority[0].module.generation[0]^=1;reject(rows,wrong_authority);
    bad=rows;bad[0].dependencies.resize(CheckedModuleInitializationGraph::maximum_edges+1,local);reject(bad,authority);
    bad=rows;bad[0].initializers.resize(CheckedModuleInitializationGraph::maximum_observations+1,local_init);reject(bad,authority);
    // Transport is a checked graph section, not a second execution format.
    auto wire=CheckedModuleInitializationCodec::encode(*admitted,app,error);
    VJ_TEST_REQUIRE(wire);
    auto restored=CheckedModuleInitializationCodec::decode(*wire,authority,metadata,error);
    VJ_TEST_REQUIRE(restored && restored->root==app && restored->graph.modules()==admitted->modules());
    VJ_TEST_REQUIRE(restored->graph.schedule(restored->root,error)==expected);
    VJ_TEST_REQUIRE(CheckedModuleInitializationCodec::encode(restored->graph,restored->root,error)==wire);
    VJ_TEST_REQUIRE(CheckedModuleInitializationCodec::encode(*admitted,app,error,wire->size())==wire);
    VJ_TEST_REQUIRE(!CheckedModuleInitializationCodec::encode(*admitted,app,error,wire->size()-1));
    VJ_TEST_REQUIRE(!CheckedModuleInitializationCodec::encode(*admitted,invalid_root,error));
    VJ_TEST_REQUIRE(!CheckedModuleInitializationCodec::decode(*wire,authority,metadata,error,wire->size()-1));
    auto factory_wire=CheckedModuleInitializationCodec::encode(*admitted,factory,error);
    VJ_TEST_REQUIRE(factory_wire && factory_wire!=wire);
    auto factory_restored=CheckedModuleInitializationCodec::decode(*factory_wire,authority,metadata,error);
    VJ_TEST_REQUIRE(factory_restored && factory_restored->root==factory &&
        factory_restored->graph.schedule(factory_restored->root,error)==(std::vector{dormant_init,shared_init,provider_init}));
    for (std::size_t length=0;length<wire->size();++length)
        VJ_TEST_REQUIRE(!CheckedModuleInitializationCodec::decode(std::span(*wire).first(length),authority,metadata,error));
    unsigned wire_rejections=0;
    const auto reject_wire=[&](const auto& candidate) {
        VJ_TEST_REQUIRE(!CheckedModuleInitializationCodec::decode(candidate,authority,metadata,error));
        VJ_TEST_REQUIRE(!error.empty());++wire_rejections;
    };
    const auto put_word=[](auto& bytes,std::size_t at,std::uint32_t value) {
        for (unsigned i=0;i<4;++i) bytes[at+i]=static_cast<std::uint8_t>(value>>(8*i));
    };
    for (const auto at:{0u,4u,20u,24u,32u,64u,96u,128u,160u,192u}) {
        auto malformed=*wire;malformed[at]^=1;reject_wire(malformed);
    }
    for (const auto count:{0u,1025u,UINT32_MAX}) {
        auto malformed=*wire;put_word(malformed,8,count);reject_wire(malformed);
    }
    for (const auto at:{12u,16u}) {
        auto malformed=*wire;malformed[at]+=1;reject_wire(malformed);
        malformed=*wire;put_word(malformed,at,UINT32_MAX);reject_wire(malformed);
    }
    std::vector<std::size_t> row_offsets;std::size_t cursor=128;
    for (const auto& module:admitted->modules()) {
        row_offsets.push_back(cursor);cursor+=104+96*module.dependencies.size()+40*module.initializers.size();
    }
    VJ_TEST_REQUIRE(cursor==wire->size() && row_offsets.size()==7);
    {
        auto malformed=*wire;malformed.push_back(0);reject_wire(malformed);
        malformed=*wire;put_word(malformed,row_offsets[0]+96,UINT32_MAX);reject_wire(malformed);
        malformed=*wire;put_word(malformed,row_offsets[1]+100,UINT32_MAX);reject_wire(malformed);
        malformed=*wire;
        std::copy_n(wire->begin()+row_offsets[0]+32,32,malformed.begin()+row_offsets[1]+32);
        reject_wire(malformed); // Duplicate/noncanonical physical owner.
        malformed=*wire;
        std::copy_n(wire->begin()+32,96,malformed.begin()+row_offsets[0]+104);
        reject_wire(malformed); // Self dependency with an exact valid witness.
        malformed=*wire;malformed[row_offsets[0]+104+64]^=1;reject_wire(malformed);
        malformed=*wire;malformed[row_offsets[1]+104+96+32]=255;reject_wire(malformed);
    }
    unsigned encode_failures=0,decode_failures=0;bool transport_completed=false;
    for (int budget=0;budget<256;++budget) {
        std::optional<CheckedModuleInitializationCodec::Decoded> candidate;bool oom=false;fail_after=budget;
        try {candidate=CheckedModuleInitializationCodec::decode(*wire,authority,metadata,error);}
        catch (const std::bad_alloc&) {oom=true;}
        fail_after=-1;
        VJ_TEST_REQUIRE(restored->graph.schedule(app,error)==expected);
        if (oom) {VJ_TEST_REQUIRE(!candidate);++decode_failures;continue;}
        VJ_TEST_REQUIRE(candidate && candidate->graph.schedule(candidate->root,error)==expected);
        transport_completed=true;break;
    }
    VJ_TEST_REQUIRE(transport_completed && decode_failures>10);transport_completed=false;
    for (int budget=0;budget<8;++budget) {
        std::optional<std::vector<std::uint8_t>> candidate;bool oom=false;fail_after=budget;
        try {candidate=CheckedModuleInitializationCodec::encode(*admitted,app,error);}
        catch (const std::bad_alloc&) {oom=true;}
        fail_after=-1;
        if (oom) {VJ_TEST_REQUIRE(!candidate);++encode_failures;continue;}
        VJ_TEST_REQUIRE(candidate==wire);transport_completed=true;break;
    }
    VJ_TEST_REQUIRE(transport_completed && encode_failures>0);
    std::cout<<"module initialization transport: VJIG1 exact consumer/factory roots, canonical roundtrip, "
        <<wire->size()<<" truncated prefixes, "<<wire_rejections<<" malformed records, "
        <<encode_failures<<" encoding and "<<decode_failures<<" decoding allocation failures passed\n";
    // Failed staging cannot mutate the reusable admitted generation or inputs.
    unsigned allocation_failures=0;bool completed=false;
    for (int budget=0;budget<256;++budget) {
        std::optional<CheckedModuleInitializationGraph> candidate;bool oom=false;fail_after=budget;
        try {candidate=CheckedModuleInitializationGraph::admit(rows,authority,metadata,error);}
        catch (const std::bad_alloc&) {oom=true;}
        fail_after=-1;
        VJ_TEST_REQUIRE(admitted->schedule(app,error)==expected);
        if (oom) {VJ_TEST_REQUIRE(!candidate);++allocation_failures;continue;}
        VJ_TEST_REQUIRE(candidate && candidate->schedule(app,error)==expected);completed=true;break;
    }
    VJ_TEST_REQUIRE(completed && allocation_failures>10);
    unsigned schedule_failures=0;completed=false;
    for (int budget=0;budget<32;++budget) {
        std::optional<std::vector<CheckedFunctionId>> candidate;bool oom=false;fail_after=budget;
        try {candidate=admitted->schedule(app,error);}catch (const std::bad_alloc&) {oom=true;}
        fail_after=-1;
        if (oom) {VJ_TEST_REQUIRE(!candidate);++schedule_failures;continue;}
        VJ_TEST_REQUIRE(candidate==expected);completed=true;break;
    }
    VJ_TEST_REQUIRE(completed && schedule_failures>0);
    VJ_TEST_REQUIRE(admitted->schedule(app,error)==expected);
    std::cout<<"module initialization graph: consumer/factory roots, empty re-export, shared diamond, sibling order, "
        <<rejected<<" invalid catalogs, "<<allocation_failures<<" admission and "<<schedule_failures
        <<" scheduling allocation failures passed\n";
}
static void module_ownership_survives_transport_and_rejects_mixed_generations() {
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_FUNCTION,{0})},{1},error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_names_={"moduleConstant"};tables.function_signatures_={*graph->identity(1)};
    tables.function_results_={*graph->identity(0)};tables.functions_.resize(1);
    auto& body=tables.functions_[0];body.descriptor.value_count=1;body.descriptor.result_type=VJ_CPP_SCALAR_INT;
    body.value_type_roots={*graph->identity(0)};
    body.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=42}};
    body.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    CheckedModuleOwner owner;owner.package.digest[0]=151;owner.identity[0]=152;owner.generation[0]=153;
    const auto make=[&](unsigned unit,unsigned symbol,CheckedModuleOwner witness) {
        return CheckedStorageUnit::create(fixture_unit_id(unit),tables,{{witness.package,symbol}},{},{},error,{},witness);
    };
    auto first=make(31,1,owner),derived=make(32,2,owner),duplicate=make(31,1,owner);
    VJ_TEST_REQUIRE(first && derived && duplicate && first->same_generation(*duplicate));
    const CheckedSourceProgram::ExecutionOrder order{{owner.package,1},{}};
    const std::array units{first,derived,duplicate};
    auto linked=CheckedStorageUnit::link(units,error,owner.package,&order);
    VJ_TEST_REQUIRE(linked && linked->functions().size()==2 && linked->linked_metadata()->module_owners().size()==1);
    const auto* retained=linked->linked_metadata()->module_owner(owner.identity);VJ_TEST_REQUIRE(retained && *retained==owner);
    auto code=CheckedComponentProgram::freeze(linked,4096,error);VJ_TEST_REQUIRE(code);
    {
        std::array<std::uint8_t,32> generation{};generation[0]=155;
        const std::vector retained_sources{fixture_storage(owner.package,generation,linked)};
        const auto inputs=fixture_storage_inputs(retained_sources);
        for (unsigned invalid=0;invalid<4;++invalid) {
            auto layout=std::make_shared<CheckedLinkedProgramMetadata>();
            VJ_TEST_REQUIRE(layout->add_package(owner.package,error));
            for (const auto& id:linked->linked_metadata()->body_order()) VJ_TEST_REQUIRE(layout->add_body(id,error));
            layout->set_primary_package(owner.package,2);
            if (invalid) {
                auto changed=owner;
                if (invalid==1) changed.generation[0]^=1;
                if (invalid==2) changed.identity[0]^=1;
                VJ_TEST_REQUIRE(layout->add_module_owner(changed,error));
            }
            auto retained=retained_sources;
            if (invalid==3) {
                auto stripped=std::make_shared<CheckedLinkedProgramMetadata>();
                VJ_TEST_REQUIRE(stripped->add_package(owner.package,error));
                for (const auto& id:layout->body_order()) VJ_TEST_REQUIRE(stripped->add_body(id,error));
                stripped->set_primary_package(owner.package,2);retained[0].layout=std::move(stripped);
            }
            auto rejected=CheckedSourceProgram::publish_linked_storage(inputs,*layout,error,nullptr,
                CheckedSourceProgram::PublicationTier::Baseline,
                std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(retained),&order);
            VJ_TEST_REQUIRE(!rejected && error.find("module")!=std::string::npos);
        }
    }
    auto session=ComponentProductSession::create(code,32,4096,error);VJ_TEST_REQUIRE(session);
    auto result=session->execute(error);VJ_TEST_REQUIRE(result && result->scalar(error)->bits==42 && session->close(error));
    auto optimized=linked->republish_optimized(error);VJ_TEST_REQUIRE(optimized);
    const auto* optimized_owner=optimized->linked_metadata()->module_owner(owner.identity);
    VJ_TEST_REQUIRE(optimized_owner && *optimized_owner==owner);
    auto optimized_code=CheckedComponentProgram::freeze(optimized,4096,error);VJ_TEST_REQUIRE(optimized_code);
    auto captured=CheckedStorageUnitCapture::capture(*optimized_code,{},error);
    VJ_TEST_REQUIRE(captured && captured->size()==2 && (*captured)[0]->module_owner()==owner);
    for (bool namespace_change:{false,true}) {
        auto changed=owner;
        if (namespace_change) changed.package.digest[0]^=1;else changed.generation[0]^=1;
        auto foreign=make(33,3,changed);VJ_TEST_REQUIRE(foreign);
        const std::array mixed{first,foreign};
        VJ_TEST_REQUIRE(!CheckedStorageUnit::link(mixed,error,owner.package,&order) &&
            error=="linked closure has conflicting module generations");
        VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::encode(mixed,false,{},error,owner.package,&order) &&
            error=="persisted complete unit catalog has conflicting module generations");
    }
    auto wrong=owner;wrong.package.digest[1]=1;
    VJ_TEST_REQUIRE(!CheckedStorageUnit::create(fixture_unit_id(31),tables,{{owner.package,1}},{},{},error,{},wrong));
    auto globals=tables;globals.globals_={{VJ_CPP_SCALAR_INT,0,{}}};globals.global_types_={*graph->identity(0)};
    globals.global_bindings_={{{wrong.package,1},CheckedGlobalRole::Definition}};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::create(fixture_unit_id(31),globals,{{owner.package,1}},{},{},error,{},owner));
    auto wire=CheckedStorageUnitCodec::encode(*first,{},error);VJ_TEST_REQUIRE(wire);
    auto restored=CheckedStorageUnitCodec::decode(*wire,{},error);VJ_TEST_REQUIRE(restored && restored->same_generation(*first));
    for (std::size_t trim=1;trim<=96;++trim)
        VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(std::span(*wire).first(wire->size()-trim),{},error));
    auto malformed=*wire;malformed[28]=2;VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(malformed,{},error));
    malformed=*wire;malformed[3]='4';malformed[4]=4;VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(malformed,{},error));
    malformed=*wire;std::fill(malformed.end()-32,malformed.end(),0);
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(malformed,{},error));
    auto root=CheckedLinkedProgramCodec::encode_local(*code,owner.package,error);VJ_TEST_REQUIRE(root);
    auto root_metadata=CheckedLinkedProgramCodec::decode(*root,error);
    VJ_TEST_REQUIRE(root_metadata && (*root_metadata)->module_owners().size()==1 &&
        *(*root_metadata)->module_owner(owner.identity)==owner);
    for (std::size_t trim=1;trim<=96;++trim)
        VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(std::span(*root).first(root->size()-trim),error));
    malformed=*root;malformed[4]=8;VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(malformed,error));
    malformed=*root;malformed[44]=1;malformed[45]=4;VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(malformed,error));
    malformed=*root;malformed.insert(malformed.end(),root->end()-96,root->end());malformed[44]=2;
    VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(malformed,error));
    CheckedProgramArtifact::Digest producer{};producer[0]=154;
    const auto read_word=[](const auto& bytes,std::size_t at,unsigned width) {
        std::uint64_t value=0;for (unsigned i=0;i<width;++i)value|=std::uint64_t(bytes[at+i])<<(i*8);return value;
    };
    for (bool aot:{false,true}) {
        auto artifact=CheckedProgramArtifact::encode(*optimized_code,"moduleOwnership.vj",producer,{},error,aot);
        if (!artifact) std::cerr << "module owner artifact: " << error << '\n';
        VJ_TEST_REQUIRE(artifact);
        auto loaded=CheckedProgramArtifact::decode(*artifact,producer,{},error);VJ_TEST_REQUIRE(loaded);
        VJ_TEST_REQUIRE(*loaded->linked_metadata->module_owner(owner.identity)==owner);
        const auto payload=88+read_word(*artifact,12,4);
        auto linked_at=payload+72;
        for (unsigned section=0;section<7;++section)linked_at+=read_word(*artifact,payload+section*8,8);
        const auto linked_size=read_word(*artifact,payload+56,8);
        auto forged=*artifact;forged[linked_at+linked_size-9]^=1;
        crypto_hash_sha256_state hash{};crypto_hash_sha256_init(&hash);
        crypto_hash_sha256_update(&hash,forged.data(),56);crypto_hash_sha256_update(&hash,forged.data()+88,forged.size()-88);
        CheckedProgramArtifact::Digest digest{};crypto_hash_sha256_final(&hash,digest.data());
        std::copy(digest.begin(),digest.end(),forged.begin()+56);
        VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(forged,producer,{},error) &&
            error=="checked artifact execution layout differs from its complete-unit derivation");
    }
    unsigned failures=0;bool recovered=false;
    for (int budget=0;budget<=16;++budget) {
        CheckedLinkedProgramMetadata metadata;VJ_TEST_REQUIRE(metadata.add_package(owner.package,error));
        bool oom=false,accepted=false;fail_after=budget;
        try {accepted=metadata.add_module_owner(owner,error);} catch(const std::bad_alloc&) {oom=true;}
        fail_after=-1;
        if (oom) {
            ++failures;VJ_TEST_REQUIRE(metadata.module_owners().empty() && !metadata.module_owner(owner.identity));
            VJ_TEST_REQUIRE(metadata.add_module_owner(owner,error));
        } else {VJ_TEST_REQUIRE(accepted);recovered=true;break;}
        VJ_TEST_REQUIRE(metadata.module_owners().size()==1 && *metadata.module_owner(owner.identity)==owner);
    }
    VJ_TEST_REQUIRE(recovered && failures>=2);
    std::cout << "module ownership transport: equal base/derived sharing, mixed generations/namespaces rejected, VSU5/VJLK10 bounds, optimization, program/AOT root forgery and allocation rollback passed\n";
}
static void storage_module_graph_selects_initializers_with_real_unit_authority() {
    std::string error;
    auto local_tables=counter_program()->source()->owned_tables();
    auto dormant_tables=counter_program(false,CounterInitializerFailure::Terminal)->source()->owned_tables();
    CheckedPackageId package;package.digest[0]=239;
    const auto module=[&](unsigned tag) {
        CheckedModuleOwner owner;owner.package=package;owner.identity[0]=static_cast<std::uint8_t>(tag);
        owner.generation[0]=221;return owner;
    };
    const auto app=module(1),left=module(2),right=module(3),local=module(4),factory=module(5),dormant=module(6);
    auto empty=module(7);empty.package.digest[0]=238;
    const CheckedFunctionId entry{package,100},local_init{package,1},dormant_init{package,201};
    std::vector<CheckedFunctionId> local_ids,dormant_ids;
    for (std::uint32_t i=0;i<local_tables.functions_.size();++i) {
        local_ids.push_back({package,i});dormant_ids.push_back({package,200+i});
    }
    for (auto& binding:dormant_tables.global_bindings_) binding.id.symbol+=1000;
    auto app_tables=local_tables;
    app_tables.functions_.resize(1);app_tables.function_names_={"consumerEntry"};
    app_tables.function_signatures_.resize(1);app_tables.function_results_.resize(1);
    app_tables.globals_.resize(1);app_tables.global_types_.resize(1);
    app_tables.global_bindings_={{{package,0},CheckedGlobalRole::Import}};
    app_tables.initializers_.clear();app_tables.entry_=0;
    auto app_unit=CheckedStorageUnit::create(fixture_unit_id(71),app_tables,{entry},{},{},error,{},app);
    auto local_unit=CheckedStorageUnit::create(fixture_unit_id(72),local_tables,local_ids,{},{},error,{},local);
    auto dormant_unit=CheckedStorageUnit::create(fixture_unit_id(73),dormant_tables,dormant_ids,{},{},error,{},dormant);
    VJ_TEST_REQUIRE(app_unit && local_unit && dormant_unit);
    CheckedLinkedProgramMetadata metadata;VJ_TEST_REQUIRE(metadata.add_package(package,error));
    VJ_TEST_REQUIRE(metadata.add_package(empty.package,error));
    for (const auto& owner:{app,left,right,local,factory,dormant,empty}) VJ_TEST_REQUIRE(metadata.add_module_owner(owner,error));
    VJ_TEST_REQUIRE(metadata.add_body(entry,error));
    for (const auto& id:local_ids) VJ_TEST_REQUIRE(metadata.add_body(id,error));
    for (const auto& id:dormant_ids) VJ_TEST_REQUIRE(metadata.add_body(id,error));
    const std::vector<CheckedModuleInitialization> rows{
        {app,{left,right},{}},{left,{local},{}},{right,{local},{}},
        {local,{}, {local_init}},{factory,{dormant,app},{}},{dormant,{}, {dormant_init}},{empty,{},{}}};
    const std::vector<CheckedInitializerOwner> authority{{local_init,local},{dormant_init,dormant}};
    auto graph=CheckedModuleInitializationGraph::admit(rows,authority,metadata,error);VJ_TEST_REQUIRE(graph);
    const std::array units{app_unit,local_unit,dormant_unit};
    const CheckedSourceProgram::ExecutionOrder consumer{entry,{local_init}};
    auto linked=CheckedStorageUnit::link(units,error,package,&consumer,&*graph,&app);
    if (!linked) std::cerr<<error<<'\n';
    VJ_TEST_REQUIRE(linked && linked->module_initialization() && linked->functions().size()==11);
    VJ_TEST_REQUIRE(linked->linked_metadata()->module_owners().size()==7);
    VJ_TEST_REQUIRE(linked->module_initialization()->entry()==entry && linked->module_initialization()->root()==app);
    VJ_TEST_REQUIRE(linked->initializers_snapshot().size()==1 && dormant_unit->tables().initializers_.size()==1);
    // Shared descendants initialize once. The unreachable module's real host
    // assertion must not execute, while its complete storage unit stays retained.
    const auto execute_consumer=[&](const auto& source) {
        auto code=CheckedComponentProgram::freeze(source,16384,error);VJ_TEST_REQUIRE(code);
        auto session=ComponentProductSession::create(code,32,16384,error);VJ_TEST_REQUIRE(session);
        auto result=session->execute(error);VJ_TEST_REQUIRE(result && result->scalar(error)->bits==101);
        result=session->submit(0,error);VJ_TEST_REQUIRE(result && result->scalar(error)->bits==102);
        VJ_TEST_REQUIRE(session->close(error));return code;
    };
    auto code=execute_consumer(linked);
    auto optimized=linked->republish_optimized(error);VJ_TEST_REQUIRE(optimized);
    VJ_TEST_REQUIRE(optimized->module_initialization()==linked->module_initialization());
    auto optimized_code=execute_consumer(optimized);
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_global_bindings(*code,*optimized_code,error));
    const CheckedSourceProgram::ExecutionOrder factory_order{entry,{dormant_init,local_init}};
    auto factory_program=CheckedStorageUnit::link(units,error,package,&factory_order,&*graph,&factory);
    VJ_TEST_REQUIRE(factory_program && factory_program->initializers_snapshot().size()==2);
    auto factory_code=CheckedComponentProgram::freeze(factory_program,16384,error);VJ_TEST_REQUIRE(factory_code);
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::identical_global_bindings(*code,*factory_code,error));
    VJ_TEST_REQUIRE(error=="optimized generation has different module initialization authority");
    {
        auto original_session=ComponentProductSession::create(code,32,16384,error);VJ_TEST_REQUIRE(original_session);
        auto initialized=original_session->execute(error);VJ_TEST_REQUIRE(initialized && initialized->scalar(error)->bits==101);
        auto runtime=original_session->runtime();VJ_TEST_REQUIRE(runtime->module());
        auto candidate=CheckedOptimizedGeneration::derive_for_shared_runtime(code,16384,error);
        VJ_TEST_REQUIRE(candidate);
        auto proof=CheckedOptimizedGeneration::prepare_module_proof(code,candidate,runtime->module(),error);VJ_TEST_REQUIRE(proof);
        auto other_module=ComponentModuleState::create(code,runtime->references(),16384,error);VJ_TEST_REQUIRE(other_module);
        VJ_TEST_REQUIRE(!other_module->accepts_candidate(*candidate,*runtime->references(),*proof,error));
        auto expiring_proof=CheckedOptimizedGeneration::prepare_module_proof(code,candidate,other_module,error);VJ_TEST_REQUIRE(expiring_proof);
        other_module.reset();
        VJ_TEST_REQUIRE(!runtime->module()->accepts_candidate(*candidate,*runtime->references(),*expiring_proof,error));
        auto foreign=ComponentJobRuntime::create(code,32,16384,error);VJ_TEST_REQUIRE(foreign && foreign->module());
        VJ_TEST_REQUIRE(!foreign->module()->accepts_candidate(*candidate,*runtime->references(),*proof,error));
        VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::prepare_module_proof(code,factory_code,runtime->module(),error));
        const auto entry_index=candidate->source()->entry_function();
        auto plan=candidate->function_plan(entry_index,error);VJ_TEST_REQUIRE(plan && plan->frame);
        ComponentJobFrames frames(candidate->shapes(),runtime->references(),16384,128,64);
        const auto frame=frames.push(plan->frame,error);VJ_TEST_REQUIRE(frame);
        VJ_TEST_REQUIRE(frames.bind_execution(*frame,candidate,entry_index,error));
        VJ_TEST_REQUIRE(!frames.bind_module_state(runtime->module(),error));
        VJ_TEST_REQUIRE(frames.bind_module_state(runtime->module(),error,proof));
        auto operations=std::make_shared<ComponentJobOperations>(candidate,runtime->heap(),runtime->references(),runtime->roots());
        VJ_TEST_REQUIRE(frames.bind_operations(operations,error));
        bool returned=false;
        for(unsigned turn=0;turn<32 && !returned;++turn){
            auto boundary=frames.advance(*frame,64,error);if(!boundary)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(boundary);
            if(boundary->action==ComponentJobFrames::Action::Effect){VJ_TEST_REQUIRE(frames.complete_global_effect(*frame,error));continue;}
            returned=boundary->action==ComponentJobFrames::Action::Return;
            VJ_TEST_REQUIRE(returned || boundary->action==ComponentJobFrames::Action::Continue || boundary->action==ComponentJobFrames::Action::Yield);
        }
        std::vector<std::uint64_t> result;
        const auto result_shape=candidate->shapes()->graph().identity(plan->target->result_shape());
        VJ_TEST_REQUIRE(returned && result_shape && frames.read_returned(*frame,*result_shape,result,error));
        VJ_TEST_REQUIRE(result==std::vector<std::uint64_t>{102});
        VJ_TEST_REQUIRE(frames.pop(*frame,error));
        auto after=original_session->submit(0,error);VJ_TEST_REQUIRE(after && after->scalar(error)->bits==103);
        VJ_TEST_REQUIRE(original_session->close(error));
    }
    auto session=ComponentProductSession::create(factory_code,32,16384,error);VJ_TEST_REQUIRE(session);
    VJ_TEST_REQUIRE(!session->execute(error) && error.find("INITIALIZER_FAILURE:")!=std::string::npos);
    VJ_TEST_REQUIRE(!session->execute(error));VJ_TEST_REQUIRE(session->close(error));
    // A manual subset cannot obtain the omission permission of a verified graph.
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error,package,&consumer));
    for (const auto& order:std::vector<CheckedSourceProgram::ExecutionOrder>{
            {entry,{}},{entry,{dormant_init}},{entry,{local_init,dormant_init}},{entry,{local_init,local_init}}})
        VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error,package,&order,&*graph,&app));
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error,package,&consumer,&*graph,&local));
    auto stale=app;stale.generation[0]^=1;
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error,package,&consumer,&*graph,&stale));
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error,package,&consumer,&*graph,nullptr));
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error,package,&consumer,nullptr,&app));
    const std::array missing{app_unit,local_unit};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(missing,error,package,&consumer,&*graph,&app));
    auto foreign=CheckedStorageUnit::create(fixture_unit_id(74),dormant_tables,dormant_ids,{},{},error,{},local);
    VJ_TEST_REQUIRE(foreign);
    const std::array wrong_module{app_unit,local_unit,foreign};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(wrong_module,error,package,&consumer,&*graph,&app));
    const std::vector inputs{
        CheckedProgramTablesLinker::StorageInput{&app_unit->tables(),app_unit->identities()},
        CheckedProgramTablesLinker::StorageInput{&local_unit->tables(),local_unit->identities()},
        CheckedProgramTablesLinker::StorageInput{&dormant_unit->tables(),dormant_unit->identities()}};
    const auto binding=linked->module_initialization();
    auto inherited=CheckedSourceProgram::publish_linked_storage(inputs,*linked->linked_metadata(),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,{},&consumer);
    VJ_TEST_REQUIRE(inherited && inherited->module_initialization()==binding);
    auto rebound=CheckedSourceProgram::publish_linked_storage(inputs,*linked->linked_metadata(),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,{},&consumer,binding);
    VJ_TEST_REQUIRE(rebound && rebound->module_initialization()==binding);
    const CheckedSourceProgram::ExecutionOrder escaped_entry{{package,200},{local_init}};
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_linked_storage(inputs,*linked->linked_metadata(),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,{},&escaped_entry,binding));
    auto omitted=dormant_unit->tables();omitted.initializers_.clear();auto changed=inputs;
    changed[2].tables=&omitted;
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_linked_storage(changed,*linked->linked_metadata(),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,{},&consumer,binding));
    // Equal cardinality cannot authenticate a different initializer identity.
    auto substituted=local_unit->tables();substituted.initializers_={0};
    auto substituted_inputs=inputs;substituted_inputs[1].tables=&substituted;
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_linked_storage(substituted_inputs,*linked->linked_metadata(),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,{},&consumer,binding));
    VJ_TEST_REQUIRE(error=="linked graph changes admitted initializer membership");
    // Metadata owns the capability, so generic table publication cannot lose
    // it and a selected table cannot masquerade as complete raw unit authority.
    auto table_copy=CheckedSourceProgram::publish_tables(linked->owned_tables(),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,nullptr,{},{},{},linked->linked_metadata());
    VJ_TEST_REQUIRE(table_copy && table_copy->module_initialization()==binding);
    execute_consumer(table_copy);
    auto wrong_entry_tables=linked->owned_tables();wrong_entry_tables.entry_=6;
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_tables(std::move(wrong_entry_tables),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,nullptr,{},{},{},linked->linked_metadata()));
    auto wrong_schedule_tables=linked->owned_tables();wrong_schedule_tables.initializers_.clear();
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_tables(std::move(wrong_schedule_tables),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,nullptr,{},{},{},linked->linked_metadata()));
    std::array<std::uint8_t,32> generation{};generation[0]=241;
    const auto retained=std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
        std::vector{fixture_storage(package,generation,linked)});
    const auto retained_inputs=fixture_storage_inputs(*retained);
    auto recomposed=CheckedSourceProgram::publish_linked_storage(retained_inputs,*linked->linked_metadata(),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,retained,&consumer);
    if (!recomposed) std::cerr << "retained graph composition: " << error << '\n';
    VJ_TEST_REQUIRE(recomposed && recomposed->module_initialization()==binding);
    execute_consumer(recomposed);
    auto stripped=std::make_shared<CheckedLinkedProgramMetadata>();
    VJ_TEST_REQUIRE(stripped->add_package(package,error));
    VJ_TEST_REQUIRE(stripped->add_package(empty.package,error));
    for (const auto& row:graph->modules()) VJ_TEST_REQUIRE(stripped->add_module_owner(row.owner,error));
    for (const auto& id:linked->linked_metadata()->body_order()) VJ_TEST_REQUIRE(stripped->add_body(id,error));
    stripped->set_primary_package(package,11);
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_linked_storage(retained_inputs,*stripped,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,retained,&consumer));
    auto stripped_layout=std::make_shared<std::vector<CheckedSourceProgram::StorageSource>>(*retained);
    (*stripped_layout)[0].layout=stripped;
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_linked_storage(retained_inputs,*linked->linked_metadata(),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,stripped_layout,&consumer));
    auto expanded=*linked->linked_metadata();VJ_TEST_REQUIRE(expanded.add_body({package,999},error));
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_linked_storage(inputs,expanded,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,{},&consumer,binding));
    auto expanded_with_package=*linked->linked_metadata();CheckedPackageId extra_package;extra_package.digest[0]=240;
    VJ_TEST_REQUIRE(expanded_with_package.add_package(extra_package,error));
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_linked_storage(inputs,expanded_with_package,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,{},&consumer,binding));
    // Catalog and root projections carry the exact immutable graph authority.
    auto copied_code=CheckedComponentProgram::freeze(table_copy,16384,error);VJ_TEST_REQUIRE(copied_code);
    VJ_TEST_REQUIRE(!CheckedStorageUnitCapture::capture(*copied_code,{},error));
    auto captured=CheckedStorageUnitCapture::capture(*code,{},error);
    VJ_TEST_REQUIRE(captured && captured->size()==units.size());
    auto root_wire=CheckedLinkedProgramCodec::encode_local(*code,package,error);VJ_TEST_REQUIRE(root_wire);
    VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(*root_wire,error));
    auto decoded_root=CheckedLinkedProgramCodec::decode(*root_wire,error,{},binding);
    VJ_TEST_REQUIRE(decoded_root && (*decoded_root)->module_initialization()==binding);
    auto wrong_root=*root_wire;wrong_root[wrong_root.size()-9]^=1;
    VJ_TEST_REQUIRE(!CheckedLinkedProgramCodec::decode(wrong_root,error,{},binding));
    auto catalog_wire=CheckedStorageUnitCatalogCodec::encode(*captured,false,{},error,package,&consumer,binding.get());
    VJ_TEST_REQUIRE(catalog_wire);
    auto decoded_catalog=CheckedStorageUnitCatalogCodec::decode(*catalog_wire,{},error);
    VJ_TEST_REQUIRE(decoded_catalog && decoded_catalog->initialization && decoded_catalog->units.size()==3);
    auto roundtrip=CheckedStorageUnitCatalogCodec::encode(decoded_catalog->units,false,{},error,package,&consumer,binding.get());
    VJ_TEST_REQUIRE(roundtrip==catalog_wire);
    unsigned truncated=0;
    for (std::size_t size=0;size<catalog_wire->size();++size) {
        VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::decode(std::span(*catalog_wire).first(size),{},error));++truncated;
    }
    const auto read_word=[](const auto& bytes,std::size_t at,unsigned width) {
        std::uint64_t word=0;for (unsigned i=0;i<width;++i)word|=std::uint64_t(bytes[at+i])<<(i*8);return word;
    };
    const auto write_word=[](auto& bytes,std::size_t at,std::uint64_t word,unsigned width) {
        for (unsigned i=0;i<width;++i)bytes[at+i]=static_cast<std::uint8_t>(word>>(i*8));
    };
    const auto resign=[](auto& bytes) {
        crypto_hash_sha256_state hash{};crypto_hash_sha256_init(&hash);
        crypto_hash_sha256_update(&hash,bytes.data(),56);crypto_hash_sha256_update(&hash,bytes.data()+88,bytes.size()-88);
        CheckedProgramArtifact::Digest digest{};crypto_hash_sha256_final(&hash,digest.data());
        std::copy(digest.begin(),digest.end(),bytes.begin()+56);
    };
    const auto graph_at=112+40*consumer.initializers.size()+96*graph->modules().size();
    unsigned malformed=0;
    for (const auto [offset,value,width]:std::array<std::array<std::uint64_t,3>,12>{{
            {0,0x33554356,4},{4,8,4},{88,UINT64_MAX,8},{96,0,4},{96,1025,4},
            {100,1,4},{104,1,8},{112,0,1},{graph_at+32+64,0,1},
            {graph_at+128+64,0,1},{graph_at+128+96,1025,4},{graph_at+128+104,0,1}}}) {
        auto bad=*catalog_wire;write_word(bad,offset,value,width);
        VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::decode(bad,{},error));++malformed;
    }
    CheckedProgramArtifact::Digest producer{};
    for (const auto& source:std::array{linked,optimized}) {
        auto component=CheckedComponentProgram::freeze(source,16384,error);VJ_TEST_REQUIRE(component);
        auto native_image=ComponentBaselineCode::emit_image(component,error);VJ_TEST_REQUIRE(native_image);
        for (const bool aot:{false,true}) {
            auto bytes=CheckedProgramArtifact::encode(*component,"storageGraph.vj",producer,{},error,aot,aot?&*native_image:nullptr);
            if (!bytes) std::cerr<<"graph artifact encode: "<<error<<'\n';
            VJ_TEST_REQUIRE(bytes);
            auto loaded=CheckedProgramArtifact::decode(*bytes,producer,{},error);
            if (!loaded) std::cerr<<"graph artifact decode: "<<error<<'\n';
            VJ_TEST_REQUIRE(loaded && loaded->program->module_initialization() && loaded->program->functions().size()==11);
            VJ_TEST_REQUIRE(loaded->program->module_initialization()->graph().modules()==graph->modules());
            VJ_TEST_REQUIRE(loaded->program->linked_metadata()->packages().size()==2 && loaded->aot_package==aot);
            auto restored_session=ComponentProductSession::create(loaded->component,32,16384,error,{},stdout,{},
                nullptr,nullptr,aot,loaded->native_image);VJ_TEST_REQUIRE(restored_session);
            auto value=restored_session->execute(error);VJ_TEST_REQUIRE(value && value->scalar(error)->bits==101);
            value=restored_session->submit(0,error);VJ_TEST_REQUIRE(value && value->scalar(error)->bits==102);
            VJ_TEST_REQUIRE(restored_session->close(error) && bool(loaded->native_image)==aot);
            auto repeated=CheckedProgramArtifact::encode(*loaded->component,"storageGraph.vj",producer,{},error,aot,
                loaded->native_image.get());
            if (repeated!=bytes) {
                std::cerr<<"graph artifact re-encode aot="<<aot<<" optimized="<<(source==optimized)<<": "<<error<<'\n';
                if (repeated) {
                    std::size_t first=0;while (first<std::min(repeated->size(),bytes->size()) && (*repeated)[first]==(*bytes)[first])++first;
                    std::cerr<<"sizes "<<bytes->size()<<"/"<<repeated->size()<<" first difference "<<first<<'\n';
                    const auto original_payload=88+read_word(*bytes,12,4),repeated_payload=88+read_word(*repeated,12,4);
                    std::size_t original_at=original_payload+72,repeated_at=repeated_payload+72;
                    for (unsigned section=0;section<9;++section) {
                        const auto original_size=read_word(*bytes,original_payload+section*8,8),repeated_size=read_word(*repeated,repeated_payload+section*8,8);
                        const bool equal=original_size==repeated_size && std::equal(bytes->begin()+original_at,bytes->begin()+original_at+original_size,repeated->begin()+repeated_at);
                        std::cerr<<"section "<<section<<" sizes "<<original_size<<"/"<<repeated_size<<" equal="<<equal<<'\n';
                        original_at+=original_size;repeated_at+=repeated_size;
                    }
                }
            }
            VJ_TEST_REQUIRE(repeated==bytes);
            const auto payload=88+read_word(*bytes,12,4);
            auto root_at=payload+72;
            for (unsigned section=0;section<7;++section)root_at+=read_word(*bytes,payload+section*8,8);
            const auto root_size=read_word(*bytes,payload+56,8);
            const auto root_graph_size=read_word(*bytes,root_at+root_size-8,8);
            const auto root_graph_at=root_at+root_size-8-root_graph_size;
            auto bad=*bytes;bad[root_graph_at+32+64]^=1;resign(bad);
            VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(bad,producer,{},error));
            const auto catalog_at=bytes->size()-read_word(*bytes,payload+64,8);
            bad=*bytes;bad[catalog_at+graph_at+32+64]^=1;resign(bad);
            VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(bad,producer,{},error));
            // Both reordered graphs remain structurally valid and select the
            // same shared initializer. Root/catalog agreement must still reject.
            for (const auto graph_start:{root_graph_at,catalog_at+graph_at}) {
                bad=*bytes;
                const auto edges=graph_start+128+104;
                for (unsigned byte=0;byte<96;++byte)std::swap(bad[edges+byte],bad[edges+96+byte]);
                resign(bad);VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(bad,producer,{},error));
            }
            bad=*bytes;write_word(bad,4,22,4);resign(bad);
            VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(bad,producer,{},error));
        }
    }
    auto factory_bytes=CheckedProgramArtifact::encode(*factory_code,"storageFactory.vj",producer,{},error);
    VJ_TEST_REQUIRE(factory_bytes);
    auto restored_factory=CheckedProgramArtifact::decode(*factory_bytes,producer,{},error);VJ_TEST_REQUIRE(restored_factory);
    VJ_TEST_REQUIRE(session->close(error));
    session=ComponentProductSession::create(restored_factory->component,32,16384,error);VJ_TEST_REQUIRE(session);
    VJ_TEST_REQUIRE(!session->execute(error) && error.find("INITIALIZER_FAILURE:")!=std::string::npos);
    VJ_TEST_REQUIRE(session->close(error));
    std::cout<<"module graph complete artifacts: VCU4/VJLK10/artifact23, baseline/optimized program/AOT consumer101/102, "
        "factory host fault, dormant bodies, body-free package, root/catalog forgery, "<<truncated
        <<" truncated catalogs and "<<malformed<<" malformed catalogs passed\n";
    auto artifact_wire=CheckedProgramArtifact::encode(*code,"storageGraph.vj",producer,{},error);
    VJ_TEST_REQUIRE(artifact_wire);
    const auto allocation_sweep=[&](auto operation,auto validate) {
        unsigned failures=0;bool completed=false;
        for (int budget=0;budget<16384;++budget) {
            decltype(operation()) candidate;bool oom=false;fail_after=budget;
            try {candidate=operation();}catch (const std::bad_alloc&) {oom=true;}
            const bool injected=fail_after<0;fail_after=-1;
            VJ_TEST_REQUIRE(linked->module_initialization()==binding && binding->graph().schedule(app,error)==consumer.initializers);
            if (!candidate) {VJ_TEST_REQUIRE(injected);++failures;continue;}
            VJ_TEST_REQUIRE(!oom);validate(*candidate);completed=true;break;
        }
        VJ_TEST_REQUIRE(completed && failures>20);return failures;
    };
    const auto catalog_encode_failures=allocation_sweep(
        [&] {return CheckedStorageUnitCatalogCodec::encode(*captured,false,{},error,package,&consumer,binding.get());},
        [&](const auto& bytes) {VJ_TEST_REQUIRE(bytes==*catalog_wire);});
    const auto catalog_decode_failures=allocation_sweep(
        [&] {return CheckedStorageUnitCatalogCodec::decode(*catalog_wire,{},error);},
        [&](const auto& decoded) {VJ_TEST_REQUIRE(decoded.initialization && decoded.initialization->root==app);});
    const auto artifact_encode_failures=allocation_sweep(
        [&] {return CheckedProgramArtifact::encode(*code,"storageGraph.vj",producer,{},error);},
        [&](const auto& bytes) {VJ_TEST_REQUIRE(bytes==*artifact_wire);});
    const auto artifact_decode_failures=allocation_sweep(
        [&] {return CheckedProgramArtifact::decode(*artifact_wire,producer,{},error);},
        [&](const auto& decoded) {VJ_TEST_REQUIRE(decoded.program->module_initialization());execute_consumer(decoded.program);});
    std::cout<<"module graph artifact allocation recovery: "<<catalog_encode_failures<<" catalog encode, "
        <<catalog_decode_failures<<" catalog decode, "<<artifact_encode_failures<<" artifact encode and "
        <<artifact_decode_failures<<" artifact decode failures passed\n";
    unsigned failures=0;bool completed=false;
    for (int budget=0;budget<4096;++budget) {
        std::shared_ptr<const CheckedSourceProgram> candidate;bool oom=false;fail_after=budget;
        try {candidate=CheckedStorageUnit::link(units,error,package,&consumer,&*graph,&app);}
        catch (const std::bad_alloc&) {oom=true;}
        const bool injected=fail_after<0;fail_after=-1;
        VJ_TEST_REQUIRE(local_unit->tables().initializers_.size() == 1 &&
            local_unit->tables().initializers_[0] == 1);
        VJ_TEST_REQUIRE(binding->graph().schedule(app,error)==consumer.initializers);
        if (!candidate) {VJ_TEST_REQUIRE(injected);++failures;continue;}
        VJ_TEST_REQUIRE(!oom && candidate->module_initialization());
        execute_consumer(candidate);completed=true;break;
    }
    VJ_TEST_REQUIRE(completed && failures>20);
    std::cout<<"storage-bound module initialization: real consumer101/102, shared-once state, factory host fault, "
        "empty modules, ownership/order rejection, optimization, complete transport and "<<failures
        <<" allocation failures passed\n";
}
static void logical_global_imports_share_one_storage_definition() {
    std::string error;
    auto owner_tables = counter_program()->source()->owned_tables();
    CheckedPackageId owner_id{}; owner_id.digest[0] = 231;
    CheckedPackageId first_id{}; first_id.digest[0] = 232;
    CheckedPackageId second_id{}; second_id.digest[0] = 233;
    CheckedPackageId second_owner_id{}; second_owner_id.digest[0] = 234;
    for (auto& binding : owner_tables.global_bindings_) binding.id.package = owner_id;
    const auto data_id = owner_tables.global_bindings_[0].id;
    std::vector<CheckedFunctionId> owner_functions;
    for (std::uint32_t i = 0; i < owner_tables.functions_.size(); ++i) owner_functions.push_back({owner_id,i});
    auto owner = CheckedStorageUnit::create(fixture_unit_id(1),owner_tables, owner_functions, {}, {}, error, {}, {}, std::vector<CheckedGlobalId>{data_id});
    VJ_TEST_REQUIRE(owner);
    auto second_owner_tables = owner_tables;
    for (auto& binding : second_owner_tables.global_bindings_) binding.id.package = second_owner_id;
    std::vector<CheckedFunctionId> second_owner_functions;
    for (std::uint32_t i = 0; i < second_owner_tables.functions_.size(); ++i)
        second_owner_functions.push_back({second_owner_id,i});
    std::vector<CheckedGlobalId> second_owner_globals;
    for (const auto& binding : second_owner_tables.global_bindings_)
        if (binding.role == CheckedGlobalRole::Definition) second_owner_globals.push_back(binding.id);
    auto second_owner = CheckedStorageUnit::create(fixture_unit_id(5),second_owner_tables,
        second_owner_functions, {}, {}, error, {}, {}, second_owner_globals);
    VJ_TEST_REQUIRE(second_owner);
    auto original_source = CheckedSourceProgram::publish_tables(owner_tables, error);
    auto foreign_source = CheckedSourceProgram::publish_tables(second_owner_tables, error);
    VJ_TEST_REQUIRE(original_source && foreign_source);
    auto original_component = CheckedComponentProgram::freeze(original_source, 4096, error);
    auto foreign_component = CheckedComponentProgram::freeze(foreign_source, 4096, error);
    VJ_TEST_REQUIRE(original_component && foreign_component);
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_value_layouts(*original_component, *foreign_component, error));
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_global_bindings(*original_component, *original_component, error));
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::identical_global_bindings(*original_component, *foreign_component, error));
    VJ_TEST_REQUIRE(!error.empty());
    auto optimized_source = original_source->republish_optimized(error);
    VJ_TEST_REQUIRE(optimized_source);
    auto optimized_component = CheckedComponentProgram::freeze(optimized_source, 4096, error);
    VJ_TEST_REQUIRE(optimized_component);
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_global_bindings(*original_component, *optimized_component, error));
    const auto importer = [&](CheckedPackageId id, std::int64_t amount, bool decoy) {
        auto tables = owner_tables;
        tables.function_names_ = {"globalImporter"};
        tables.function_signatures_ = {owner_tables.function_signatures_[0]};
        tables.function_results_ = {owner_tables.function_results_[0]};
        tables.functions_ = {owner_tables.functions_[0]};
        tables.functions_[0].instructions[1].immediate = amount;
        tables.entry_ = 0; tables.initializers_.clear();
        tables.globals_.resize(1); tables.global_types_.resize(1);
        tables.global_bindings_ = {{data_id,CheckedGlobalRole::Import}};
        if (decoy) {
            tables.globals_.push_back(tables.globals_[0]);
            tables.global_types_.push_back(tables.global_types_[0]);
            tables.global_bindings_.push_back({{id,900},CheckedGlobalRole::Definition});
        }
        return tables;
    };
    // A foreign definition cannot impersonate the package named by an import.
    auto foreign_definitions=owner_tables;
    VJ_TEST_REQUIRE(!CheckedStorageUnit::create(fixture_unit_id(2),foreign_definitions,{{first_id,0}},{},{},error));
    std::vector<CheckedFunctionId> foreign_functions;
    for(std::uint32_t i=0;i<foreign_definitions.functions_.size();++i) foreign_functions.push_back({first_id,i});
    VJ_TEST_REQUIRE(!CheckedStorageUnit::create(fixture_unit_id(2),foreign_definitions,foreign_functions,{},{},error) &&
        error=="complete storage global definition has no admitted package owner");
    auto first_tables = importer(first_id,1,true);
    auto second_tables = importer(second_id,10,false);
    VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_tables(first_tables,error) &&
        error == "executable publication requires resolved global definitions");
    auto first = CheckedStorageUnit::create(fixture_unit_id(2),first_tables,{{first_id,0}},{},{},error, {}, {}, std::vector<CheckedGlobalId>{});
    auto second = CheckedStorageUnit::create(fixture_unit_id(3),second_tables,{{second_id,0}},{},{},error, {}, {}, std::vector<CheckedGlobalId>{});
    VJ_TEST_REQUIRE(first && second);
    for (bool definition_first : {false,true}) {
        const std::vector<CheckedStorageUnit::Owner> units = definition_first
            ? std::vector<CheckedStorageUnit::Owner>{first,owner,second,second_owner,owner}
            : std::vector<CheckedStorageUnit::Owner>{first,second,owner,second_owner,owner};
        auto linked = CheckedStorageUnit::link(units,error);
        if (!linked) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(linked && linked->owned_tables().globals_.size()==5 &&
            linked->owned_tables().global_bindings_.size()==5 && linked->owned_tables().initializers_.size()==2);
        const auto second_slot = definition_first ? 6u : 1u;
        auto code = CheckedComponentProgram::freeze(linked,4096,error); VJ_TEST_REQUIRE(code);
        const auto catalog = code->package_catalog();
        VJ_TEST_REQUIRE(catalog.size() == 4 && catalog[0]->identity().digest < catalog[1]->identity().digest &&
            catalog[1]->identity().digest < catalog[2]->identity().digest &&
            catalog[2]->identity().digest < catalog[3]->identity().digest);
        const auto owner_unit = code->package_unit(owner_id);
        VJ_TEST_REQUIRE(owner_unit && owner_unit->global_definitions().size() == 1);
        const auto owner_global = owner_unit->global_definitions().front().binding.id;
        VJ_TEST_REQUIRE(owner_global == data_id);
        const auto owner_physical = owner_unit->global_physical_slot(owner_global);
        VJ_TEST_REQUIRE(owner_physical);
        const auto& linked_globals = code->source()->owned_tables().global_bindings_;
        VJ_TEST_REQUIRE(*owner_physical < linked_globals.size() && linked_globals[*owner_physical].id == data_id);
        VJ_TEST_REQUIRE(code->package_unit(first_id)->global_definitions().empty() &&
            code->package_unit(second_id)->global_definitions().empty());
        const auto second_owner_unit = code->package_unit(second_owner_id);
        VJ_TEST_REQUIRE(second_owner_unit && second_owner_unit->global_definitions().size() == 2);
        auto session = ComponentProductSession::create(code,32,4096,error); VJ_TEST_REQUIRE(session);
        VJ_TEST_REQUIRE(session->runtime()->module() && session->runtime()->module()->global_domain_count() == 2);
        auto result = session->execute(error); VJ_TEST_REQUIRE(result && result->scalar(error)->bits==101);
        result = session->submit(second_slot,error); VJ_TEST_REQUIRE(result && result->scalar(error)->bits==111);
        result = session->submit(0,error); VJ_TEST_REQUIRE(result && result->scalar(error)->bits==112 && session->close(error));
        for (const bool aot : {false,true}) {
            CheckedProgramArtifact::Digest producer{};
            auto image=ComponentBaselineCode::emit_image(code,error); VJ_TEST_REQUIRE(image);
            auto bytes = CheckedProgramArtifact::encode(*code,"logicalGlobalImports.vj",producer,{},error,
                aot,aot?&*image:nullptr); VJ_TEST_REQUIRE(bytes);
            auto loaded = CheckedProgramArtifact::decode(*bytes,producer,{},error); VJ_TEST_REQUIRE(loaded);
            VJ_TEST_REQUIRE(loaded->aot_package==aot && bool(loaded->native_image)==aot);
            session = ComponentProductSession::create(loaded->component,32,4096,error,{},stdout,{},
                nullptr,nullptr,aot,loaded->native_image); VJ_TEST_REQUIRE(session);
            result = session->execute(error); VJ_TEST_REQUIRE(result && result->scalar(error)->bits==101);
            result = session->submit(second_slot,error); VJ_TEST_REQUIRE(result && result->scalar(error)->bits==111 && session->close(error));
        }
    }
    const std::array missing{first,second,second_owner};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(missing,error) && error=="global linking has an unowned import");
    auto duplicate_ids = owner_functions;
    for (auto& id : duplicate_ids) id.symbol += 100;
    auto duplicate = CheckedStorageUnit::create(fixture_unit_id(4),owner_tables,duplicate_ids,{},{},error); VJ_TEST_REQUIRE(duplicate);
    const std::array repeated{first,owner,duplicate};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(repeated,error) && error=="global linking has duplicate storage definitions");
    auto wrong = first_tables;
    wrong.globals_.push_back({VJ_CPP_SCALAR_BOOL,0,{}});
    wrong.global_types_.push_back(*wrong.checked_types_.identity(7));
    wrong.global_bindings_.push_back({owner_tables.global_bindings_[1].id,CheckedGlobalRole::Import});
    auto wrong_unit = CheckedStorageUnit::create(fixture_unit_id(2),wrong,{{first_id,0}},{},{},error); VJ_TEST_REQUIRE(wrong_unit);
    const std::array wrong_type{wrong_unit,owner};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(wrong_type,error) && error=="global import differs from its canonical definition type");
    auto incomplete = first_tables; incomplete.global_bindings_.clear();
    VJ_TEST_REQUIRE(!CheckedStorageUnit::create(fixture_unit_id(1),incomplete,{{first_id,0}},{},{},error) &&
        error=="complete storage unit requires exact global binding rows");
    auto wire=CheckedStorageUnitCodec::encode(*first,{},error); VJ_TEST_REQUIRE(wire);
    VJ_TEST_REQUIRE(CheckedStorageUnitCodec::decode(*wire,{},error));
    std::vector<std::uint8_t> needle(data_id.package.digest.begin(),data_id.package.digest.end());
    for(unsigned i=0;i<8;++i) needle.push_back(static_cast<std::uint8_t>(data_id.symbol>>(8*i)));
    needle.insert(needle.end(),{1,0,0,0});
    const auto found=std::search(wire->begin(),wire->end(),needle.begin(),needle.end());
    VJ_TEST_REQUIRE(found!=wire->end() &&
        std::search(found+1,wire->end(),needle.begin(),needle.end())==wire->end());
    const auto binding_offset=static_cast<std::size_t>(found-wire->begin());
    std::uint64_t table_bytes=0;
    for (unsigned i=0;i<8;++i) table_bytes|=std::uint64_t((*wire)[8+i])<<(8*i);
    VJ_TEST_REQUIRE(binding_offset>=64 && table_bytes<=wire->size()-64 &&
        binding_offset+44<=64+table_bytes);
    VJ_TEST_REQUIRE(CheckedProgramTablesCodec::decode(std::span(*wire).subspan(64,table_bytes),{},error));
    auto malformed=*wire;malformed[binding_offset+40]=2;
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(malformed,{},error));
    for(unsigned width=0;width<4;++width)
        VJ_TEST_REQUIRE(!CheckedProgramTablesCodec::decode(
            std::span(*wire).subspan(64,binding_offset+40+width-64),{},error));
    auto old_unit=*wire;old_unit[3]='2';old_unit[4]=2;
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(old_unit,{},error));
    auto old_tables=CheckedProgramTablesCodec::encode_unit(first_tables,{},error); VJ_TEST_REQUIRE(old_tables);
    (*old_tables)[4]=3;
    VJ_TEST_REQUIRE(!CheckedProgramTablesCodec::decode(*old_tables,{},error));
    auto left=fixture::node(IR_TYPE_STRUCT,{0});left.name="SharedRecord";
    left.field_names={"value"};left.nominal_declaration_id=1;
    left.defining_module="global-owner-fixture";left.has_declaration_offset=true;left.declaration_offset=1;
    auto right=left;right.nominal_declaration_id=2;right.declaration_offset=2;
    std::vector<CheckedTypeNode> nodes(owner_tables.checked_types_.nodes().begin(),owner_tables.checked_types_.nodes().end());
    const auto first_nominal=static_cast<std::uint32_t>(nodes.size());nodes.push_back(left);nodes.push_back(right);
    std::vector<std::uint32_t> roots(owner_tables.checked_types_.roots().begin(),owner_tables.checked_types_.roots().end());
    roots.push_back(first_nominal);roots.push_back(first_nominal+1);
    auto nominal_graph=CheckedTypeGraph::admit_owned(std::move(nodes),std::move(roots),error);VJ_TEST_REQUIRE(nominal_graph);
    auto nominal_owner=owner_tables;nominal_owner.checked_types_=*nominal_graph;
    nominal_owner.functions_.resize(3);nominal_owner.function_names_.resize(3);
    nominal_owner.function_signatures_.resize(3);nominal_owner.function_results_.resize(3);
    const auto nominal_storage=checked_type_storage(*nominal_graph,first_nominal);
    VJ_TEST_REQUIRE(nominal_storage);
    nominal_owner.globals_[1].scalar_type=*nominal_storage;
    nominal_owner.global_types_[1]=*nominal_graph->identity(first_nominal);
    auto nominal_import=first_tables;nominal_import.checked_types_=*nominal_graph;
    nominal_import.globals_.push_back(nominal_owner.globals_[1]);
    nominal_import.global_types_.push_back(*nominal_graph->identity(first_nominal+1));
    nominal_import.global_bindings_.push_back({owner_tables.global_bindings_[1].id,CheckedGlobalRole::Import});
    auto nominal_definition=CheckedStorageUnit::create(fixture_unit_id(1),nominal_owner,
        std::vector<CheckedFunctionId>(owner_functions.begin(),owner_functions.begin()+3),{},{},error);
    auto nominal_reference=CheckedStorageUnit::create(fixture_unit_id(3),nominal_import,{{first_id,0}},{},{},error);
    VJ_TEST_REQUIRE(nominal_definition && nominal_reference);
    const std::array nominal_conflict{nominal_reference,nominal_definition};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(nominal_conflict,error) &&
        error=="global import differs from its canonical definition type");
    const auto original_wire=std::vector<std::uint8_t>(owner->wire().begin(),owner->wire().end());
    bool recovered=false;unsigned failures=0;
    const std::array valid{first,owner,second};
    for(int budget=0;budget<=16384;budget=budget?budget*2:1) {
        std::shared_ptr<const CheckedSourceProgram> linked;
        fail_after=budget;
        try {linked=CheckedStorageUnit::link(valid,error);} catch(const std::bad_alloc&) {++failures;}
        fail_after=-1;
        VJ_TEST_REQUIRE(std::equal(owner->wire().begin(),owner->wire().end(),original_wire.begin(),original_wire.end()));
        if(linked) {VJ_TEST_REQUIRE(linked->owned_tables().globals_.size()==3);recovered=true;break;}
    }
    VJ_TEST_REQUIRE(recovered && failures>0);
    std::cout << "logical global owners: two import orders, one allocation/initializer, shared mutation, program/AOT, malformed wire, nominal mismatch and allocation recovery passed\n";
}
static void eager_registry_snapshots_survive_retry_and_retire_sources() {
    std::string error;
    auto fixture=counter_program();VJ_TEST_REQUIRE(fixture);
    const auto make_source=[&]() {
        const auto layout=fixture->source()->linked_metadata();
        auto owners=std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
            std::vector<CheckedSourceProgram::StorageSource>{fixture_storage(*layout->primary_package(),{},fixture->source())});
        return CheckedSourceProgram::publish_linked_storage(fixture_storage_inputs(*owners),*layout,error,nullptr,
            CheckedSourceProgram::PublicationTier::Baseline,owners);
    };
    auto source=make_source();VJ_TEST_REQUIRE(source);
    auto registry=source->executable_body_jobs();VJ_TEST_REQUIRE(registry);
    const auto id=source->linked_metadata()->body_order()[0];
    CheckedBodyRequest request{};request.package=id.package;request.package_generation=id.package.digest;request.function=id;
    VJ_TEST_REQUIRE(!registry->published_result(request).succeeded());
    std::promise<void> start;auto ready=start.get_future().share();
    const auto freeze=[&] {
        ready.wait();std::string detail;auto component=CheckedComponentProgram::freeze(source,4096,detail);
        if (!component) std::cerr << detail << '\n';VJ_TEST_REQUIRE(component);return component;
    };
    auto a=std::async(std::launch::async,freeze);auto b=std::async(std::launch::async,freeze);start.set_value();
    auto first=a.get(),second=b.get();
    auto payload=source->published_materialized_body(0);VJ_TEST_REQUIRE(payload);
    VJ_TEST_REQUIRE(registry->published_result(request).body==payload);
    const std::weak_ptr weak_source=source;
    first.reset();second.reset();source.reset();
    VJ_TEST_REQUIRE(weak_source.expired() && registry->request(request).body==payload);
    bool interrupted=false;unsigned failures=0;
    for (int budget=0;budget<2048 && !interrupted;++budget) {
        auto candidate=make_source();VJ_TEST_REQUIRE(candidate);
        auto jobs=candidate->executable_body_jobs();bool failed=false;
        std::shared_ptr<const CheckedComponentProgram> attempted;
        fail_after=budget;
        try {attempted=CheckedComponentProgram::freeze(candidate,4096,error);}
        catch (const std::bad_alloc&) {failed=true;}
        fail_after=-1;
        if (!failed) continue;
        ++failures;
        auto snapshot=candidate->published_materialized_body(0);
        if (!snapshot || jobs->published_result(request).succeeded()) continue;
        // A provider may already be installed when publishing its body runs
        // out of memory. It must retain the exact snapshot selected above.
        const auto registered=jobs->request(request);
        if (!registered.succeeded()) continue;
        VJ_TEST_REQUIRE(registered.body==snapshot);
        auto retry=CheckedComponentProgram::freeze(candidate,4096,error);VJ_TEST_REQUIRE(retry);
        VJ_TEST_REQUIRE(jobs->published_result(request).body==snapshot);
        const std::weak_ptr weak_candidate=candidate;
        retry.reset();candidate.reset();VJ_TEST_REQUIRE(weak_candidate.expired());
        interrupted=true;
    }
    VJ_TEST_REQUIRE(interrupted && failures>0);
    std::cout << "eager registry lifetime: concurrent first freeze, interrupted publication retry, canonical payload and source retirement passed\n";
}
static void optional_array_layouts_relocate_with_their_type_owner() {
    std::string error;
    auto source_record=fixture::node(IR_TYPE_STRUCT,{1});source_record.field_names={"items"};
    auto target_record=fixture::node(IR_TYPE_STRUCT,{2});target_record.field_names={"items"};
    const auto source=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_ARRAY,{0}),source_record},{1,2},error);
    const auto target=CheckedTypeGraph::admit_owned({target_record,fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_ARRAY,{1})},{0,2},error);
    VJ_TEST_REQUIRE(source && target);
    const auto source_layouts=CheckedAggregateLayoutPlan::capture(*source,error);
    const auto target_layouts=CheckedAggregateLayoutPlan::capture(*target,error);
    VJ_TEST_REQUIRE(source_layouts && target_layouts && source_layouts->layout(1)!=target_layouts->layout(2));
    const std::vector<std::uint32_t> map{1,2,0};
    for (std::uint32_t operation=1;operation<=4;++operation) {
        CheckedFunctionTables probe;probe.instructions.resize(1);
        auto& op=probe.instructions[0];op.opcode=VJ_CPP_OPCODE_CALL_HOST;
        op.host_module_index=optional_runtime_module;op.host_function_ordinal=operation;
        op.host_result_type_index=*source_layouts->layout(1)+6;
        VJ_TEST_REQUIRE(CheckedProgramTablesLinker::relocate_function_types(probe,*source,*target,map,
            *source_layouts,*target_layouts,error));
        VJ_TEST_REQUIRE(op.host_result_type_index==*target_layouts->layout(2)+6);
        for (std::uint32_t identity=0;identity<=5;++identity) {
            op.host_result_type_index=identity;
            VJ_TEST_REQUIRE(CheckedProgramTablesLinker::relocate_function_types(probe,*source,*target,map,
                *source_layouts,*target_layouts,error) && op.host_result_type_index==identity);
        }
        op.host_result_type_index=UINT32_MAX;
        VJ_TEST_REQUIRE(!CheckedProgramTablesLinker::relocate_function_types(probe,*source,*target,map,
            *source_layouts,*target_layouts,error));
    }
    std::cout << "optional array relocation: four operations, changed array layout, primitive tags and invalid layout rejection passed\n";
}

static void source_feedback_publishes_optimized_catalog_through_sync_jit() {
    std::string error;
    auto program = counter_program();
    auto baseline = ComponentBaselineCode::compile(program, error, nullptr, nullptr, true);
    VJ_TEST_REQUIRE(baseline && error.empty());
    auto tiers = ComponentExecutionTiers::create(program, baseline, error);
    VJ_TEST_REQUIRE(tiers && error.empty());
    tiers->enable_native_promotion();

    // A checked execution budget is the only heat source.  It crosses the
    // JIT threshold without manufacturing request invocations.
    tiers->observe_execution(0, static_cast<std::uint64_t>(
        ComponentExecutionTiers::jit_promotion_threshold) *
        ComponentExecutionTiers::work_feedback_quantum);
    VJ_TEST_REQUIRE(tiers->jit_candidate(0));
    VJ_TEST_REQUIRE(tiers->prepare_jit(0, error) && error.empty());
    VJ_TEST_REQUIRE(tiers->jit_for(0));
    const auto first_plan = program->function_plan(0, error);
    VJ_TEST_REQUIRE(first_plan && program->invalidate_function_plan_if_body_shape_mismatch(0, 0));
    const auto replacement_plan = program->function_plan(0, error);
    VJ_TEST_REQUIRE(replacement_plan && replacement_plan != first_plan);
    const auto prior_publication = tiers->publication_epoch();
    VJ_TEST_REQUIRE(tiers->prepare_jit(0, error) && error.empty());
    VJ_TEST_REQUIRE(tiers->publication_epoch() > prior_publication);

    // The same checked feedback state must make the ordinary package
    // eligible for optimized execution after its second threshold.  This
    // assertion catches a split compiler publication path where prepare_jit
    // publishes only the JIT bit and leaves native_optimized_ empty.
    const auto feedback_epoch_before_optimized = tiers->feedback_epoch();
    tiers->observe_execution(0, static_cast<std::uint64_t>(
        ComponentExecutionTiers::optimized_promotion_threshold -
        ComponentExecutionTiers::jit_promotion_threshold) *
        ComponentExecutionTiers::work_feedback_quantum);
    VJ_TEST_REQUIRE(tiers->feedback_epoch() != feedback_epoch_before_optimized);
    VJ_TEST_REQUIRE(tiers->promote_optimized_for_invocation(0));
    VJ_TEST_REQUIRE(tiers->has(ComponentExecutionTiers::Kind::NativeOptimized));
    tiers->retire();
    VJ_TEST_REQUIRE(!tiers->promote_optimized_for_invocation(0));
    std::cout << "source/program feedback publishes optimized catalog through synchronous JIT path passed\n";
}

static void source_feedback_publishes_optimized_catalog_through_async_jit() {
    std::string error;
    PausedTierCompilation gate;
    auto program = counter_program();
    auto tiers = ComponentExecutionTiers::create(program, {}, error,
        &PausedTierCompilation::observe, &gate);
    VJ_TEST_REQUIRE(tiers && error.empty());
    tiers->enable_native_promotion();
    tiers->observe_execution(0, static_cast<std::uint64_t>(
        ComponentExecutionTiers::jit_promotion_threshold) *
        ComponentExecutionTiers::work_feedback_quantum);
    {
        std::unique_lock lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5),
            [&] { return gate.entered; }));
    }
    gate.release();
    {
        std::unique_lock lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5),
            [&] { return gate.published != 0; }));
    }
    VJ_TEST_REQUIRE(tiers->jit_for(0));
    VJ_TEST_REQUIRE(tiers->native_optimized());
    const auto first_plan = program->function_plan(0, error);
    VJ_TEST_REQUIRE(first_plan && program->invalidate_function_plan_if_body_shape_mismatch(0, 0));
    const auto replacement_plan = program->function_plan(0, error);
    VJ_TEST_REQUIRE(replacement_plan && replacement_plan != first_plan);
    const auto prior_publication = tiers->publication_epoch();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (tiers->publication_epoch() == prior_publication && std::chrono::steady_clock::now() < deadline) {
        (void)tiers->schedule_jit(0);
        std::this_thread::yield();
    }
    VJ_TEST_REQUIRE(tiers->publication_epoch() > prior_publication);
    tiers->observe_execution(0, static_cast<std::uint64_t>(
        ComponentExecutionTiers::optimized_promotion_threshold -
        ComponentExecutionTiers::jit_promotion_threshold) *
        ComponentExecutionTiers::work_feedback_quantum);
    VJ_TEST_REQUIRE(tiers->promote_optimized_for_invocation(0));
    tiers->retire();
    VJ_TEST_REQUIRE(!tiers->promote_optimized_for_invocation(0));
    std::cout << "source/program feedback publishes optimized catalog through asynchronous JIT path passed\n";
}

static void jit_version_capacity_keeps_last_published_code() {
    std::string error;
    auto program = counter_program();
    auto baseline = ComponentBaselineCode::compile(program, error, nullptr, nullptr, true);
    VJ_TEST_REQUIRE(baseline && error.empty());
    auto tiers = ComponentExecutionTiers::create(program, baseline, error);
    VJ_TEST_REQUIRE(tiers && error.empty());
    for (unsigned version = 0; version < 16; ++version) {
        VJ_TEST_REQUIRE(tiers->prepare_jit(0, error) && error.empty());
        VJ_TEST_REQUIRE(program->invalidate_function_plan_if_body_shape_mismatch(0, 0));
        VJ_TEST_REQUIRE(program->function_plan(0, error));
    }
    VJ_TEST_REQUIRE(!tiers->prepare_jit(0, error));
    VJ_TEST_REQUIRE(error == "jit version is stale or exceeds its retention limit");
    const auto catalog = tiers->jit_for(0);
    const auto current_plan = program->function_plan(0, error);
    VJ_TEST_REQUIRE(catalog && current_plan);
    ComponentNativeFrame frame{};
    ComponentNativeCursor cursor{};
    ComponentNativeControl control{10};
    VJ_TEST_REQUIRE(catalog->run(0, frame, cursor, control, error,
        ComponentNativeEntryTier::Optimized, *current_plan));
    VJ_TEST_REQUIRE(control.exit == ComponentNativeExit::Handoff && control.remaining == 10 &&
        control.reserved == static_cast<std::uint32_t>(ComponentNativeHandoffReason::PlanMismatch));
    tiers->retire();
}

static void stale_background_jit_retries_for_replacement_plan() {
    struct Gate {
        std::mutex mutex;
        std::condition_variable changed;
        bool entered = false, released = false;
        static void observe(void* opaque, const char* phase, double) {
            auto& gate = *static_cast<Gate*>(opaque);
            const std::string_view event(phase);
            if (event != "cpp.component-optimized.compile.f0" &&
                event != "cpp.component-version.compile.f0") return;
            std::unique_lock lock(gate.mutex);
            if (gate.entered) return;
            gate.entered = true;
            gate.changed.notify_all();
            gate.changed.wait(lock, [&] { return gate.released; });
        }
    } gate;
    std::string error;
    auto program = counter_program();
    auto baseline = ComponentBaselineCode::compile(program, error, &Gate::observe, &gate, true);
    VJ_TEST_REQUIRE(baseline && program->function_plan(0, error));
    auto tiers = ComponentExecutionTiers::create(program, baseline, error);
    VJ_TEST_REQUIRE(tiers);
    tiers->enable_native_promotion();
    tiers->observe_execution(0, static_cast<std::uint64_t>(
        ComponentExecutionTiers::jit_promotion_threshold) * ComponentExecutionTiers::work_feedback_quantum);
    {
        std::unique_lock lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(10), [&] { return gate.entered; }));
    }
    VJ_TEST_REQUIRE(program->invalidate_function_plan_if_body_shape_mismatch(0, 0));
    VJ_TEST_REQUIRE(program->function_plan(0, error));
    {
        std::lock_guard lock(gate.mutex);
        gate.released = true;
        gate.changed.notify_all();
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!tiers->jit_for(0) && std::chrono::steady_clock::now() < deadline) {
        (void)tiers->schedule_jit(0);
        std::this_thread::yield();
    }
    VJ_TEST_REQUIRE(tiers->jit_for(0));
    tiers->retire();
}

static void construction_units_lower_private_domains_before_linking() {
    std::string error;
    const std::string text=
        "mut counter: int = 40; "
        "func bump<T>() -> int { counter = counter + 1; return counter; } "
        "func unrelated() -> string { return \"UNRELATED_RESOURCE\"; } "
        "func main() -> int { return bump<int>() + bump<string>(); }";
    const auto path=std::filesystem::absolute("tests/constructionUnits.vj").string();
    auto compiler=vj::semantic::CheckedSourceOwner::check(text,path,error);
    VJ_TEST_REQUIRE(compiler);
    auto* table=compiler->graph().nodes()[0].analyzer->symbol_table;
    const auto* entry=symbol_table_lookup(table,"main");
    const auto* bump=symbol_table_lookup(table,"bump");
    const auto* unrelated=symbol_table_lookup(table,"unrelated");
    const auto* global=symbol_table_lookup(table,"counter");
    VJ_TEST_REQUIRE(entry && bump && unrelated && global);
    auto instances=std::make_shared<CheckedExecutionInstances>(&compiler->graph(),CheckedExecutionInstances::Profile{});
    const std::array definitions{entry,bump,unrelated};const std::array globals{global};
    const std::array roots{unrelated};
    VJ_TEST_REQUIRE(instances->collect(definitions,*entry,globals,nullptr,roots));
    std::uint32_t root=UINT32_MAX,integer=UINT32_MAX,string=UINT32_MAX,poison=UINT32_MAX;
    for (std::uint32_t i=0;i<instances->functions.size();++i) {
        const auto& item=*instances->functions[i];
        if (item.definition==entry) root=i;
        if (item.definition==unrelated) poison=i;
        if (item.definition==bump && item.arguments.size()==1) {
            if (item.arguments[0].value->kind==TypeKind::TYPE_INT) integer=i;
            if (item.arguments[0].value->kind==TypeKind::TYPE_STRING) string=i;
        }
    }
    VJ_TEST_REQUIRE(root!=UINT32_MAX && integer!=UINT32_MAX && string!=UINT32_MAX && poison!=UINT32_MAX);
    const auto* analyzer=compiler->graph().nodes()[0].analyzer;
    VJModule module{};module.status=MODULE_STATUS_LOADED;module.compile_phase=MODULE_COMPILE_PHASE_FINALIZED;
    module.ast=const_cast<ASTProgram*>(analyzer->checked_module_program);
    module.semantic_analyzer=const_cast<SemanticAnalyzer*>(analyzer);module.semantic_symbol_table=analyzer->symbol_table;
    module.source=text.c_str();module.source_length=text.size();module.resolved_path=path.c_str();
    vj::PackageTypedProduct product;
    VJ_TEST_REQUIRE(product.publish_module(path,&module) &&
        product.seal(static_cast<VJModuleLoader*>(analyzer->module_loader),path));
    // Entry selection cannot change the complete storage generation of the
    // same sealed module, including its private nongeneric body and data.
    std::vector<CheckedStorageUnit::Owner> canonical_units;
    std::optional<CheckedFunctionId> first_entry;
    for (const auto* selected_entry:std::array{entry,unrelated}) {
        auto ordinary=CheckedSourceProgram::plan_admitted_graph(compiler->graph(),product,*selected_entry,error);
        if (!ordinary) std::cerr << "ordinary construction plan: " << error << '\n';
        VJ_TEST_REQUIRE(ordinary && ordinary->units.size()==3 && ordinary->packages.size()==1 &&
            ordinary->packages[0].units.size()==ordinary->units.size());
        for (std::uint32_t unit_index=0;unit_index<ordinary->units.size();++unit_index)
            VJ_TEST_REQUIRE(std::find(ordinary->packages[0].units.begin(),ordinary->packages[0].units.end(),unit_index)!=
                ordinary->packages[0].units.end());
        const auto app=ordinary->order.entry.package;
        if (!first_entry) first_entry=ordinary->order.entry;
        else VJ_TEST_REQUIRE(*first_entry!=ordinary->order.entry);
        auto layout=std::make_shared<CheckedLinkedProgramMetadata>();
        VJ_TEST_REQUIRE(layout->add_package(app,error));
        std::vector<CheckedSourceProgram::StorageSource> sources;
        std::vector<std::shared_ptr<CheckedSourceProgram>> lowered_sources;
        std::vector<CheckedProgramTablesLinker::StorageInput> inputs;
        for (const auto& unit:ordinary->units) {
            auto lowered=CheckedSourceProgram::lower_construction_unit(compiler->graph(),*selected_entry,error,
                unit,ordinary->nominals);
            VJ_TEST_REQUIRE(lowered && lowered->entry_function()==UINT32_MAX);
            std::vector<CheckedFunctionId> local_ids;
            for (const auto i:unit.functions) local_ids.push_back(unit.catalog->functions()[i]);
            for (const auto i:unit.initializers) local_ids.push_back(unit.catalog->initializers()[i]);
            VJ_TEST_REQUIRE(lowered->bind_semantic_function_identities(local_ids,error));
            lowered->attach_source_generation(compiler);
            auto owner=std::make_shared<CheckedSourceProgram>(std::move(*lowered));
            lowered_sources.push_back(owner);
            auto local=std::make_shared<CheckedLinkedProgramMetadata>();
            VJ_TEST_REQUIRE(local->add_package(app,error));
            for (const auto& id:local_ids) {
                VJ_TEST_REQUIRE(layout->add_body(id,error) && local->add_body(id,error));
            }
            local->set_primary_package(app,static_cast<std::uint32_t>(local_ids.size()));
            VJ_TEST_REQUIRE(local->add_module_owner(unit.module_owner,error) &&
                layout->add_module_owner(unit.module_owner,error));
            inputs.push_back({&owner->owned_tables(),local->body_order()});
            sources.push_back({unit.identity.digest,owner,local});
        }
        layout->set_primary_package(app,static_cast<std::uint32_t>(layout->body_order().size()));
        const auto retained_sources=std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(sources);
        for (unsigned mutation=0;mutation<10;++mutation) {
            auto changed=*ordinary;
            if (mutation==0) changed.order.entry.symbol^=1;
            if (mutation==1) changed.order.initializers.clear();
            if (mutation==2) changed.catalog.reset();
            if (mutation==3) changed.units[0].module_owner.generation[0]^=1;
            if (mutation==4) changed.units[0].identity.digest[0]^=1;
            if (mutation==5) changed.units.erase(changed.units.begin());
            if (mutation==6) changed.packages.clear();
            if (mutation==7) changed.packages[0].identity[0]^=1;
            if (mutation==8 && !changed.packages[0].global_bindings.empty())
                changed.packages[0].global_bindings[0].role=CheckedGlobalRole::Import;
            if (mutation==9 && changed.units.size()>1 && !changed.packages[0].global_bindings.empty())
                changed.units[1].global_bindings.push_back(changed.packages[0].global_bindings[0]);
            VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_construction(changed,lowered_sources,inputs,*layout,error,retained_sources));
        }
        VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_construction(*ordinary,lowered_sources,inputs,*layout,error,{}));
        auto linked=CheckedSourceProgram::publish_construction(*ordinary,lowered_sources,inputs,*layout,error,retained_sources);
        if (!linked) std::cerr << "ordinary construction publication: " << error << '\n';
        VJ_TEST_REQUIRE(linked);
        auto component=CheckedComponentProgram::freeze(linked,4096,error);VJ_TEST_REQUIRE(component);
        auto session=ComponentProductSession::create(component,32,4096,error);VJ_TEST_REQUIRE(session);
        auto value=session->execute(error);VJ_TEST_REQUIRE(value);
        if (selected_entry==entry) VJ_TEST_REQUIRE(value->scalar(error)->bits==83);
        else VJ_TEST_REQUIRE(value->string(error)=="UNRELATED_RESOURCE");
        VJ_TEST_REQUIRE(session->close(error));
        auto captured=CheckedStorageUnitCapture::capture(*component,{},error);
        VJ_TEST_REQUIRE(captured && captured->size()==3);
        if (canonical_units.empty())
            canonical_units.assign(captured->begin(),captured->end());
        else for (const auto& candidate:*captured) {
            const auto original=std::find_if(canonical_units.begin(),canonical_units.end(),
                [&](const auto& u){return u->identity()==candidate->identity();});
            VJ_TEST_REQUIRE(original!=canonical_units.end() && (*original)->same_generation(*candidate));
        }
    }
    canonical_units.clear();
    std::cout << "ordinary construction planning: three canonical units, entry-independent generations, explicit entries and results83/string passed\n";
    auto catalog=CheckedSourceProgram::admit_construction_catalog(compiler->graph(),product,instances,error);
    if (!catalog) std::cerr << "construction catalog: " << error << '\n';
    VJ_TEST_REQUIRE(catalog);
    auto ids=std::make_shared<const std::vector<CheckedFunctionId>>(catalog->functions());
    {
        VJ_TEST_REQUIRE(ids->size()>1);
        std::vector<std::optional<std::uint32_t>> retained(ids->size());retained[0]=0;
        std::unordered_set<CheckedFunctionId,CheckedFunctionIdHash> owned(ids->begin()+1,ids->end());
        VJ_TEST_REQUIRE(checked_constructed_function_coverage(*ids,retained,owned));
        const auto count=owned.size();owned.erase((*ids)[1]);owned.insert((*ids)[0]);
        VJ_TEST_REQUIRE(owned.size()==count && !checked_constructed_function_coverage(*ids,retained,owned));
        retained.pop_back();VJ_TEST_REQUIRE(!checked_constructed_function_coverage(*ids,retained,owned));
        std::cout << "construction coverage: exact owned set passes; equal-count retained substitution and truncated classification reject\n";
    }
    const auto app=(*ids)[root].package;
    VJ_TEST_REQUIRE((*ids)[integer]!=(*ids)[string]);
    const auto initializer=catalog->initializers()[0];const CheckedGlobalId data{app,900};

    const auto plan=[&](unsigned tag,std::vector<std::uint32_t> functions,bool owns_global) {
        CheckedSourceProgram::ConstructionUnit unit;unit.instances=instances;unit.catalog=catalog;unit.functions=std::move(functions);
        if (unit.functions==std::vector<std::uint32_t>{root}) unit.entry_instance=root;
        unit.references=ids;unit.identity=fixture_unit_id(tag);
        unit.module_owner=*catalog->module_owner(entry->declaration);
        for (std::uint32_t i=0;i<instances->functions.size();++i)
            unit.callable_placements.push_back(CheckedExecutionInstances::external_function_base+i);
        for (std::uint32_t i=0;i<unit.functions.size();++i) unit.callable_placements[unit.functions[i]]=i;
        if (owns_global) {unit.initializers={0};unit.global_bindings={{data,CheckedGlobalRole::Definition}};}
        else if (unit.functions!=std::vector<std::uint32_t>{root}) {
            unit.imported_globals={global};unit.global_bindings={{data,CheckedGlobalRole::Import}};
        }
        return unit;
    };
    const auto original_references=instances->functions[root]->types->references();
    CheckedProgramArtifact::Digest producer{};producer[0]=67;
    std::vector<std::vector<std::uint8_t>> artifacts;
    for (bool reversed:{false,true}) {
        std::vector<std::shared_ptr<const CheckedSourceProgram>> leaves;
        std::vector<CheckedSourceProgram::StorageSource> retained;
        auto metadata=std::make_shared<CheckedLinkedProgramMetadata>();
        VJ_TEST_REQUIRE(metadata->add_package(app,error));
        const auto append=[&](const CheckedSourceProgram::ConstructionUnit& unit,CheckedFunctionId function) {
            auto lowered=CheckedSourceProgram::lower_construction_unit(compiler->graph(),*entry,error,unit);
            if (!lowered) std::cerr << "construction unit: " << error << '\n';
            VJ_TEST_REQUIRE(lowered && lowered->functions().size()==1);
            VJ_TEST_REQUIRE(lowered->bind_semantic_function_identities({function},error));
            lowered->attach_source_generation(compiler);
            VJ_TEST_REQUIRE(lowered->prepare_admission_certificate(error));
            if (!unit.initializers.empty()) {
                VJ_TEST_REQUIRE(lowered->entry_function()==UINT32_MAX && !lowered->product_entry_admitted());
                VJ_TEST_REQUIRE(!admit_program_cfg(lowered->owned_tables(),error) &&
                    error=="program launch requires an explicit entry");
                auto stored=CheckedStorageUnit::create(unit.identity,lowered->owned_tables(),{function},{},{},error,{},unit.module_owner);
                VJ_TEST_REQUIRE(stored && stored->tables().entry_==UINT32_MAX);
                const std::array owners{stored};
                VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::encode(owners,false,{},error));
                auto wire=CheckedStorageUnitCatalogCodec::encode(owners,false,{},error,function.package);
                VJ_TEST_REQUIRE(wire);
                auto decoded=CheckedStorageUnitCatalogCodec::decode(*wire,{},error);
                VJ_TEST_REQUIRE(decoded && decoded->units[0]->tables().entry_==UINT32_MAX);
                VJ_TEST_REQUIRE(!CheckedStorageUnit::link(owners,error));
                VJ_TEST_REQUIRE(!CheckedStorageUnit::link(owners,error,function.package));
            }
            auto leaf=std::make_shared<CheckedSourceProgram>(std::move(*lowered));
            auto layout=std::make_shared<CheckedLinkedProgramMetadata>();
            VJ_TEST_REQUIRE(layout->add_package(function.package,error) && layout->add_body(function,error));
            VJ_TEST_REQUIRE(layout->add_module_owner(unit.module_owner,error) && metadata->add_module_owner(unit.module_owner,error));
            layout->set_primary_package(function.package,1);
            retained.push_back({unit.identity.digest,leaf,layout});leaves.push_back(std::move(leaf));
            VJ_TEST_REQUIRE(metadata->add_body(function,error));
        };
        if (!reversed) append(plan(11,{root},false),(*ids)[root]);
        if (reversed) {
            append(plan(13,{string},false),(*ids)[string]);append(plan(14,{},true),initializer);
            append(plan(12,{integer},false),(*ids)[integer]);
            append(plan(11,{root},false),(*ids)[root]);
        } else {
            append(plan(14,{},true),initializer);append(plan(12,{integer},false),(*ids)[integer]);
            append(plan(13,{string},false),(*ids)[string]);
        }
        metadata->set_primary_package(app,4);
        const auto inputs=fixture_storage_inputs(retained);
        const CheckedSourceProgram::ExecutionOrder order{(*ids)[root],{initializer}};
        auto linked=CheckedSourceProgram::publish_linked_storage(inputs,*metadata,error,nullptr,
            CheckedSourceProgram::PublicationTier::Baseline,
            std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(retained),&order);
        if (!linked) std::cerr << "construction link: " << error << '\n';
        VJ_TEST_REQUIRE(linked && linked->owned_tables().globals_.size()==1 && linked->initializers_snapshot().size()==1);
        auto component=CheckedComponentProgram::freeze(linked,4096,error);VJ_TEST_REQUIRE(component);
        auto session=ComponentProductSession::create(component,32,4096,error);VJ_TEST_REQUIRE(session);
        auto result=session->execute(error);
        if (!result) std::cerr << "construction execute: " << error << '\n';
        VJ_TEST_REQUIRE(result && result->scalar(error)->bits==83 && session->close(error));
        const auto root_body=linked->published_materialized_body(linked->entry_function());
        VJ_TEST_REQUIRE(root_body);
        std::vector<CheckedFunctionId> observed_targets;
        for (const auto& op:root_body->instructions) if (op.opcode==VJ_CPP_OPCODE_CALL_DIRECT) {
            VJ_TEST_REQUIRE(op.target_function<metadata->body_order().size());
            observed_targets.push_back(metadata->body_order()[op.target_function]);
        }
        VJ_TEST_REQUIRE((observed_targets==std::vector<CheckedFunctionId>{(*ids)[integer],(*ids)[string]}));
        for (bool aot:{false,true}) {
            auto artifact=CheckedProgramArtifact::encode(*component,path,producer,{},error,aot);
            if (!artifact) std::cerr << "source unit artifact: " << error << '\n';
            VJ_TEST_REQUIRE(artifact);artifacts.push_back(std::move(*artifact));
        }
        auto captured=CheckedStorageUnitCapture::capture(*component,{},error);VJ_TEST_REQUIRE(captured);
        auto reordered=CheckedStorageUnit::link(*captured,error,app,&order);VJ_TEST_REQUIRE(reordered);
        auto malformed_order=order;malformed_order.initializers.clear();
        VJ_TEST_REQUIRE(!CheckedStorageUnit::link(*captured,error,app,&malformed_order));
        malformed_order=order;malformed_order.initializers.push_back(initializer);
        VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::encode(*captured,false,{},error,app,&malformed_order));
        malformed_order=order;malformed_order.initializers={(*ids)[integer]};
        VJ_TEST_REQUIRE(!CheckedStorageUnit::link(*captured,error,app,&malformed_order));
        malformed_order=order;malformed_order.entry={app,UINT64_MAX};
        VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::encode(*captured,false,{},error,app,&malformed_order));
        for (const auto& leaf:leaves) {
            VJ_TEST_REQUIRE(leaf->literal_count()==0);
            VJ_TEST_REQUIRE(leaf->lowering_context()->named_instances.size()<=1);
            for (const auto& name:leaf->function_names()) VJ_TEST_REQUIRE(name.find("unrelated")==std::string::npos);
        }
        const auto selected=std::find_if(leaves.begin(),leaves.end(),[&](const auto& leaf) {
            return leaf->semantic_function_identities()[0]==(*ids)[integer];
        });
        VJ_TEST_REQUIRE(selected!=leaves.end());
        VJ_TEST_REQUIRE(std::none_of((*selected)->checked_types().nodes().begin(),(*selected)->checked_types().nodes().end(),
            [](const auto& node) {return node.kind==IR_TYPE_STRING;}));
    }
    const auto& unchanged=instances->functions[root]->types->references();
    VJ_TEST_REQUIRE(unchanged.size()==original_references.size());
    for (const auto& [use,reference]:original_references) VJ_TEST_REQUIRE(unchanged.at(use).identity==reference.identity);
    auto invalid=plan(15,{root},false);invalid.callable_placements[integer]=0;
    VJ_TEST_REQUIRE(!CheckedSourceProgram::lower_construction_unit(compiler->graph(),*entry,error,invalid));
    invalid=plan(15,{root},false);invalid.module_owner.generation[0]^=1;
    VJ_TEST_REQUIRE(!CheckedSourceProgram::lower_construction_unit(compiler->graph(),*entry,error,invalid) &&
        error=="source construction callable differs from its sealed module owner");
    invalid=plan(15,{root},false);
    std::swap(invalid.callable_placements[integer],invalid.callable_placements[string]);
    VJ_TEST_REQUIRE(!CheckedSourceProgram::lower_construction_unit(compiler->graph(),*entry,error,invalid) &&
        error=="source construction import changes its concrete callable identity");
    invalid=plan(15,{root},false);invalid.references.reset();
    VJ_TEST_REQUIRE(!CheckedSourceProgram::lower_construction_unit(compiler->graph(),*entry,error,invalid));
    invalid=plan(15,{integer,integer},false);
    VJ_TEST_REQUIRE(!CheckedSourceProgram::lower_construction_unit(compiler->graph(),*entry,error,invalid));
    invalid=plan(15,{integer},false);invalid.global_bindings[0].role=CheckedGlobalRole::Definition;
    VJ_TEST_REQUIRE(!CheckedSourceProgram::lower_construction_unit(compiler->graph(),*entry,error,invalid));
    invalid={};
    const std::weak_ptr weak_instances=instances;
    const std::weak_ptr weak_catalog=catalog;
    const std::weak_ptr weak_compiler=compiler;
    instances.reset();catalog.reset();compiler.reset();
    VJ_TEST_REQUIRE(weak_instances.expired() && weak_catalog.expired() && weak_compiler.expired());
    for (const auto& bytes:artifacts) {
        auto loaded=CheckedProgramArtifact::decode(bytes,producer,{},error);
        if (!loaded) std::cerr << "source-free unit artifact: " << error << '\n';
        VJ_TEST_REQUIRE(loaded && loaded->program->storage_sources().empty());
        auto session=ComponentProductSession::create(loaded->component,32,4096,error);VJ_TEST_REQUIRE(session);
        auto result=session->execute(error);
        VJ_TEST_REQUIRE(result && result->scalar(error)->bits==83 && session->close(error));
    }
    std::cout << "source construction units: selected roots, exact generic imports, private references, initializer-only units, explicit order, four source-free program/AOT replays result83 and malformed plan rejection passed\n";
}

static void complete_storage_units_share_data_and_reject_conflicts() {
    std::string error;
    auto checked = [&]() {
    auto original = counter_program();
    VJ_TEST_REQUIRE(original);
    auto helper = original->source()->owned_tables();
    VJ_TEST_REQUIRE(helper.literals_.append("helper-owned", error));
    helper.captures_ = {{.scalar_type=VJ_CPP_SCALAR_INT,.mode=VJ_CPP_CAPTURE_VALUE}};
    helper.capture_types_ = {helper.function_results_[0]};
    CheckedPackageId dependency{}; dependency.digest[0] = 241;
    CheckedPackageId application{}; application.digest[0] = 242;
    for (auto& binding : helper.global_bindings_) binding.id.package = dependency;
    std::vector<CheckedFunctionId> helper_ids;
    for (std::uint32_t i=0; i<helper.functions_.size(); ++i) helper_ids.push_back({dependency,i});
    auto shared = CheckedStorageUnit::create(fixture_unit_id(1),helper, helper_ids, {}, {}, error);
    VJ_TEST_REQUIRE(shared);
    auto repeated = CheckedStorageUnit::create(fixture_unit_id(1),helper, helper_ids, {}, {}, error);
    VJ_TEST_REQUIRE(repeated && repeated != shared && repeated->same_generation(*shared));
    // A different local type domain forces the linker to resolve the target's
    // signature from its own unit, rather than use the caller's type word.
    auto graph = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I1),
        fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_FUNCTION,{1})},{2},error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables caller; caller.checked_types_ = *graph;
    caller.function_names_ = {"main"};
    caller.function_signatures_ = {*graph->identity(2)};
    caller.function_results_ = {*graph->identity(1)};
    caller.functions_.resize(1);
    caller.globals_ = {{VJ_CPP_SCALAR_INT,0,{}}};
    caller.global_types_ = {*graph->identity(1)};
    caller.global_bindings_ = {{{application,0},CheckedGlobalRole::Definition}};
    caller.captures_ = {{.scalar_type=VJ_CPP_SCALAR_INT,.mode=VJ_CPP_CAPTURE_VALUE}};
    caller.capture_types_ = {*graph->identity(1)};
    VJ_TEST_REQUIRE(caller.literals_.append("caller-owned",error));
    auto& body = caller.functions_[0];
    body.descriptor.value_count=3; body.descriptor.result_type=VJ_CPP_SCALAR_INT;
    body.value_type_roots={*graph->identity(2),*graph->identity(1),*graph->identity(1)};
    body.instructions={
        {.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,
         .immediate=CheckedExecutionInstances::external_function_base,
         .target_function=CheckedExecutionInstances::external_function_base},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.left=0,
         .target_function=CheckedExecutionInstances::external_function_base},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.left=0,
         .target_function=CheckedExecutionInstances::external_function_base}};
    body.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    const std::vector<CheckedFunctionId> caller_ids{{application,0}};
    std::vector<CheckedFunctionRelocation> references{
        {{application,0},{dependency,0},0,UINT32_MAX,0,false,CheckedFunctionReferenceKind::FunctionValue},
        {{application,0},{dependency,0},1,UINT32_MAX,0,false},
        {{application,0},{dependency,0},2,UINT32_MAX,0,false}};
    auto front=CheckedStorageUnit::create(fixture_unit_id(2),caller,caller_ids,references,{},error);
    if (!front) std::cerr << "unit caller: " << error << '\n';
    VJ_TEST_REQUIRE(front);
    // Existing bounded table transport already carries unresolved references;
    // only final complete publication may authorize their execution.
    auto transport=CheckedProgramTablesCodec::encode(caller,{},error);
    VJ_TEST_REQUIRE(transport && CheckedProgramTablesCodec::decode(*transport,{},error));
    transport->pop_back();
    VJ_TEST_REQUIRE(!CheckedProgramTablesCodec::decode(*transport,{},error));
    static_assert(!std::is_copy_constructible_v<CheckedStorageUnit> && !std::is_move_constructible_v<CheckedStorageUnit>);
    auto unit_bytes=CheckedStorageUnitCodec::encode(*front,{},error);VJ_TEST_REQUIRE(unit_bytes);
    ComponentCandidateMemory denied_envelope(0);
    bool envelope_limited=false;
    try {(void)CheckedStorageUnitCodec::encode(*front,{},error,&denied_envelope);}
    catch(const ComponentCandidateMemory::LimitExceeded&){envelope_limited=true;}
    VJ_TEST_REQUIRE(envelope_limited && denied_envelope.reserved_bytes()==0);
    ComponentCandidateMemory partial_envelope(16);
    bool partial_limited=false;
    try {(void)CheckedStorageUnitCodec::encode(*front,{},error,&partial_envelope);}
    catch(const ComponentCandidateMemory::LimitExceeded&){partial_limited=true;}
    VJ_TEST_REQUIRE(partial_limited && partial_envelope.peak_reserved_bytes()>0 &&
        partial_envelope.reserved_bytes()==0);
    ComponentCandidateMemory allowed_envelope(65536);
    auto accounted_bytes=CheckedStorageUnitCodec::encode(*front,{},error,&allowed_envelope);
    VJ_TEST_REQUIRE(accounted_bytes && *accounted_bytes==*unit_bytes &&
        allowed_envelope.peak_reserved_bytes()>0 && allowed_envelope.reserved_bytes()==0);
    auto restored=CheckedStorageUnitCodec::decode(*unit_bytes,{},error);
    VJ_TEST_REQUIRE(restored && restored->same_generation(*front));
    for (std::size_t prefix=0;prefix<64;++prefix)
        VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(std::span(*unit_bytes).first(prefix),{},error));
    auto malformed=*unit_bytes;malformed.push_back(0);
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(malformed,{},error));
    malformed=*unit_bytes;malformed.pop_back();
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(malformed,{},error));
    const auto reference_start=64+front->wire().size()+front->identities().size()*40;
    malformed=*unit_bytes;malformed[reference_start]=1;
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(malformed,{},error));
    malformed=*unit_bytes;malformed[reference_start+55]=1;
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(malformed,{},error));
    malformed=*unit_bytes;malformed[16]=255;malformed[17]=255;malformed[18]=255;malformed[19]=255;
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(malformed,{},error));
    CheckedProgramTablesCodec::Limits tiny;tiny.bytes=23;
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::encode(*front,tiny,error));
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(*unit_bytes,tiny,error));
    for (unsigned limit=0;limit<4;++limit) {
        CheckedProgramTablesCodec::Limits nested;
        if(limit==0) nested.values=0;
        if(limit==1) nested.string_bytes=0;
        if(limit==2) nested.rows=0;
        if(limit==3) nested.types.bytes=0;
        VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::encode(*front,nested,error));
        VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(*unit_bytes,nested,error));
    }
    // A library unit can contain only parameterized functions. It is not an
    // independently launchable program and must not acquire that restriction.
    auto library=helper;
    library.function_names_={helper.function_names_[4]};
    library.function_signatures_={helper.function_signatures_[4]};
    library.function_results_={helper.function_results_[4]};
    library.functions_={helper.functions_[4]};
    library.initializers_.clear();library.globals_.clear();library.global_types_.clear();library.global_bindings_.clear();
    library.captures_.clear();library.capture_types_.clear();
    VJ_TEST_REQUIRE(!CheckedProgramTablesCodec::encode(library,{},error));
    auto callable=CheckedStorageUnit::create(fixture_unit_id(3),library,{{dependency,4}},{},{},error);
    VJ_TEST_REQUIRE(callable);
    auto callable_wire=CheckedStorageUnitCodec::encode(*callable,{},error);
    VJ_TEST_REQUIRE(callable_wire && CheckedStorageUnitCodec::decode(*callable_wire,{},error));
    VJ_TEST_REQUIRE(!CheckedStorageUnit::create({},helper,helper_ids,{},{},error) &&
        error=="complete storage unit has no construction identity");
    // A unit is its complete construction owner, even if every function was
    // replaced. No common first function is needed to detect this conflict.
    auto disjoint=CheckedStorageUnit::create(shared->identity(),library,{{dependency,99}},{},{},error);
    VJ_TEST_REQUIRE(disjoint);
    const std::array changed_members{front,shared,disjoint};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(changed_members,error) &&
        error=="complete storage closure has conflicting owner generations");
    VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::encode(changed_members,false,{},error) &&
        error=="persisted complete unit catalog repeats a construction identity");
    auto other_members=CheckedStorageUnit::create(fixture_unit_id(8),library,{{dependency,99}},{},{},error);
    VJ_TEST_REQUIRE(other_members);
    const std::array independent_catalog{shared,other_members};
    auto catalog=CheckedStorageUnitCatalogCodec::encode(independent_catalog,false,{},error);
    VJ_TEST_REQUIRE(catalog && CheckedStorageUnitCatalogCodec::decode(*catalog,{},error));
    const auto shared_wire=CheckedStorageUnitCodec::encode(*shared,{},error);VJ_TEST_REQUIRE(shared_wire);
    std::uint32_t schedule_rows=0;
    for (unsigned i=0;i<4;++i) schedule_rows|=std::uint32_t((*catalog)[12+i])<<(8*i);
    const auto second_identity=112+40*schedule_rows+8+shared_wire->size()+8+32;
    const auto shared_identity=shared->identity();
    VJ_TEST_REQUIRE(second_identity+32<=catalog->size());
    std::copy(shared_identity.digest.begin(),shared_identity.digest.end(),catalog->begin()+second_identity);
    VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::decode(*catalog,{},error) &&
        error=="persisted complete unit catalog repeats a construction identity");
    auto renamed=CheckedStorageUnit::create(fixture_unit_id(7),helper,helper_ids,{},{},error);
    VJ_TEST_REQUIRE(renamed && !renamed->same_generation(*shared));
    const std::array overlapping_owners{front,shared,renamed};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(overlapping_owners,error) &&
        error=="complete storage closure partially overlaps another owner");
    auto zero_identity=*unit_bytes;
    std::fill(zero_identity.begin()+32,zero_identity.begin()+64,0);
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(zero_identity,{},error));
    for (unsigned version=1;version<4;++version) {
        auto old=*unit_bytes;old[4]=static_cast<std::uint8_t>(version);
        VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(old,{},error));
    }
    std::cout << "explicit construction units: identity roundtrip, disjoint member conflict, distinct-owner overlap, zero and old wire rejection passed\n";

    front=std::move(restored); // The executable positive control crosses full-unit wire transport.
    std::array<CheckedStorageUnit::Owner,3> units{front,shared,repeated};
    auto program=CheckedStorageUnit::link(units,error);
    if (!program) std::cerr << "complete unit link: " << error << '\n';
    VJ_TEST_REQUIRE(program && program->functions().size()==6);
    VJ_TEST_REQUIRE(program->owned_tables().globals_.size()==3 &&
        program->owned_tables().initializers_.size()==1 && program->capture_count()==2 && program->literal_count()==2);
    front=CheckedStorageUnit::create(fixture_unit_id(2),caller,caller_ids,references,{},error);
    shared=CheckedStorageUnit::create(fixture_unit_id(1),helper,helper_ids,{}, {},error);
    auto changed=helper; changed.functions_[1].instructions[0].immediate=200;
    auto conflict=CheckedStorageUnit::create(fixture_unit_id(1),changed,helper_ids,{}, {},error);VJ_TEST_REQUIRE(conflict);
    units={front,shared,conflict};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error) && error.find("conflicting")!=std::string::npos);
    changed=helper; VJ_TEST_REQUIRE(changed.literals_.append("changed-data",error));
    conflict=CheckedStorageUnit::create(fixture_unit_id(1),changed,helper_ids,{}, {},error);VJ_TEST_REQUIRE(conflict);
    units={front,shared,conflict};VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error));
    auto wrong_references=references;wrong_references[0].target.symbol=2;
    conflict=CheckedStorageUnit::create(fixture_unit_id(2),caller,caller_ids,wrong_references,{},error);VJ_TEST_REQUIRE(conflict);
    units={front,shared,conflict};VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error));
    wrong_references=references;wrong_references[0].target.symbol=999;
    auto orphan=CheckedStorageUnit::create(fixture_unit_id(2),caller,caller_ids,wrong_references,{},error);VJ_TEST_REQUIRE(orphan);
    units={orphan,shared,{}};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(std::span(units).first(2),error) && error.find("unowned")!=std::string::npos);
    VJ_TEST_REQUIRE(!CheckedStorageUnit::create(fixture_unit_id(2),caller,caller_ids,{}, {},error));
    auto unused=references;unused.push_back({{application,0},{dependency,0},999,0,0,false});
    VJ_TEST_REQUIRE(!CheckedStorageUnit::create(fixture_unit_id(2),caller,caller_ids,unused,{},error));
    auto incomplete=caller;incomplete.function_names_.clear();
    VJ_TEST_REQUIRE(!CheckedProgramTablesCodec::encode(incomplete,{},error));
    auto lazy=helper;
    lazy.functions_[0].descriptor.entry_block=VJ_CPP_LAZY_FUNCTION_ENTRY;
    lazy.functions_[0].instructions.clear();lazy.functions_[0].blocks.clear();
    // A valid caller must never acquire a declaration-only target unit.
    VJ_TEST_REQUIRE(!CheckedStorageUnit::create(fixture_unit_id(1),lazy,helper_ids,{}, {},error) && error.find("lazy")!=std::string::npos);
    auto partial=helper_ids;partial[0]={application,99};
    auto fragment=CheckedStorageUnit::create(fixture_unit_id(4),helper,partial,{}, {},error);VJ_TEST_REQUIRE(fragment);
    units={front,shared,fragment};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error) && error.find("partially")!=std::string::npos);
    auto shifted=helper_ids;std::swap(shifted[0],shifted[1]);
    auto overlap=CheckedStorageUnit::create(fixture_unit_id(5),helper,shifted,{}, {},error);VJ_TEST_REQUIRE(overlap);
    units={front,shared,overlap};VJ_TEST_REQUIRE(!CheckedStorageUnit::link(units,error));
    std::array<CheckedStorageUnit::Owner,2> valid{front,shared};
    auto linked=CheckedStorageUnit::link(valid,error);VJ_TEST_REQUIRE(linked);
    return linked; // Failures did not mutate inputs.
    }();
    // Every caller-owned construction table, graph and unit handle above has
    // gone. The checked generation retains exactly two immutable snapshots.
    VJ_TEST_REQUIRE(checked->storage_unit_catalog() && checked->storage_unit_catalog()->size()==2);
    auto optimized=checked->republish_optimized(error);VJ_TEST_REQUIRE(optimized);
    VJ_TEST_REQUIRE(optimized->storage_unit_catalog()==checked->storage_unit_catalog());
    for (const auto& unit : *optimized->storage_unit_catalog()) {
        auto bytes=CheckedStorageUnitCodec::encode(*unit,{},error);VJ_TEST_REQUIRE(bytes);
        auto copy=CheckedStorageUnitCodec::decode(*bytes,{},error);
        VJ_TEST_REQUIRE(copy && copy->same_generation(*unit));
    }
    for (const auto& source : {checked,optimized}) {
        auto component=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(component);
        auto session=ComponentProductSession::create(component,32,65536,error);VJ_TEST_REQUIRE(session);
        auto result=session->execute(error);
        VJ_TEST_REQUIRE(result && result->scalar(error)->bits==102);
        auto next=session->submit(1,error);
        VJ_TEST_REQUIRE(next && next->scalar(error)->bits==103 && session->close(error));
    }
    std::cout << "complete storage units: shared globals/initializer/captures/literals, target-local signatures, "
                 "owner lifetimes and generation/reference conflicts passed\n";
}

static void artifact_requires_complete_owner_section_prefix() {
    std::string error;
    auto component = counter_program();
    auto units = CheckedStorageUnitCapture::capture(*component, {}, error); VJ_TEST_REQUIRE(units);
    CheckedProgramArtifact::Digest producer{}; producer[0] = 71;
    const auto read_word = [](const auto& bytes, std::size_t offset, unsigned width) {
        std::uint64_t value = 0;
        for (unsigned i = 0; i < width; ++i) value |= std::uint64_t(bytes[offset + i]) << (i * 8);
        return value;
    };
    const auto write_word = [](auto& bytes, std::size_t offset, std::uint64_t value, unsigned width) {
        for (unsigned i = 0; i < width; ++i) bytes[offset + i] = static_cast<std::uint8_t>(value >> (i * 8));
    };
    const auto resign = [](auto& bytes) {
        crypto_hash_sha256_state hash{}; crypto_hash_sha256_init(&hash);
        crypto_hash_sha256_update(&hash, bytes.data(), 56);
        crypto_hash_sha256_update(&hash, bytes.data() + 88, bytes.size() - 88);
        CheckedProgramArtifact::Digest digest{}; crypto_hash_sha256_final(&hash, digest.data());
        std::copy(digest.begin(), digest.end(), bytes.begin() + 56);
    };
    unsigned short_rejections = 0;
    for (bool aot : {false, true}) {
        auto artifact = CheckedProgramArtifact::encode(*component, "ownerBoundary.vj", producer, {}, error, aot);
        if (!artifact) std::cerr << "unit artifact encode: " << error << '\n';
        VJ_TEST_REQUIRE(artifact && read_word(*artifact, 4, 4) == vj::checked_artifact_format::version);
        const auto payload = 88 + read_word(*artifact, 12, 4), payload_size = read_word(*artifact, 16, 8);
        const auto catalog_size = read_word(*artifact, payload + 64, 8);
        VJ_TEST_REQUIRE(catalog_size >= 112);
        const auto catalog_at = artifact->size() - catalog_size;
        VJ_TEST_REQUIRE(read_word(*artifact, catalog_at, 4) == 0x34554356);
        const auto catalog_prefix=112+40*read_word(*artifact,catalog_at+12,4);
        VJ_TEST_REQUIRE(catalog_prefix<catalog_size);
        auto loaded = CheckedProgramArtifact::decode(*artifact, producer, {}, error);
        if (!loaded) std::cerr << "unit artifact decode: " << error << '\n';
        VJ_TEST_REQUIRE(loaded && loaded->program->storage_sources().empty() && loaded->program->storage_unit_catalog());
        const auto& restored = *loaded->program->storage_unit_catalog();
        VJ_TEST_REQUIRE(restored.size() == units->size());
        for (std::size_t i = 0; i < units->size(); ++i) VJ_TEST_REQUIRE(restored[i]->same_generation(*(*units)[i]));
        auto run = ComponentProductSession::create(loaded->component, 32, 4096, error); VJ_TEST_REQUIRE(run);
        auto output = run->execute(error);
        VJ_TEST_REQUIRE(output && output->scalar(error)->bits == 101 && run->close(error));
        // Every truncated catalog is re-framed and rehashed; rejection cannot
        // be attributed to the outer checksum alone.
        for (std::size_t length = 0; length < 112; ++length) {
            auto malformed = *artifact; malformed.resize(catalog_at + length);
            write_word(malformed, payload + 64, length, 8);
            write_word(malformed, 16, payload_size - catalog_size + length, 8); resign(malformed);
            VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(malformed, producer, {}, error)); ++short_rejections;
        }
        for (std::uint32_t version = 1; version < vj::checked_artifact_format::version; ++version) {
            auto old = *artifact; write_word(old, 4, version, 4); resign(old);
            VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(old, producer, {}, error));
        }
        for (const auto [offset, value, width] : std::array<std::array<std::uint64_t, 3>, 8>{{
                {0, 0x32554356, 4}, {0, 0x314f5356, 4}, {4, 4, 4}, {8, 0, 4}, {8, 1025, 4},
                {12, UINT32_MAX, 4}, {catalog_prefix, 0, 8}, {catalog_prefix, UINT64_MAX, 8}}}) {
            auto malformed = *artifact; write_word(malformed, catalog_at + offset, value, width); resign(malformed);
            VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(malformed, producer, {}, error));
        }
        auto duplicate = *artifact;
        duplicate.insert(duplicate.end(), artifact->begin() + catalog_at + catalog_prefix, artifact->end());
        write_word(duplicate, catalog_at + 8, 2, 4);
        write_word(duplicate, payload + 64, 2 * catalog_size - catalog_prefix, 8);
        write_word(duplicate, 16, payload_size + catalog_size - catalog_prefix, 8); resign(duplicate);
        VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(duplicate, producer, {}, error));
        auto trailing = *artifact; trailing.push_back(0);
        write_word(trailing, payload + 64, catalog_size + 1, 8); write_word(trailing, 16, payload_size + 1, 8); resign(trailing);
        VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(trailing, producer, {}, error));
        for (std::size_t reserved : {2u, 4u}) {
            auto modified = *artifact; std::size_t offset = payload + 72;
            for (std::size_t section = 0; section < reserved; ++section) offset += read_word(*artifact, payload + section * 8, 8);
            modified.insert(modified.begin() + offset, 0); write_word(modified, payload + reserved * 8, 1, 8);
            write_word(modified, 16, payload_size + 1, 8); resign(modified);
            VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(modified, producer, {}, error));
        }
        const auto table_size = read_word(*artifact, payload, 8);
        auto tables = CheckedProgramTablesCodec::decode(std::span(*artifact).subspan(payload + 72, table_size), {}, error);
        VJ_TEST_REQUIRE(tables);
        bool changed = false;
        for (auto& body : tables->functions_) for (auto& op : body.instructions)
            if (!changed && op.opcode == VJ_CPP_OPCODE_INT_CONSTANT) { ++op.immediate; changed = true; }
        VJ_TEST_REQUIRE(changed);
        auto changed_wire = CheckedProgramTablesCodec::encode(*tables, {}, error); VJ_TEST_REQUIRE(changed_wire);
        auto forged = *artifact;
        forged.erase(forged.begin() + payload + 72, forged.begin() + payload + 72 + table_size);
        forged.insert(forged.begin() + payload + 72, changed_wire->begin(), changed_wire->end());
        write_word(forged, payload, changed_wire->size(), 8);
        write_word(forged, 16, payload_size - table_size + changed_wire->size(), 8); resign(forged);
        VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(forged, producer, {}, error) &&
            error == "checked artifact execution layout differs from its complete-unit derivation");
        // Root completeness belongs to each persisted construction unit.
        auto malformed_tables = restored.front()->tables();
        malformed_tables.functions_[0].value_type_roots.clear();
        VJ_TEST_REQUIRE(!CheckedStorageUnit::create(restored.front()->identity(),malformed_tables, restored.front()->identities(),
            restored.front()->references(), {}, error) &&
            error == "complete storage unit requires dense canonical type roots");
        CheckedProgramTablesCodec::Limits tight; tight.bytes = 16;
        VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::encode(restored, false, tight, error));
        tight = {}; tight.functions = 0;
        VJ_TEST_REQUIRE(!CheckedStorageUnitCatalogCodec::decode(
            std::span(*artifact).subspan(catalog_at, catalog_size), tight, error));
    }
    VJ_TEST_REQUIRE(short_rejections == 224);
    std::cout << "complete unit artifacts: source/AOT result101, retained units, 224 short catalogs, old versions, duplicates, limits and rehashed execution forgery reject\n";
}

static void artifact_checks_optimized_unit_derivation() {
    std::string error;
    auto compiler = vj::semantic::CheckedSourceOwner::check(
        "func bump(value: int) -> int { return value + 1; } func main() -> int { return bump(100); }",
        std::filesystem::absolute("tests/optimizedUnitArtifact.vj").string(), error); VJ_TEST_REQUIRE(compiler);
    const auto* entry = symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table, "main"); VJ_TEST_REQUIRE(entry);
    auto lowered = CheckedSourceProgram::lower_admitted_graph(compiler->graph(), *entry, error); VJ_TEST_REQUIRE(lowered);
    lowered->attach_source_generation(compiler);
    auto original = std::move(*lowered).publish(error); VJ_TEST_REQUIRE(original);
    auto original_code = CheckedComponentProgram::freeze(original, 4096, error); VJ_TEST_REQUIRE(original_code);
    auto units = CheckedStorageUnitCapture::capture(*original_code, {}, error); VJ_TEST_REQUIRE(units);
    auto baseline = CheckedStorageUnit::link(*units, error); VJ_TEST_REQUIRE(baseline);
    auto optimized = baseline->republish_optimized(error); VJ_TEST_REQUIRE(optimized);
    auto before = CheckedProgramTablesCodec::encode(baseline->owned_tables(), {}, error);
    auto after = CheckedProgramTablesCodec::encode(optimized->owned_tables(), {}, error);
    VJ_TEST_REQUIRE(before && after && *before != *after);
    auto code = CheckedComponentProgram::freeze(optimized, 4096, error); VJ_TEST_REQUIRE(code);
    CheckedProgramArtifact::Digest producer{}; producer[0] = 87;
    auto bytes = CheckedProgramArtifact::encode(*code, "optimizedUnitArtifact.vj", producer, {}, error, true);
    if (!bytes) std::cerr << "optimized unit artifact: " << error << '\n';
    VJ_TEST_REQUIRE(bytes);
    auto loaded = CheckedProgramArtifact::decode(*bytes, producer, {}, error); VJ_TEST_REQUIRE(loaded);
    VJ_TEST_REQUIRE(loaded->program->storage_unit_catalog() &&
        loaded->program->storage_unit_catalog()->front()->same_generation(*units->front()));
    auto session = ComponentProductSession::create(loaded->component, 32, 4096, error); VJ_TEST_REQUIRE(session);
    auto result = session->execute(error); VJ_TEST_REQUIRE(result && result->scalar(error)->bits == 101 && session->close(error));
    // Policy is part of derivation, not permission to relabel an optimized table.
    const auto read64 = [&](std::size_t at) {
        std::uint64_t value = 0; for (unsigned i = 0; i < 8; ++i) value |= std::uint64_t((*bytes)[at + i]) << (8 * i); return value;
    };
    std::uint32_t path = 0; for (unsigned i = 0; i < 4; ++i) path |= std::uint32_t((*bytes)[12 + i]) << (8 * i);
    const auto catalog_at = bytes->size() - read64(88 + path + 64);
    VJ_TEST_REQUIRE((*bytes)[catalog_at + 4] == 3);
    auto missing_order=*bytes;missing_order[catalog_at+4]=1;
    for (unsigned i=0;i<4;++i) VJ_TEST_REQUIRE(missing_order[catalog_at+12+i]==0);
    std::fill(missing_order.begin()+catalog_at+48,missing_order.begin()+catalog_at+88,0);
    crypto_hash_sha256_state missing_state{};crypto_hash_sha256_init(&missing_state);
    crypto_hash_sha256_update(&missing_state,missing_order.data(),56);
    crypto_hash_sha256_update(&missing_state,missing_order.data()+88,missing_order.size()-88);
    CheckedProgramArtifact::Digest missing_digest{};crypto_hash_sha256_final(&missing_state,missing_digest.data());
    std::copy(missing_digest.begin(),missing_digest.end(),missing_order.begin()+56);
    VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(missing_order,producer,{},error) &&
        error=="checked artifact lacks its explicit execution order");
    (*bytes)[catalog_at + 4] = 2;
    crypto_hash_sha256_state state{}; crypto_hash_sha256_init(&state);
    crypto_hash_sha256_update(&state, bytes->data(), 56); crypto_hash_sha256_update(&state, bytes->data() + 88, bytes->size() - 88);
    CheckedProgramArtifact::Digest digest{}; crypto_hash_sha256_final(&state, digest.data());
    std::copy(digest.begin(), digest.end(), bytes->begin() + 56);
    VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(*bytes, producer, {}, error) &&
        error == "checked artifact execution layout differs from its complete-unit derivation");
    std::cout << "optimized unit artifact: checked rewrite, canonical retention, result101 and policy mismatch rejection passed\n";
}

static void artifact_authenticates_export_definitions() {
    std::string error;
    auto compiler = vj::semantic::CheckedSourceOwner::check(
        "func left() -> int { return 1; } func main() -> int { return left(); }",
        std::filesystem::absolute("tests/exportUnitArtifact.vj").string(), error); VJ_TEST_REQUIRE(compiler);
    const auto* entry = symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table, "main"); VJ_TEST_REQUIRE(entry);
    auto lowered = CheckedSourceProgram::lower_admitted_graph(compiler->graph(), *entry, error); VJ_TEST_REQUIRE(lowered);
    lowered->attach_source_generation(compiler);
    auto original = std::move(*lowered).publish(error); VJ_TEST_REQUIRE(original);
    auto original_code = CheckedComponentProgram::freeze(original, 4096, error); VJ_TEST_REQUIRE(original_code);
    auto units = CheckedStorageUnitCapture::capture(*original_code, {}, error); VJ_TEST_REQUIRE(units && units->size() == 1);
    const auto ids = units->front()->identities(); VJ_TEST_REQUIRE(ids.size() == 2);
    const std::array<CheckedFunctionExport, 1> exports{{{std::string(64, 'a'), "chosen", 0, ids[0]}}};
    auto exported = CheckedStorageUnit::create(units->front()->identity(),units->front()->tables(), ids, units->front()->references(), {}, error,
        std::vector<CheckedFunctionExport>(exports.begin(), exports.end())); VJ_TEST_REQUIRE(exported);
    const std::array<CheckedStorageUnit::Owner, 1> exported_owner{{exported}};
    auto exported_program = CheckedStorageUnit::link(exported_owner, error); VJ_TEST_REQUIRE(exported_program);
    auto exported_component = CheckedComponentProgram::freeze(exported_program, 4096, error); VJ_TEST_REQUIRE(exported_component);
    ComponentCandidateMemory export_projection_memory(1U << 20);
    auto projected_exports = CheckedStorageUnitCapture::capture(*exported_component, {}, error, false, {},
        std::numeric_limits<std::size_t>::max(), &export_projection_memory);
    VJ_TEST_REQUIRE(projected_exports && projected_exports->size() == 1 &&
        projected_exports->front()->same_generation(*exported) &&
        export_projection_memory.peak_reserved_bytes() > 0 && export_projection_memory.reserved_bytes() == 0);
    auto candidate_memory=std::make_shared<ComponentCandidateMemory>(1U<<20);
    auto candidate=CheckedStorageUnit::create_candidate(exported->identity(),exported->tables(),
        std::vector<CheckedFunctionId>(ids.begin(),ids.end()),
        std::vector<CheckedFunctionRelocation>(exported->references().begin(),exported->references().end()),
        {},error,candidate_memory,std::vector<CheckedFunctionExport>(exported->exports().begin(),exported->exports().end()));
    VJ_TEST_REQUIRE(candidate && candidate->same_generation(*exported) &&
        candidate->candidate_metadata_uses_resource(candidate_memory.get()) && candidate_memory->reserved_bytes()>0);
    auto candidate_wire=CheckedStorageUnitCodec::encode(*candidate,{},error);
    VJ_TEST_REQUIRE(candidate_wire && *candidate_wire==*CheckedStorageUnitCodec::encode(*exported,{},error));
    auto exhausted_memory=std::make_shared<ComponentCandidateMemory>(0);
    bool candidate_rejected=false;
    try {
        (void)CheckedStorageUnit::create_candidate(exported->identity(),exported->tables(),
            std::vector<CheckedFunctionId>(ids.begin(),ids.end()),
            std::vector<CheckedFunctionRelocation>(exported->references().begin(),exported->references().end()),
            {},error,exhausted_memory,std::vector<CheckedFunctionExport>(exported->exports().begin(),exported->exports().end()));
    } catch(const ComponentCandidateMemory::LimitExceeded&) { candidate_rejected=true; }
    VJ_TEST_REQUIRE(candidate_rejected && exhausted_memory->reserved_bytes()==0 &&
        exported->same_generation(*candidate));
    (*units)[0] = exported;
    auto wire = CheckedStorageUnitCodec::encode(*exported, {}, error); VJ_TEST_REQUIRE(wire);
    auto restored = CheckedStorageUnitCodec::decode(*wire, {}, error);
    VJ_TEST_REQUIRE(restored && restored->same_generation(*exported) && restored->exports().size() == 1);
    std::vector<CheckedFunctionExport> altered_exports(exported->exports().begin(),exported->exports().end());
    altered_exports[0].target = ids[1];
    auto altered = CheckedStorageUnit::create(exported->identity(),exported->tables(), ids, exported->references(), {}, error, altered_exports);
    VJ_TEST_REQUIRE(altered && !altered->same_generation(*exported));
    const std::array<CheckedStorageUnit::Owner, 2> conflicting{{exported, altered}};
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(conflicting, error) && error.find("conflicting") != std::string::npos);
    CheckedProgramTablesCodec::Limits tight; tight.string_bytes = 69;
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::encode(*exported, tight, error));
    VJ_TEST_REQUIRE(!CheckedStorageUnitCodec::decode(*wire, tight, error));
    auto source = CheckedStorageUnit::link(*units, error); VJ_TEST_REQUIRE(source);
    auto code = CheckedComponentProgram::freeze(source, 4096, error); VJ_TEST_REQUIRE(code);
    CheckedProgramArtifact::Digest producer{}; producer[0] = 89;
    auto bytes = CheckedProgramArtifact::encode(*code, "exportUnitArtifact.vj", producer, {}, error); VJ_TEST_REQUIRE(bytes);
    VJ_TEST_REQUIRE(CheckedProgramArtifact::decode(*bytes, producer, {}, error));
    const auto read = [&](std::size_t at, unsigned width) {
        std::uint64_t value = 0; for (unsigned i = 0; i < width; ++i) value |= std::uint64_t((*bytes)[at + i]) << (8 * i); return value;
    };
    const auto payload = 88 + read(12, 4);
    std::size_t linked_end = payload + 72;
    for (unsigned section = 0; section <= 7; ++section) linked_end += read(payload + section * 8, 8);
    // The final field of the one export row is its target symbol. Both targets
    // have the same callable shape, so structural membership is insufficient.
    for (unsigned i = 0; i < 8; ++i) (*bytes)[linked_end - 8 + i] = static_cast<std::uint8_t>(ids[1].symbol >> (8 * i));
    crypto_hash_sha256_state hash{}; crypto_hash_sha256_init(&hash);
    crypto_hash_sha256_update(&hash, bytes->data(), 56); crypto_hash_sha256_update(&hash, bytes->data() + 88, bytes->size() - 88);
    CheckedProgramArtifact::Digest digest{}; crypto_hash_sha256_final(&hash, digest.data());
    std::copy(digest.begin(), digest.end(), bytes->begin() + 56);
    VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(*bytes, producer, {}, error));
    std::cout << "construction exports: same-signature rehashed target substitution rejects\n";
}

static void artifact_primary_and_shared_data_come_from_construction() {
    std::string error;
    auto original = counter_program();
    auto units = CheckedStorageUnitCapture::capture(*original, {}, error); VJ_TEST_REQUIRE(units && units->size() == 1);
    VJ_TEST_REQUIRE(units->front()->identities().size() == 5 && units->front()->references().empty());
    const auto functions_per_owner = static_cast<std::uint32_t>(units->front()->identities().size());
    auto other = units->front()->identities()[0].package; other.digest[0] ^= 0x80;
    std::vector<CheckedFunctionId> second_ids(units->front()->identities().begin(),
        units->front()->identities().end());
    for (auto& id : second_ids) id.package = other;
    auto other_tables = units->front()->tables();
    for (auto& binding : other_tables.global_bindings_) binding.id.package = other;
    auto second = CheckedStorageUnit::create(fixture_unit_id(6),other_tables, std::move(second_ids), {}, {}, error); VJ_TEST_REQUIRE(second);
    units->push_back(second);
    auto source = CheckedStorageUnit::link(*units, error); VJ_TEST_REQUIRE(source);
    auto code = CheckedComponentProgram::freeze(source, 4096, error); VJ_TEST_REQUIRE(code);
    CheckedProgramArtifact::Digest producer{}; producer[0] = 91;
    auto bytes = CheckedProgramArtifact::encode(*code, "primaryUnitArtifact.vj", producer, {}, error); VJ_TEST_REQUIRE(bytes);
    auto loaded = CheckedProgramArtifact::decode(*bytes, producer, {}, error); VJ_TEST_REQUIRE(loaded);
    const auto& restored = *loaded->program->storage_unit_catalog(); VJ_TEST_REQUIRE(restored.size() == 2);
    std::vector<CheckedStorageUnit::Owner> repeated = restored;
    repeated.insert(repeated.end(), restored.begin(), restored.end());
    auto shared = CheckedStorageUnit::link(repeated, error); VJ_TEST_REQUIRE(shared && shared->storage_unit_catalog()->size() == 2);
    VJ_TEST_REQUIRE(shared->owned_tables().globals_.size() == 4 && shared->owned_tables().initializers_.size() == 2);
    auto shared_code = CheckedComponentProgram::freeze(shared, 4096, error); VJ_TEST_REQUIRE(shared_code);
    auto session = ComponentProductSession::create(shared_code, 32, 4096, error); VJ_TEST_REQUIRE(session);
    auto first = session->execute(error); VJ_TEST_REQUIRE(first && first->scalar(error)->bits == 101);
    auto next = session->submit(0, error); VJ_TEST_REQUIRE(next && next->scalar(error)->bits == 102);
    auto independent = session->submit(functions_per_owner, error);
    VJ_TEST_REQUIRE(independent && independent->scalar(error)->bits == 101);
    auto retained = session->submit(0, error); VJ_TEST_REQUIRE(retained && retained->scalar(error)->bits == 103 && session->close(error));
    // The owning linker rejects a primary that does not own the entry.
    VJ_TEST_REQUIRE(!CheckedStorageUnit::link(restored, error, other) &&
        error == "linked storage entry requires an explicit matching primary package");
    // Build a structurally valid metadata projection naming the other package,
    // preserving all logical body IDs while swapping package-table indices.
    auto projection = CheckedLinkedProgramCodec::encode_local(*code, *source->linked_metadata()->primary_package(), error);
    VJ_TEST_REQUIRE(projection && projection->size() >= 248);
    const auto read_projection = [&](std::size_t at) {
        std::uint32_t value = 0; for (unsigned i = 0; i < 4; ++i) value |= std::uint32_t((*projection)[at + i]) << (8 * i); return value;
    };
    VJ_TEST_REQUIRE(read_projection(40) == 2 && read_projection(116) == 10 && read_projection(240) == 0 && read_projection(244) == 0);
    std::copy(other.digest.begin(), other.digest.end(), projection->begin() + 8);
    std::swap_ranges(projection->begin() + 48, projection->begin() + 80, projection->begin() + 80);
    for (unsigned i = 0; i < 10; ++i) {
        const auto at = 120 + i * 12; const auto package = read_projection(at); VJ_TEST_REQUIRE(package < 2);
        for (unsigned byte = 0; byte < 4; ++byte) (*projection)[at + byte] = static_cast<std::uint8_t>((1 - package) >> (8 * byte));
    }
    VJ_TEST_REQUIRE(CheckedLinkedProgramCodec::decode(*projection, error));
    const auto read = [&](std::size_t at, unsigned width) {
        std::uint64_t value = 0; for (unsigned i = 0; i < width; ++i) value |= std::uint64_t((*bytes)[at + i]) << (8 * i); return value;
    };
    const auto write = [&](std::size_t at, std::uint64_t value, unsigned width) {
        for (unsigned i = 0; i < width; ++i) (*bytes)[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
    };
    const auto payload = 88 + read(12, 4), payload_size = read(16, 8), old_size = read(payload + 56, 8);
    std::size_t linked_at = payload + 72;
    for (unsigned section = 0; section < 7; ++section) linked_at += read(payload + section * 8, 8);
    bytes->erase(bytes->begin() + linked_at, bytes->begin() + linked_at + old_size);
    bytes->insert(bytes->begin() + linked_at, projection->begin(), projection->end());
    write(payload + 56, projection->size(), 8); write(16, payload_size - old_size + projection->size(), 8);
    crypto_hash_sha256_state hash{}; crypto_hash_sha256_init(&hash);
    crypto_hash_sha256_update(&hash, bytes->data(), 56); crypto_hash_sha256_update(&hash, bytes->data() + 88, bytes->size() - 88);
    CheckedProgramArtifact::Digest digest{}; crypto_hash_sha256_final(&hash, digest.data());
    std::copy(digest.begin(), digest.end(), bytes->begin() + 56);
    VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(*bytes, producer, {}, error) &&
        error == "checked artifact execution layout differs from its complete-unit derivation");
    std::cout << "construction primary: valid alternate projection rejects; four restored candidates select two owners/four globals/two initializers, states101/102/101/103 passed\n";
}

static void early_baseline_retirement_drains_inflight_publication() {
    PausedTierCompilation gate;
    std::string error;
    auto tiers = ComponentExecutionTiers::create(counter_program(), {}, error,
        &PausedTierCompilation::observe, &gate);
    VJ_TEST_REQUIRE(tiers);
    {
        std::lock_guard lock(background_allocation_pause.mutex);
        background_allocation_pause.entered = false;
        background_allocation_pause.released = false;
    }
    background_allocation_pause.armed.store(true);
    tiers->request_baseline_after_admission();
    {
        std::unique_lock lock(background_allocation_pause.mutex);
        VJ_TEST_REQUIRE(background_allocation_pause.changed.wait_for(lock, std::chrono::seconds(5),
            [&] { return background_allocation_pause.entered; }));
    }
    VJ_TEST_REQUIRE(!tiers->native_baseline_dispatch());
    tiers->retire();
    std::promise<void> started;
    auto starting = started.get_future();
    auto destruction = std::async(std::launch::async,
        [owner = std::move(tiers), signal = std::move(started)]() mutable {
            signal.set_value();
            owner.reset();
        });
    starting.wait();
    const bool draining = destruction.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout;
    {
        std::lock_guard lock(background_allocation_pause.mutex);
        background_allocation_pause.released = true;
        background_allocation_pause.changed.notify_all();
    }
    VJ_TEST_REQUIRE(destruction.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    destruction.get();
    VJ_TEST_REQUIRE(draining && !gate.baseline_published);
}
static void tier_admission_does_not_wait_for_compilation() {
    PausedTierCompilation gate;
    std::string error;
    auto program = counter_program();
    auto tiers = ComponentExecutionTiers::create(program, {}, error,
        &PausedTierCompilation::observe, &gate);
    VJ_TEST_REQUIRE(tiers);
    (void)tiers->schedule_jit(0);
    bool entered = false;
    {
        std::unique_lock lock(gate.mutex);
        entered = gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.entered; });
    }
    if (!entered) gate.release();
    VJ_TEST_REQUIRE(entered);
    auto admitted = std::async(std::launch::async, [tiers] { return tiers->schedule_jit(4); });
    const bool nonblocking = admitted.wait_for(std::chrono::seconds(1)) == std::future_status::ready;
    if (nonblocking) {
        // The single compiler slot is occupied, but the native catalog was
        // already admitted before optimizing emission. A second promotion
        // attempt must return without waiting for the compiler reservation.
        VJ_TEST_REQUIRE(tiers->schedule_native_baseline());
    }
    gate.release();
    const bool second_admitted = admitted.get();
    VJ_TEST_REQUIRE(!second_admitted);
    {
        std::unique_lock lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.published >= 1 && gate.released_jobs >= 1; }));
    }
    (void)tiers->schedule_native_baseline();
    {
        std::unique_lock lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.baseline_published; }));
    }
    const auto pinned = tiers->native_baseline();
    VJ_TEST_REQUIRE(pinned && pinned->program().get() == program.get());
    tiers->retire();
    VJ_TEST_REQUIRE(!tiers->native_baseline_dispatch() && tiers->native_baseline() == pinned);
    VJ_TEST_REQUIRE(pinned->program().get() == program.get());
    VJ_TEST_REQUIRE(nonblocking);
}
static void tier_destruction_drains_retired_compilation() {
    PausedTierCompilation gate;
    std::string error;
    auto tiers = ComponentExecutionTiers::create(counter_program(), {}, error,
        &PausedTierCompilation::observe, &gate);
    VJ_TEST_REQUIRE(tiers);
    (void)tiers->schedule_jit(0);
    {
        std::unique_lock lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.entered; }));
    }
    tiers->retire();
    VJ_TEST_REQUIRE(!tiers->jit_for(0) && !tiers->schedule_jit(4));
    VJ_TEST_REQUIRE(!tiers->schedule_native_baseline());
    std::promise<void> started;
    auto starting = started.get_future();
    auto destruction = std::async(std::launch::async,
        [owner = std::move(tiers), signal = std::move(started)]() mutable {
            signal.set_value();
            owner.reset();
        });
    starting.wait();
    const bool draining = destruction.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout;
    gate.release();
    VJ_TEST_REQUIRE(destruction.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    destruction.get();
    VJ_TEST_REQUIRE(draining && gate.published == 0);
}
static void baseline_submission_allocation_failure_is_retryable() {
    PausedTierCompilation gate;
    std::string error;
    auto tiers = ComponentExecutionTiers::create(counter_program(), {}, error,
        &PausedTierCompilation::observe, &gate);
    VJ_TEST_REQUIRE(tiers);
    fail_after = 0;
    VJ_TEST_REQUIRE(!tiers->schedule_native_baseline());
    fail_after = -1;
    gate.release();
    (void)tiers->schedule_native_baseline();
    std::unique_lock lock(gate.mutex);
    VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.baseline_published; }));
}
static void tier_destruction_drains_retrying_baseline() {
    for (unsigned round = 0; round < 64; ++round) {
        PausedTierCompilation gate;
        gate.release();
        std::string error;
        auto tiers = ComponentExecutionTiers::create(counter_program(), {}, error, &PausedTierCompilation::observe, &gate);
        VJ_TEST_REQUIRE(tiers);
        fail_background_allocation.store(true);
        VJ_TEST_REQUIRE(!tiers->schedule_native_baseline());
        {
            std::unique_lock lock(gate.mutex);
            VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.released_jobs == 1; }));
        }
        VJ_TEST_REQUIRE(!fail_background_allocation.load());
        (void)tiers->schedule_jit(4);
        tiers.reset();
        std::lock_guard lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.released_jobs == 2);
    }
}
static void pending_baseline_does_not_consume_hot_tier_attempt() {
    for (bool trace : {false, true}) {
        PausedTierCompilation gate;
        gate.release();
        std::string error;
        auto program = counter_program();
        auto tiers = ComponentExecutionTiers::create(program, {}, error, &PausedTierCompilation::observe, &gate);
        VJ_TEST_REQUIRE(tiers);
        tiers->enable_native_promotion();
        {
            std::lock_guard lock(background_allocation_pause.mutex);
            background_allocation_pause.entered = false;
            background_allocation_pause.released = false;
        }
        background_allocation_pause.armed.store(true);
        VJ_TEST_REQUIRE(!tiers->schedule_native_baseline());
        {
            std::unique_lock lock(background_allocation_pause.mutex);
            VJ_TEST_REQUIRE(background_allocation_pause.changed.wait_for(lock, std::chrono::seconds(5), [&] { return background_allocation_pause.entered; }));
        }
        const auto schedule = [&] { return trace ? tiers->schedule_trace(4) : tiers->schedule_jit(4); };
        const auto published = [&] { return trace ? static_cast<bool>(tiers->trace_for(4)) : static_cast<bool>(tiers->jit_for(4)); };
        VJ_TEST_REQUIRE(!schedule());
        VJ_TEST_REQUIRE(!published());
        // The compiler queue has one slot. A pending baseline therefore
        // blocks the optional hot tier without launching a second compiler;
        // release the baseline first, then retry the hot tier explicitly.
        {
            std::lock_guard lock(background_allocation_pause.mutex);
            background_allocation_pause.released = true;
            background_allocation_pause.changed.notify_all();
        }
        {
            std::unique_lock lock(gate.mutex);
            VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.released_jobs >= 1; }));
        }
        fail_background_allocation.store(false);
        const auto baseline = tiers->native_baseline();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (!published() && std::chrono::steady_clock::now() < deadline) {
            // A queued trace must be drained by the tier owner when the
            // baseline worker releases its sole compiler slot; it must not
            // require another user invocation to rediscover the threshold.
            if (!trace) (void)schedule();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        VJ_TEST_REQUIRE(published() && tiers->native_baseline() == baseline && tiers->program() == program);
        {
            std::unique_lock lock(gate.mutex);
            VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.released_jobs >= 2; }));
        }
    }
}
static void background_tier_allocation_failure_is_retryable() {
    for (unsigned mode : {0u, 1u, 2u}) {
        PausedTierCompilation gate;
        gate.release();
        std::string error;
        auto program = counter_program();
        auto tiers = ComponentExecutionTiers::create(program, {}, error, &PausedTierCompilation::observe, &gate);
        VJ_TEST_REQUIRE(tiers);
        if (mode) VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
        const auto baseline = tiers->native_baseline();
        const auto schedule = [&] {
            if (!mode) return tiers->schedule_native_baseline();
            if (mode == 1) return tiers->schedule_jit(4);
            return tiers->schedule_trace(4);
        };
        const auto published = [&] {
            if (!mode) return static_cast<bool>(tiers->native_baseline());
            if (mode == 1) return static_cast<bool>(tiers->jit_for(4));
            return static_cast<bool>(tiers->trace_for(4));
        };
        fail_background_allocation.store(true);
        VJ_TEST_REQUIRE(!schedule());
        {
            std::unique_lock lock(gate.mutex);
            VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.released_jobs == 1; }));
        }
        VJ_TEST_REQUIRE(!fail_background_allocation.load() && !published());
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (!published() && std::chrono::steady_clock::now() < deadline) {
            (void)schedule();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        VJ_TEST_REQUIRE(published());
        if (baseline) VJ_TEST_REQUIRE(tiers->native_baseline() == baseline);
        VJ_TEST_REQUIRE(tiers->program() == program);
        {
            std::unique_lock lock(gate.mutex);
            VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.released_jobs == 2; }));
        }
        tiers->retire();
        VJ_TEST_REQUIRE(!schedule());
    }
    for (bool trace : {false, true}) {
        PausedTierCompilation gate;
        gate.release();
        std::string error;
        auto tiers = ComponentExecutionTiers::create(counter_program(), {}, error, &PausedTierCompilation::observe, &gate);
        VJ_TEST_REQUIRE(tiers && await_test_baseline(tiers,error));
        const auto schedule = [&] { return trace ? tiers->schedule_trace(3) : tiers->schedule_jit(3); };
        VJ_TEST_REQUIRE(!schedule());
        {
            std::unique_lock lock(gate.mutex);
            VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.released_jobs == 1; }));
        }
        // JIT publication may complete as soon as the paused compiler is
        // released.  A subsequent schedule call is then an idempotent
        // "already published" result rather than a duplicate submission;
        // trace admission has the same existing/rejected distinction.
        for (unsigned i = 0; i < 32; ++i) { (void)schedule(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
        std::lock_guard lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.released_jobs == 1);
    }
}
static void lazy_plan_allocation_failure_is_retryable() {
    unsigned failed = 0;
    bool completed = false;
    for (int budget = 0; budget < 256; ++budget) {
        auto program = counter_program();
        std::string error;
        VJ_TEST_REQUIRE(!program->functions()[4].executable);
        fail_after = budget;
        bool oom = false;
        bool first = false;
        try { first = program->ensure_function_plan(4, error); }
        catch (const std::bad_alloc&) { oom = true; }
        fail_after = -1;
        if (!oom) { VJ_TEST_REQUIRE(first && error.empty()); completed = true; break; }
        ++failed;
        VJ_TEST_REQUIRE(!program->functions()[4].executable);
        std::array<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>, 4> plans;
        std::array<std::thread, 4> readers;
        for (std::size_t i = 0; i < readers.size(); ++i)
            readers[i] = std::thread([&, i] {
                std::string detail;
                plans[i] = program->function_plan(4, detail);
                VJ_TEST_REQUIRE(plans[i] && detail.empty());
            });
        for (auto& reader : readers) reader.join();
        for (const auto& plan : plans) VJ_TEST_REQUIRE(plan == plans[0]);
        VJ_TEST_REQUIRE(plans[0]->native_instructions.size() == 2);
        VJ_TEST_REQUIRE(plans[0]->shared_locals.size() == 1 && !plans[0]->shared_locals[0]);
    }
    VJ_TEST_REQUIRE(completed && failed > 1);
    std::cout << "lazy plan allocation sweep: " << failed << " failing points recovered\n";
    unsigned aot_failures = 0;
    bool aot_completed = false;
    for (int budget = 0; budget < 512; ++budget) {
        auto program = counter_program();
        std::string error;
        auto tiers = ComponentExecutionTiers::create(program, {}, error, nullptr, nullptr, true);
        VJ_TEST_REQUIRE(tiers && await_test_baseline(tiers,error));
        const auto baseline = tiers->native_baseline();
        fail_after = budget;
        const bool first = tiers->prepare_native_optimized(error);
        fail_after = -1;
        if (first) { aot_completed = true; break; }
        ++aot_failures;
        VJ_TEST_REQUIRE(!error.empty() && !tiers->native_optimized());
        VJ_TEST_REQUIRE(tiers->prepare_native_optimized(error) && error.empty());
        VJ_TEST_REQUIRE(tiers->native_optimized() == baseline && tiers->native_baseline() == baseline);
        VJ_TEST_REQUIRE(tiers->program() == program);
    }
    VJ_TEST_REQUIRE(aot_completed && aot_failures > 1);
    std::cout << "AOT allocation sweep: " << aot_failures << " failing points recovered\n";
    unsigned shared_failures = 0;
    bool shared_completed = false;
    for (int budget = 0; budget < 64; ++budget) {
        auto program = test::component_environment_program();
        std::string error;
        std::vector<std::uint8_t> shared;
        fail_after = budget;
        bool oom = false;
        bool first = false;
        try { first = program->ensure_shared_locals(1, shared, error); }
        catch (const std::bad_alloc&) { oom = true; }
        fail_after = -1;
        if (!oom) { VJ_TEST_REQUIRE(first && error.empty()); shared_completed = true; }
        else {
            ++shared_failures;
            VJ_TEST_REQUIRE(program->ensure_shared_locals(1, shared, error));
        }
        VJ_TEST_REQUIRE(error.empty() && shared.size() == 1 && shared[0]);
        if (shared_completed) break;
    }
    VJ_TEST_REQUIRE(shared_completed && shared_failures > 0);
    std::cout << "shared-cell bitmap allocation sweep: " << shared_failures << " failing points recovered\n";
}
static void catalog_and_native_emitter_allocation_failure_is_retryable() {
    for (unsigned mode : {0u, 1u, 2u}) {
        const bool aot = mode != 0;
        std::string error;
        auto program = counter_program();
        auto tiers = ComponentExecutionTiers::create(program, {}, error, nullptr, nullptr, aot);
        VJ_TEST_REQUIRE(tiers);
        if (mode == 2) {
            // Isolate native emission from lazy checked-plan publication.
            VJ_TEST_REQUIRE(program->ensure_all_function_plans(error));
            VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
        }
        fail_after = 0;
        const bool first = aot ? tiers->prepare_native_optimized(error)
                               : tiers->prepare_native_baseline(error);
        fail_after = -1;
        VJ_TEST_REQUIRE(!first && !error.empty());
        VJ_TEST_REQUIRE(static_cast<bool>(tiers->native_baseline()) == (mode == 2));
        VJ_TEST_REQUIRE(!tiers->native_optimized());
        const bool recovered = aot ? tiers->prepare_native_optimized(error)
                                   : tiers->prepare_native_baseline(error);
        VJ_TEST_REQUIRE(recovered && error.empty());
        VJ_TEST_REQUIRE(tiers->native_baseline()->program() == program);
        if (aot) VJ_TEST_REQUIRE(tiers->native_optimized() == tiers->native_baseline());
        tiers->retire();
        VJ_TEST_REQUIRE(!tiers->prepare_native_baseline(error) && !error.empty());
    }
}
static void retired_aot_preparation_cannot_publish() {
    PausedTierCompilation gate;
    std::string error;
    auto tiers = ComponentExecutionTiers::create(counter_program(), {}, error,
        &PausedTierCompilation::observe, &gate, true);
    VJ_TEST_REQUIRE(tiers);
    auto compiling = std::async(std::launch::async, [tiers] {
        std::string message;
        const bool ready = tiers->prepare_native_optimized(message);
        return std::pair{ready, message};
    });
    {
        std::unique_lock lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.changed.wait_for(lock, std::chrono::seconds(5), [&] { return gate.entered; }));
    }
    tiers->retire();
    gate.release();
    const auto result = compiling.get();
    VJ_TEST_REQUIRE(!result.first && result.second == "optimized owner was retired during compilation");
    VJ_TEST_REQUIRE(!tiers->native_optimized() && !tiers->has(ComponentExecutionTiers::Kind::NativeOptimized));
}
static void published_native_execution_does_not_wait_for_other_compilation() {
    PausedTierCompilation gate;
    std::string error;
    auto program = counter_program();
    auto tiers = ComponentExecutionTiers::create(program, {}, error,
        &PausedTierCompilation::observe, &gate);
    VJ_TEST_REQUIRE(tiers && await_test_baseline(tiers,error));
    const auto code = tiers->native_baseline();
    VJ_TEST_REQUIRE(code && code->removed_scalar_loads(4)==0);
    VJ_TEST_REQUIRE(program->ensure_function_plan(4,error));
    const auto& layout = *program->functions()[4].executable->frame;
    std::vector<std::uint64_t> words(layout.ranges().words), staging(words.size());
    std::vector<std::uint8_t> flags(layout.storage().values), destinations(flags.size());
    words[0] = 42;
    flags[0] = 1;
    const auto reject_reference = +[](void*, std::uint32_t, std::uint64_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
    const auto reject_transfer = +[](void*, const ComponentTransfer*, std::uint64_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
    const auto reject_operation = +[](void*, const ComponentOperationPlan*) noexcept { return ComponentNativeHelperStatus::Handoff; };
    const auto reject_batch = +[](void*, const ComponentOperationPlan*, std::uint64_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
    ComponentNativeFrame frame{.words = words.data(), .initialized = flags.data(),
        .staging = staging.data(), .destinations = destinations.data(),
        .word_count = words.size(), .value_count = layout.storage().values,
        .helper_context = &error, .publish_reference = reject_reference,
        .parallel_transfer = reject_transfer, .synchronous_operation = reject_operation,
        .synchronous_operation_batch = reject_batch};
    ComponentNativeCursor cursor{};
    ComponentNativeControl control{32};
    VJ_TEST_REQUIRE(run_test_native(code,4,frame,cursor,control,error));
    VJ_TEST_REQUIRE(control.exit==ComponentNativeExit::Return && flags[2] &&
        words[layout.ranges().values[2].offset]==42);
    std::fill(words.begin(),words.end(),0);std::fill(flags.begin(),flags.end(),0);
    words[layout.ranges().values[0].offset]=42;flags[0]=1;cursor={};control=ComponentNativeControl{32};
    VJ_TEST_REQUIRE(tiers->prepare_jit(4,error));
    VJ_TEST_REQUIRE(tiers->jit_for(4)==code && code->removed_scalar_loads(4)>0);
    (void)tiers->schedule_jit(0);
    {
        std::unique_lock lock(gate.mutex);
        VJ_TEST_REQUIRE(gate.changed.wait_for(lock,std::chrono::seconds(5),[&]{return gate.entered;}));
    }
    auto execution = std::async(std::launch::async, [&] { return run_test_native(code,4, frame, cursor, control, error); });
    const bool nonblocking = execution.wait_for(std::chrono::seconds(1)) == std::future_status::ready;
    gate.release();
    VJ_TEST_REQUIRE(execution.get() && control.exit == ComponentNativeExit::Return && flags[2] && words[layout.ranges().values[2].offset] == 42);
    VJ_TEST_REQUIRE(nonblocking);
    // Force a resume between producer and optimized use. The entry must
    // reconstruct x9 from its committed slot, not a previous native register.
    std::fill(words.begin(),words.end(),0);std::fill(flags.begin(),flags.end(),0);
    words[layout.ranges().values[0].offset]=42;flags[0]=1;
    cursor={};
    unsigned turns=0;
    do {
        control=ComponentNativeControl{1};
        VJ_TEST_REQUIRE(run_test_native(code,4,frame,cursor,control,error));
        VJ_TEST_REQUIRE(control.exit==ComponentNativeExit::Yield || control.exit==ComponentNativeExit::Return);
        VJ_TEST_REQUIRE(++turns<=4);
    } while(control.exit!=ComponentNativeExit::Return);
    VJ_TEST_REQUIRE(flags[2] && words[layout.ranges().values[2].offset]==42 && turns>=1 && turns<=3);
    VJ_TEST_REQUIRE(tiers->prepare_jit(2,error));
    VJ_TEST_REQUIRE(tiers->jit_for(2)==code && code->removed_scalar_loads(2)>0);
    VJ_TEST_REQUIRE(!tiers->prepare_jit(3,error));
    VJ_TEST_REQUIRE(error=="optimizing version has no profitable scalar reuse" && !tiers->jit_for(3));
    VJ_TEST_REQUIRE(!tiers->prepare_trace(3,error) && !tiers->trace_for(3));
    VJ_TEST_REQUIRE(tiers->prepare_trace(4,error));
    VJ_TEST_REQUIRE(tiers->trace_for(4)->program().get()==program.get());
    const auto trace_tier=ComponentNativeEntryTier::Trace;
    VJ_TEST_REQUIRE(tiers->native_baseline()==code);
    std::uint64_t completed_trace=0;
    frame.helper_context=&completed_trace;
    frame.trace_completed=+[](void* raw,std::uint64_t count) noexcept {
        *static_cast<std::uint64_t*>(raw)+=count;
    };
    auto reset_input=[&] {
        std::fill(words.begin(),words.end(),0);std::fill(flags.begin(),flags.end(),0);
        words[layout.ranges().values[0].offset]=42;flags[0]=1;cursor={};
    };
    reset_input();control=ComponentNativeControl{32};
    VJ_TEST_REQUIRE(run_test_native(code,4,frame,cursor,control,error,trace_tier));
    VJ_TEST_REQUIRE(control.exit==ComponentNativeExit::Return && flags[2] &&
        words[layout.ranges().values[2].offset]==42);
    reset_input();control=ComponentNativeControl{1};
    VJ_TEST_REQUIRE(run_test_native(code,4,frame,cursor,control,error,trace_tier));
    VJ_TEST_REQUIRE(control.exit==ComponentNativeExit::Handoff && control.remaining==1 &&
        control.reserved==static_cast<std::uint32_t>(ComponentNativeHandoffReason::Budget) &&
        cursor.instruction==0 && !flags[1]);
    // A middle entry proves its remaining suffix and reports only that suffix.
    flags[1]=1;words[layout.ranges().values[1].offset]=0;
    cursor.instruction=1;cursor.entered=1;control=ComponentNativeControl{2};
    VJ_TEST_REQUIRE(run_test_native(code,4,frame,cursor,control,error,trace_tier));
    VJ_TEST_REQUIRE(control.exit==ComponentNativeExit::Return && flags[2] &&
        words[layout.ranges().values[2].offset]==42);
    VJ_TEST_REQUIRE(tiers->prepare_jit(4,error) && tiers->trace_for(4));
    tiers->retire();
    VJ_TEST_REQUIRE(!tiers->jit_for(4));
    control=ComponentNativeControl{1};
    VJ_TEST_REQUIRE(run_test_native(code,4,frame,cursor,control,error,trace_tier));
    VJ_TEST_REQUIRE(control.exit==ComponentNativeExit::Return);
}
static void trace_local_shapes_follow_admitted_frame() {
    for (bool integer_first : {true, false}) for (bool reference : {false, true}) {
        std::string error;
        const auto integer_index = integer_first ? 0u : 1u;
        const auto string_index = integer_first ? 1u : 0u;
        const auto selected = reference ? string_index : integer_index;
        auto graph = CheckedTypeGraph::admit_owned({
            fixture::node(integer_first ? IR_TYPE_I64 : IR_TYPE_STRING),
            fixture::node(integer_first ? IR_TYPE_STRING : IR_TYPE_I64),
            fixture::node(IR_TYPE_FUNCTION, {selected, selected})}, {2}, error);
        VJ_TEST_REQUIRE(graph);
        const auto word = *graph->identity(selected);
        const auto scalar = reference ? VJ_CPP_SCALAR_STRING : VJ_CPP_SCALAR_INT;
        CheckedProgramTables tables; tables.checked_types_ = *graph;
        tables.function_signatures_ = {*graph->identity(2)};
        tables.function_results_ = {word}; tables.function_names_ = {"localIdentity"};
        tables.functions_.resize(1);
        auto& body = tables.functions_[0];
        body.descriptor.value_count = 3; body.descriptor.local_count = 1;
        body.descriptor.result_type = scalar;
        body.parameters = {{0, static_cast<std::uint32_t>(scalar), 0}};
        body.value_type_roots = {word, word, word}; body.local_type_roots = {word};
        body.instructions = {
            {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL, .result=1, .result_type=static_cast<std::uint32_t>(scalar)},
            {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL, .result=2, .result_type=static_cast<std::uint32_t>(scalar)}};
        body.blocks = {{.instruction_count=2, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=2, .result_type=static_cast<std::uint32_t>(scalar)}}};
        auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
        VJ_TEST_REQUIRE(source);
        auto program = CheckedComponentProgram::freeze(source, 4096, error);
        VJ_TEST_REQUIRE(program);
        ComponentTracePlan::BuildStatus status;
        auto trace = ComponentTracePlan::build(program, 0, error, &status);
        if (reference) {
            VJ_TEST_REQUIRE(!trace && status == ComponentTracePlan::BuildStatus::NoRegion);
        } else {
            VJ_TEST_REQUIRE(trace && trace->instruction_count() == 2 &&
                trace->regions().size() == 1 && trace->total_instruction_count() == 2 && error.empty());
        }
    }
    std::cout << "trace frame shape authority: integer admission and reference rejection in both layout orders passed\n";
}
static void trace_single_safe_operation_is_admitted() {
    std::string error;
    const auto program = counter_program();
    ComponentTracePlan::BuildStatus status = ComponentTracePlan::BuildStatus::Unavailable;
    const auto trace = ComponentTracePlan::build(program, 1, error, &status);
    VJ_TEST_REQUIRE(trace && status == ComponentTracePlan::BuildStatus::Ready &&
        trace->instruction_count() == 1 && trace->total_instruction_count() == 1 &&
        trace->regions().size() == 1 && error.empty());
    std::cout << "trace single safe operation admission passed\n";
}
static void x86_baseline_admits_checked_string_kernels() {
#if defined(__x86_64__)
    struct AdmissionTrace { bool native[2]{}; } trace;
    const auto record = +[](void* opaque,const char* phase,double) {
        auto& seen=*static_cast<AdmissionTrace*>(opaque);
        const std::string_view name(phase ? phase : "");
        for(unsigned function=0;function<2;++function){
            const auto suffix=std::string(".f")+std::to_string(function);
            if(name=="cpp.component-baseline.eligibility.cursor.supported1.handoff0"+suffix)
                seen.native[function]=true;
        }
    };
    std::string error;
    const auto identity=VJCompilerHostIdentity::StringHostIndexOf;
    const auto* contract=vj_compiler_host_contract(identity);VJ_TEST_REQUIRE(contract);
    const auto slice_identity=VJCompilerHostIdentity::StringHostSliceScalars;
    const auto* slice_contract=vj_compiler_host_contract(slice_identity);VJ_TEST_REQUIRE(slice_contract);
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_FUNCTION,{1,0,0}),fixture::node(IR_TYPE_FUNCTION,{0,0,1,1}),
        fixture::node(IR_TYPE_FUNCTION,{1})},{2,3,4},error);VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_signatures_={*graph->identity(2),*graph->identity(3),*graph->identity(4)};
    tables.function_results_={*graph->identity(1),*graph->identity(0),*graph->identity(1)};
    tables.function_names_={"findString","sliceString","main"};tables.functions_.resize(3);
    tables.entry_=2;
    tables.host_signatures_={{static_cast<unsigned>(identity),2},
        {static_cast<unsigned>(slice_identity),3}};
    auto& body=tables.functions_[0];body.descriptor.value_count=3;body.descriptor.local_count=2;
    body.descriptor.result_type=VJ_CPP_SCALAR_INT;body.parameters={{0,VJ_CPP_SCALAR_STRING,0},{1,VJ_CPP_SCALAR_STRING,1}};
    body.value_type_roots={*graph->identity(0),*graph->identity(0),*graph->identity(1)};
    body.local_type_roots={*graph->identity(0),*graph->identity(0)};
    body.instructions={{.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=2,.result_type=VJ_CPP_SCALAR_INT,
        .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
        .host_result_type_index=static_cast<unsigned>(contract->result),.call_argument_count=2}};
    body.call_arguments={{0},{1}};
    body.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& slice=tables.functions_[1];slice.descriptor.value_count=4;slice.descriptor.local_count=3;
    slice.descriptor.result_type=VJ_CPP_SCALAR_STRING;
    slice.parameters={{0,VJ_CPP_SCALAR_STRING,0},{1,VJ_CPP_SCALAR_INT,1},{2,VJ_CPP_SCALAR_INT,2}};
    slice.value_type_roots={*graph->identity(0),*graph->identity(1),*graph->identity(1),*graph->identity(0)};
    slice.local_type_roots={*graph->identity(0),*graph->identity(1),*graph->identity(1)};
    slice.instructions={{.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=3,.result_type=VJ_CPP_SCALAR_STRING,
        .host_module_index=slice_contract->module,.host_function_ordinal=static_cast<unsigned>(slice_identity),
        .host_result_type_index=static_cast<unsigned>(slice_contract->result),.call_argument_count=3}};
    slice.call_arguments={{0},{1},{2}};
    slice.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=3,.result_type=VJ_CPP_SCALAR_STRING}}};
    auto& entry=tables.functions_[2];entry.descriptor.value_count=1;
    entry.descriptor.result_type=VJ_CPP_SCALAR_INT;
    entry.value_type_roots={*graph->identity(1)};
    entry.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,
        .result_type=VJ_CPP_SCALAR_INT,.immediate=0}};
    entry.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    CheckedPackageId package{};package.digest[0]=41;
    auto metadata=std::make_shared<CheckedLinkedProgramMetadata>();
    VJ_TEST_REQUIRE(metadata->add_package(package,error));
    VJ_TEST_REQUIRE(metadata->add_body({package,0},error));
    VJ_TEST_REQUIRE(metadata->add_body({package,1},error));
    VJ_TEST_REQUIRE(metadata->add_body({package,2},error));
    metadata->set_primary_package(package,3);
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,nullptr,{},{},{},metadata);
    if (!source) std::cerr << "x86 string-kernel fixture publication failed: " << error << '\n';
    VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
    auto code=ComponentBaselineCode::compile(program,error,record,&trace,true);VJ_TEST_REQUIRE(code && error.empty());
    VJ_TEST_REQUIRE(trace.native[0] && trace.native[1]);
    const auto held_string_plan=program->function_plan(0,error);VJ_TEST_REQUIRE(held_string_plan);
    VJ_TEST_REQUIRE(ComponentString::validate_plan(*program,held_string_plan->operations[0],error,held_string_plan));
    VJ_TEST_REQUIRE(program->invalidate_function_plan_if_body_shape_mismatch(0,0));
    VJ_TEST_REQUIRE(ComponentString::validate_plan(*program,held_string_plan->operations[0],error,held_string_plan));
    const auto replacement_string_plan=program->function_plan(0,error);
    VJ_TEST_REQUIRE(replacement_string_plan && replacement_string_plan!=held_string_plan);
    VJ_TEST_REQUIRE(!ComponentString::validate_plan(*program,held_string_plan->operations[0],error));
    error.clear();
    const auto run=[&](bool promote){
        auto runtime=ComponentJobRuntime::create(program,16,4096,error);
        if (!runtime) std::cerr << "x86 string-kernel runtime creation failed: " << error << '\n';
        VJ_TEST_REQUIRE(runtime);
        const auto word=*program->shapes()->graph().identity(0);
        auto left=runtime->heap()->make_string(word,"abc",error);
        auto right=runtime->heap()->make_string(word,"b",error);VJ_TEST_REQUIRE(left && right);
        const auto tiers=runtime->tiers();
        if(promote){
            VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
            for(std::uint32_t n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)
                (void)tiers->promote_native_for_invocation(0);
            VJ_TEST_REQUIRE(tiers->native_for_progress(0));
        }
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),16,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),nullptr,runtime->cost_profile());
        const std::array<std::uint64_t,1> left_word{left->payload},right_word{right->payload};
        const std::array<std::span<const std::uint64_t>,2> arguments{left_word,right_word};
        auto submitted=scheduler.submit_synchronous_root(0,arguments,error,tiers,runtime->operations());
        VJ_TEST_REQUIRE(submitted);
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        auto step=scheduler.advance(*job,8,error);VJ_TEST_REQUIRE(step && step->boundary && error.empty());
        VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Return && scheduler.finish(*job,error));
        VJ_TEST_REQUIRE(submitted->synchronous_result && submitted->synchronous_result->size()==1);
        return submitted->synchronous_result->front();
    };
    VJ_TEST_REQUIRE(run(false)==1 && run(true)==1);
    const auto run_slice=[&](bool promote,unsigned capacity=16){
        auto runtime=ComponentJobRuntime::create(program,capacity,4096,error);VJ_TEST_REQUIRE(runtime);
        const auto word=*program->shapes()->graph().identity(0);
        auto input_string=runtime->heap()->make_string(word,"abc",error);VJ_TEST_REQUIRE(input_string);
        const auto tiers=runtime->tiers();
        if(promote){
            VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
            for(std::uint32_t n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)
                (void)tiers->promote_native_for_invocation(1);
            VJ_TEST_REQUIRE(tiers->native_for_progress(1));
        }
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),16,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),nullptr,runtime->cost_profile());
        const std::array<std::uint64_t,1> string_word{input_string->payload};
        const std::array<std::uint64_t,1> start{1},end{2};
        const std::array<std::span<const std::uint64_t>,3> arguments{string_word,start,end};
        auto submitted=scheduler.submit_synchronous_root(1,arguments,error,tiers,runtime->operations());
        VJ_TEST_REQUIRE(submitted);
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        auto step=scheduler.advance(*job,8,error);VJ_TEST_REQUIRE(step && step->boundary && error.empty());
        if(capacity==1){
            VJ_TEST_REQUIRE(promote && step->boundary->action==ComponentJobFrames::Action::Effect &&
                step->boundary->instruction==0);
            VJ_TEST_REQUIRE(scheduler.complete_allocating_kernel(*job,error)==ComponentJobFrames::KernelCompletion::NeedsCollection);
            {ComponentJobScheduler::CollectionLease lease(scheduler);auto roots=scheduler.root_source();
                VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error));}
            VJ_TEST_REQUIRE(!scheduler.complete_allocating_kernel(*job,error) &&
                error=="allocating kernel capacity exhausted after its collection retry");
            VJ_TEST_REQUIRE(scheduler.cancel(*job,error));
            return;
        }
        if(step->boundary->action==ComponentJobFrames::Action::Effect){
            VJ_TEST_REQUIRE(step->boundary->instruction==0);
            VJ_TEST_REQUIRE(scheduler.complete_allocating_kernel(*job,error)==ComponentJobFrames::KernelCompletion::Completed);
            step=scheduler.advance(*job,8,error);VJ_TEST_REQUIRE(step && step->boundary && error.empty());
        }
        VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Return && scheduler.finish(*job,error));
        VJ_TEST_REQUIRE(submitted->synchronous_result && submitted->synchronous_result->size()==1);
        const VjValue result{VJ_VALUE_HEAP_HANDLE,runtime->heap()->arena_id(),submitted->synchronous_result->front()};
        VJ_TEST_REQUIRE(runtime->heap()->string(result,error)=="b");
    };
    run_slice(false);run_slice(true);run_slice(true,1);
#endif
    std::cout << "x86 baseline checked string-kernel admission passed\n";
}
static void rooted_managed_local_copies_share_checked_roots() {
#if defined(__x86_64__)
    for (const bool record : {false, true}) for (unsigned lane = 0; lane < 3; ++lane) {
        std::string error;
        auto value = fixture::node(IR_TYPE_STRUCT, {0, 1}); value.field_names = {"number", "text"};
        const auto shape = record ? 2u : 1u;
        auto graph = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_STRING),
            value, fixture::node(IR_TYPE_FUNCTION, {shape, shape}),
            fixture::node(IR_TYPE_FUNCTION, {0})}, {3, 4}, error);
        VJ_TEST_REQUIRE(graph);
        CheckedProgramTables tables; tables.checked_types_ = *graph;
        tables.function_signatures_ = {*graph->identity(3), *graph->identity(4), *graph->identity(3)};
        tables.function_results_ = {*graph->identity(shape), *graph->identity(0), *graph->identity(shape)};
        tables.function_names_ = {"copyLocal", "main", "callCopyLocal"}; tables.functions_.resize(3); tables.entry_ = 1;
        auto& entry = tables.functions_[1]; entry.descriptor.value_count = 1;
        entry.descriptor.result_type = VJ_CPP_SCALAR_INT;
        entry.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=0, .result_type=VJ_CPP_SCALAR_INT}};
        entry.blocks = {{.instruction_count=1, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=0, .result_type=VJ_CPP_SCALAR_INT}}};
        auto& body = tables.functions_[0];
        const auto type = record ? VJ_CPP_SCALAR_HANDLE : VJ_CPP_SCALAR_STRING;
        body.descriptor.value_count = 3; body.descriptor.local_count = 2; body.descriptor.result_type = type;
        body.parameters = {{0, type, 0}};
        body.value_type_roots = {*graph->identity(shape), *graph->identity(shape), *graph->identity(shape)};
        body.local_type_roots = {*graph->identity(shape), *graph->identity(shape)};
        body.instructions = {{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL, .result=1, .result_type=type, .local_slot=0},
            {.opcode=VJ_CPP_OPCODE_STORE_LOCAL, .result=UINT32_MAX, .result_type=type, .left=1, .local_slot=1},
            {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL, .result=2, .result_type=type, .local_slot=1}};
        body.blocks = {{.instruction_count=3, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=2, .result_type=type}}};
        auto& wrapper = tables.functions_[2];
        wrapper.descriptor.value_count = 4; wrapper.descriptor.local_count = 1;
        wrapper.descriptor.result_type = type; wrapper.parameters = {{0, type, 0}};
        wrapper.value_type_roots = {*graph->identity(shape), *graph->identity(shape),
            *graph->identity(3), *graph->identity(shape)};
        wrapper.local_type_roots = {*graph->identity(shape)};
        wrapper.call_arguments = {{.value=1}};
        wrapper.instructions = {
            {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL, .result=1, .result_type=type, .local_slot=0},
            {.opcode=VJ_CPP_OPCODE_FUNCTION_ID, .result=2, .result_type=VJ_CPP_SCALAR_FUNCTION,
                .immediate=0, .target_function=0},
            {.opcode=VJ_CPP_OPCODE_CALL_DIRECT, .result=3, .result_type=type,
                .left=2, .target_function=0, .call_argument_count=1}};
        wrapper.blocks = {{.instruction_count=3, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=3, .result_type=type}}};
        auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
        if (!source) std::cerr << "nested managed local fixture: " << error << '\n';
        VJ_TEST_REQUIRE(source && source->product_entry_admitted());
        auto program = CheckedComponentProgram::freeze(source, 4096, error); VJ_TEST_REQUIRE(program);
        std::shared_ptr<const ComponentNativeImage> image;
        if (lane == 2) {
            auto emitted = ComponentBaselineCode::emit_image(program, error); VJ_TEST_REQUIRE(emitted);
            image = std::make_shared<ComponentNativeImage>(std::move(*emitted));
        }
        auto runtime = ComponentJobRuntime::create(program, 16, 4096, error, {}, stdout, {}, nullptr, nullptr,
            lane == 2, image);
        if (!runtime) std::cerr << "managed local runtime fixture: " << error << '\n';
        VJ_TEST_REQUIRE(runtime);
        const auto tiers = runtime->tiers();
        if (lane) {
            VJ_TEST_REQUIRE(await_test_baseline(tiers,error)); tiers->enable_native_promotion();
            for (unsigned n=0; n<=ComponentExecutionTiers::native_promotion_threshold; ++n)
                (void)tiers->promote_native_for_invocation(0);
        }
        std::unique_ptr<std::FILE, decltype(&std::fclose)> output(std::tmpfile(), &std::fclose);
        VJ_TEST_REQUIRE(output);
        auto profile = std::make_unique<ComponentCostProfile>(output.get(), +[]() noexcept -> std::uint64_t { return 0; });
        profile->bind(program->source()->function_names(), program->source()->entry_function());
        auto input = runtime->heap()->make_string(*graph->identity(1), "rooted local transfer", error);
        VJ_TEST_REQUIRE(input);
        const std::vector<std::uint64_t> payload = record ? std::vector<std::uint64_t>{42, input->payload}
            : std::vector<std::uint64_t>{input->payload};
        const std::array<std::span<const std::uint64_t>,1> arguments{payload};
        ComponentJobScheduler scheduler(program, runtime->references(), runtime->roots(), runtime->tasks(), 16, 4096, 128,
            runtime->environments(), runtime->roots(), runtime->module(), nullptr, profile.get());
        auto submitted = scheduler.submit_synchronous_root(0, arguments, error, tiers, runtime->operations());
        VJ_TEST_REQUIRE(submitted);
        bool returned = false;
        for (unsigned turn=0; turn<6 && !returned; ++turn) {
            auto job = scheduler.pop(error); VJ_TEST_REQUIRE(job);
            auto step = scheduler.advance(*job, 1, error); VJ_TEST_REQUIRE(step && step->boundary && error.empty());
            VJ_TEST_REQUIRE(step->boundary->steps <= 1);
            { ComponentJobScheduler::CollectionLease lease(scheduler); auto roots = scheduler.root_source();
                VJ_TEST_REQUIRE(runtime->heap()->collect(&roots, error)); }
            VJ_TEST_REQUIRE(runtime->heap()->string(*input, error) == "rooted local transfer");
            if (step->boundary->action == ComponentJobFrames::Action::Return) {
                VJ_TEST_REQUIRE(scheduler.finish(*job, error)); returned = true;
            } else VJ_TEST_REQUIRE(step->boundary->action == ComponentJobFrames::Action::Yield);
        }
        VJ_TEST_REQUIRE(returned && submitted->synchronous_result && *submitted->synchronous_result == payload);
        auto cancelled_input = runtime->heap()->make_string(*graph->identity(1), "cancelled local", error);
        VJ_TEST_REQUIRE(cancelled_input);
        const std::vector<std::uint64_t> cancelled_payload = record
            ? std::vector<std::uint64_t>{7, cancelled_input->payload}
            : std::vector<std::uint64_t>{cancelled_input->payload};
        const std::array<std::span<const std::uint64_t>,1> cancelled_arguments{cancelled_payload};
        auto cancelled = scheduler.submit_synchronous_root(0, cancelled_arguments, error, tiers, runtime->operations());
        auto peer = scheduler.submit_synchronous_root(0, arguments, error, tiers, runtime->operations());
        VJ_TEST_REQUIRE(cancelled && peer);
        auto partial = scheduler.pop(error); VJ_TEST_REQUIRE(partial && *partial == cancelled->id);
        auto step = scheduler.advance(*partial, 1, error);
        VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action == ComponentJobFrames::Action::Yield);
        VJ_TEST_REQUIRE(scheduler.cancel(cancelled->id, error) && cancelled->synchronous_result->empty());
        { ComponentJobScheduler::CollectionLease lease(scheduler); auto roots = scheduler.root_source();
            VJ_TEST_REQUIRE(runtime->heap()->collect(&roots, error)); }
        VJ_TEST_REQUIRE(!runtime->heap()->string(*cancelled_input, error)); error.clear();
        returned = false;
        for (unsigned turn=0; turn<6 && !returned; ++turn) {
            auto job = scheduler.pop(error); VJ_TEST_REQUIRE(job && *job == peer->id);
            auto advanced = scheduler.advance(*job, 1, error); VJ_TEST_REQUIRE(advanced && advanced->boundary);
            if (advanced->boundary->action == ComponentJobFrames::Action::Return) {
                VJ_TEST_REQUIRE(scheduler.finish(*job, error)); returned = true;
            } else VJ_TEST_REQUIRE(advanced->boundary->action == ComponentJobFrames::Action::Yield);
        }
        VJ_TEST_REQUIRE(returned && *peer->synchronous_result == payload && !scheduler.pop(error));
        // An ordinary nested call must use the same checked copy contract in
        // its borrowed native activation, without exiting at LOAD_LOCAL.
        if (lane) for (unsigned n=0; n<=ComponentExecutionTiers::native_promotion_threshold; ++n)
            (void)tiers->promote_native_for_invocation(2);
        auto nested = scheduler.submit_synchronous_root(2, arguments, error, tiers, runtime->operations());
        VJ_TEST_REQUIRE(nested);
        returned = false;
        for (unsigned turn=0; turn<16 && !returned; ++turn) {
            auto job = scheduler.pop(error); VJ_TEST_REQUIRE(job && *job == nested->id);
            auto advanced = scheduler.advance(*job, 128, error);
            VJ_TEST_REQUIRE(advanced && advanced->boundary && error.empty());
            VJ_TEST_REQUIRE(advanced->boundary->steps <= 128);
            { ComponentJobScheduler::CollectionLease lease(scheduler); auto roots = scheduler.root_source();
                VJ_TEST_REQUIRE(runtime->heap()->collect(&roots, error)); }
            if (advanced->boundary->action == ComponentJobFrames::Action::Return) {
                VJ_TEST_REQUIRE(scheduler.finish(*job, error)); returned = true;
            } else VJ_TEST_REQUIRE(advanced->boundary->action == ComponentJobFrames::Action::Yield);
        }
        VJ_TEST_REQUIRE(returned && *nested->synchronous_result == payload && !scheduler.pop(error));
        if (lane) {
            // Three wrapper instructions and the first borrowed local copy
            // exhaust this quantum. Collection must see that committed copy.
            auto resumed = scheduler.submit_synchronous_root(2, arguments, error, tiers, runtime->operations());
            VJ_TEST_REQUIRE(resumed);
            auto partial_job = scheduler.pop(error); VJ_TEST_REQUIRE(partial_job && *partial_job == resumed->id);
            auto partial_step = scheduler.advance(*partial_job, 4, error);
            VJ_TEST_REQUIRE(partial_step && partial_step->boundary && error.empty() &&
                partial_step->boundary->action == ComponentJobFrames::Action::Yield && partial_step->boundary->steps == 4);
            { ComponentJobScheduler::CollectionLease lease(scheduler); auto roots = scheduler.root_source();
                VJ_TEST_REQUIRE(runtime->heap()->collect(&roots, error)); }
            VJ_TEST_REQUIRE(runtime->heap()->string(*input, error) == "rooted local transfer");
            returned = false;
            for (unsigned turn=0; turn<16 && !returned; ++turn) {
                auto job = scheduler.pop(error); VJ_TEST_REQUIRE(job && *job == resumed->id);
                auto advanced = scheduler.advance(*job, 128, error);
                VJ_TEST_REQUIRE(advanced && advanced->boundary && error.empty());
                if (advanced->boundary->action == ComponentJobFrames::Action::Return) {
                    VJ_TEST_REQUIRE(scheduler.finish(*job, error)); returned = true;
                } else VJ_TEST_REQUIRE(advanced->boundary->action == ComponentJobFrames::Action::Yield);
            }
            VJ_TEST_REQUIRE(returned && *resumed->synchronous_result == payload);
            auto cancelled_nested_input = runtime->heap()->make_string(*graph->identity(1), "cancelled borrowed local", error);
            VJ_TEST_REQUIRE(cancelled_nested_input);
            const std::vector<std::uint64_t> cancelled_nested_payload = record
                ? std::vector<std::uint64_t>{9, cancelled_nested_input->payload}
                : std::vector<std::uint64_t>{cancelled_nested_input->payload};
            const std::array<std::span<const std::uint64_t>,1> cancelled_nested_arguments{cancelled_nested_payload};
            auto cancelled_nested = scheduler.submit_synchronous_root(2, cancelled_nested_arguments, error, tiers, runtime->operations());
            auto nested_peer = scheduler.submit_synchronous_root(2, arguments, error, tiers, runtime->operations());
            VJ_TEST_REQUIRE(cancelled_nested && nested_peer);
            partial_job = scheduler.pop(error); VJ_TEST_REQUIRE(partial_job && *partial_job == cancelled_nested->id);
            partial_step = scheduler.advance(*partial_job, 4, error);
            VJ_TEST_REQUIRE(partial_step && partial_step->boundary && error.empty() &&
                partial_step->boundary->action == ComponentJobFrames::Action::Yield && partial_step->boundary->steps == 4);
            { ComponentJobScheduler::CollectionLease lease(scheduler); auto roots = scheduler.root_source();
                VJ_TEST_REQUIRE(runtime->heap()->collect(&roots, error)); }
            VJ_TEST_REQUIRE(runtime->heap()->string(*cancelled_nested_input, error) == "cancelled borrowed local");
            VJ_TEST_REQUIRE(scheduler.cancel(cancelled_nested->id, error) && cancelled_nested->synchronous_result->empty());
            { ComponentJobScheduler::CollectionLease lease(scheduler); auto roots = scheduler.root_source();
                VJ_TEST_REQUIRE(runtime->heap()->collect(&roots, error)); }
            VJ_TEST_REQUIRE(!runtime->heap()->string(*cancelled_nested_input, error)); error.clear();
            returned = false;
            for (unsigned turn=0; turn<16 && !returned; ++turn) {
                auto job = scheduler.pop(error); VJ_TEST_REQUIRE(job && *job == nested_peer->id);
                auto advanced = scheduler.advance(*job, 128, error);
                VJ_TEST_REQUIRE(advanced && advanced->boundary && error.empty());
                if (advanced->boundary->action == ComponentJobFrames::Action::Return) {
                    VJ_TEST_REQUIRE(scheduler.finish(*job, error)); returned = true;
                } else VJ_TEST_REQUIRE(advanced->boundary->action == ComponentJobFrames::Action::Yield);
            }
            VJ_TEST_REQUIRE(returned && *nested_peer->synchronous_result == payload && !scheduler.pop(error));
        }
        profile->close(); VJ_TEST_REQUIRE(std::fseek(output.get(), 0, SEEK_SET) == 0);
        std::string report; char bytes[4096];
        while (const auto count = std::fread(bytes, 1, sizeof(bytes), output.get())) report.append(bytes, count);
        VJ_TEST_REQUIRE(!std::ferror(output.get()));
        VJ_TEST_REQUIRE(report.find(lane ? "\"checkedInstructions\":0" : "\"checkedInstructions\":13") != std::string::npos);
        if (lane) {
            VJ_TEST_REQUIRE(report.find("\"nativeHandoffOpcodes\":{}") != std::string::npos);
            VJ_TEST_REQUIRE(report.find("\"nativeMachineCallCompletions\":2") != std::string::npos);
            VJ_TEST_REQUIRE(report.find("\"nativeMachineHandoffReasons\":{}") != std::string::npos);
            VJ_TEST_REQUIRE(report.find("\"nativeMachineExitOpcodes\":{\"10\":2}") != std::string::npos);
        }
    }
    std::cout << "rooted managed local copies: checked/native/image string and record results, per-step GC, cancellation, peer isolation and exact native coverage passed\n";
#endif
}
static void native_budget_has_one_outermost_owner() {
#if defined(__x86_64__) || defined(__aarch64__)
    for (const bool checked_parent : {false, true}) for (const bool spilled_leaf : {false, true}) {
        std::string error;
        auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),
            fixture::node(IR_TYPE_FUNCTION,{0}),fixture::node(IR_TYPE_FUNCTION,{0,0})},{1,2},error);VJ_TEST_REQUIRE(graph);
        CheckedProgramTables tables;tables.checked_types_=*graph;tables.entry_=0;
        tables.function_names_={"budgetCaller","budgetMiddle","budgetLeaf"};tables.functions_.resize(3);
        tables.function_signatures_={*graph->identity(1),*graph->identity(1),
            *graph->identity(spilled_leaf?2:1)};
        tables.function_results_.assign(3,*graph->identity(0));
        for(auto& body:tables.functions_)body.descriptor.result_type=VJ_CPP_SCALAR_INT;
        auto& caller=tables.functions_[0];caller.descriptor.value_count=2;
        caller.value_type_roots={*graph->identity(1),*graph->identity(0)};
        caller.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=1,.target_function=1},
            {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.left=0,.target_function=1}};
        caller.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_INT}}};
        auto& middle=tables.functions_[1];middle.descriptor.value_count=4;
        middle.value_type_roots={*graph->identity(0),*graph->identity(spilled_leaf?2:1),*graph->identity(0),*graph->identity(0)};
        middle.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=7},
            {.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=2,.target_function=2},
            {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.left=1,.target_function=2,
                .call_argument_count=spilled_leaf?1u:0u},
            {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.left=0,.right=2}};
        if(spilled_leaf)middle.call_arguments={{0}};
        middle.blocks={{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_INT}}};
        // A legal parameter at local slot 16 forces spilled storage and reads
        // beyond the inline borrowed-parameter array's range.
        auto& leaf=tables.functions_[2];
        if(spilled_leaf){
            leaf.descriptor.value_count=2;leaf.descriptor.local_count=17;
            leaf.parameters={{0,VJ_CPP_SCALAR_INT,16}};
            leaf.value_type_roots.assign(2,*graph->identity(0));
            leaf.local_type_roots.assign(17,*graph->identity(0));
            leaf.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=1,.result_type=VJ_CPP_SCALAR_INT,.local_slot=16}};
            leaf.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_INT}}};
        }else{
            leaf.descriptor.value_count=1;leaf.value_type_roots={*graph->identity(0)};
            leaf.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=42}};
            leaf.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
        }
        auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);VJ_TEST_REQUIRE(source);
        auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
        for(unsigned function=0;function<3;++function)VJ_TEST_REQUIRE(program->ensure_function_plan(function,error));
        auto runtime=ComponentJobRuntime::create(program,8,4096,error);VJ_TEST_REQUIRE(runtime);
        // Runtime creation starts baseline compilation asynchronously. Use a
        // separate tier owner here so this test controls exactly when the
        // checked parent transitions to the native tier.
        auto tiers=ComponentExecutionTiers::create(program,{},error);VJ_TEST_REQUIRE(tiers);
        tiers->enable_native_promotion();
        if(!checked_parent)VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
        std::unique_ptr<std::FILE,decltype(&std::fclose)> file(std::tmpfile(),&std::fclose);VJ_TEST_REQUIRE(file);
        auto profile=std::make_unique<ComponentCostProfile>(file.get(),+[]() noexcept->std::uint64_t{return 0;});
        profile->bind(source->function_names(),source->entry_function());
        ComponentJobFrames frames(program->shapes(),runtime->references(),4096,128,64,profile.get());
        const auto frame=frames.push(program->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(frame);
        VJ_TEST_REQUIRE(frames.bind_execution(*frame,program,0,error,tiers));
        VJ_TEST_REQUIRE(frames.bind_operations(runtime->operations(),error));
        // Publish a genuine recursive call proof. In the checked-parent lane,
        // baseline publication happens only after the caller's first quantum.
        VJ_TEST_REQUIRE(frames.native_direct_call_eligible(1,error));
        auto boundary=frames.advance(*frame,1,error);
        VJ_TEST_REQUIRE(boundary && boundary->action==ComponentJobFrames::Action::Yield);
        if(checked_parent)VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
        bool returned=false;
        for(unsigned turn=0;turn<4 && !returned;++turn){
            boundary=frames.advance(*frame,64,error);
            if(!boundary)std::cerr<<"budget owner: "<<error<<'\n';
            VJ_TEST_REQUIRE(boundary && boundary->steps<=64);
            returned=boundary->action==ComponentJobFrames::Action::Return;
            VJ_TEST_REQUIRE(returned || boundary->action==ComponentJobFrames::Action::Continue);
        }
        std::vector<std::uint64_t> result;
        VJ_TEST_REQUIRE(returned && frames.read_returned(*frame,*graph->identity(0),result,error));
        VJ_TEST_REQUIRE(result==std::vector<std::uint64_t>{spilled_leaf?14u:49u} && frames.pop(*frame,error));
        profile->close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
        std::string report;char buffer[4096];while(const auto n=std::fread(buffer,1,sizeof(buffer),file.get()))report.append(buffer,n);
        const auto counter=[&](const char* name){const auto key=std::string("\"")+name+"\":";const auto at=report.find(key);
            VJ_TEST_REQUIRE(at!=std::string::npos);unsigned long long value=0;
            VJ_TEST_REQUIRE(std::sscanf(report.c_str()+at+key.size(),"%llu",&value)==1);return value;};
        unsigned long long rooted=0,middle_rooted=0;
        for(unsigned function=0;function<3;++function){
            const auto at=report.find("\"id\":"+std::to_string(function)+",\"nameHex\":");VJ_TEST_REQUIRE(at!=std::string::npos);
            const auto start=report.find("\"rootedTierInstructions\":[",at);VJ_TEST_REQUIRE(start!=std::string::npos);
            unsigned long long work[3]{};VJ_TEST_REQUIRE(std::sscanf(report.c_str()+start,"\"rootedTierInstructions\":[%llu,%llu,%llu]",&work[0],&work[1],&work[2])==3);
            rooted+=work[0]+work[1]+work[2];if(function==1)middle_rooted=work[0]+work[1]+work[2];
        }
        VJ_TEST_REQUIRE(counter("nativeScalarLeafCompletions")==1);
        VJ_TEST_REQUIRE(counter("checkedInstructions") + counter("nativeInstructions") == 7);
        VJ_TEST_REQUIRE(counter("nativeInstructions")==rooted && rooted>=counter("nativeScalarLeafCompletions"));
        VJ_TEST_REQUIRE(middle_rooted<=rooted);
#if defined(__x86_64__)
        if(!spilled_leaf){
        VJ_TEST_REQUIRE(counter("checkedInstructions")== (checked_parent?2u:0u));
        if(counter("nativeInstructions")!=(checked_parent?5u:7u))
            std::cerr<<"native budget checked_parent="<<checked_parent<<" global="<<counter("nativeInstructions")
                <<" rooted="<<rooted<<" middle="<<middle_rooted<<'\n';
        VJ_TEST_REQUIRE(counter("nativeInstructions")== (checked_parent?5u:7u));
        VJ_TEST_REQUIRE(middle_rooted==(checked_parent?5u:0u));
        }
#endif
    }
    std::cout<<"native budget ownership: rooted and checked-to-native-to-leaf execution each charge once\n";
#endif
}

static void checked_progress_reenters_native_without_trace() {
#if defined(__x86_64__)
    for (const unsigned operation : {0u, 1u, 2u}) for (const unsigned quantum : {4096u, 1u})
        for (unsigned lane=0; lane<3; ++lane) {
        const bool effect = operation == 2;
        const bool variant = operation == 1;
        std::string error;
        auto record = fixture::node(IR_TYPE_STRUCT, {0, 1}); record.field_names = {"number", "text"};
        if (variant) {
            record.children = {1}; record.field_names = {"Text"}; record.variant_tags = {7};
            record.name = "Choice"; record.defining_module = "application";
            record.has_declaration_offset = true; record.declaration_offset = 1; record.is_variant = true;
        }
        auto graph = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_STRING),
            record, fixture::node(IR_TYPE_FUNCTION, {0, 2}), fixture::node(IR_TYPE_FUNCTION, {0})}, {3, 4}, error);
        VJ_TEST_REQUIRE(graph);
        auto layouts = CheckedAggregateLayoutPlan::capture(*graph, error);
        VJ_TEST_REQUIRE(layouts && layouts->layout(2));
        CheckedProgramTables tables; tables.checked_types_ = *graph; tables.entry_ = 1;
        tables.function_names_ = {"mixedSteps", "main"}; tables.functions_.resize(2);
        tables.function_signatures_ = {*graph->identity(3), *graph->identity(4)};
        tables.function_results_ = {*graph->identity(0), *graph->identity(0)};
        auto& body = tables.functions_[0]; body.descriptor.result_type = VJ_CPP_SCALAR_INT;
        body.descriptor.local_count = 1; body.parameters = {{0, VJ_CPP_SCALAR_HANDLE, 0}};
        body.local_type_roots = {*graph->identity(2)};
        // Keep the one-step case below existing per-boundary promotion heat;
        // the large quantum independently exercises 64 in-place transitions.
        const unsigned copies = effect ? 1 : (quantum==1 ? 4 : 64);
        body.descriptor.value_count = 1 + 2*copies;
        body.value_type_roots.resize(body.descriptor.value_count, *graph->identity(0));
        body.value_type_roots[0] = *graph->identity(2);
        VJ_TEST_REQUIRE(tables.literals_.append("checked boundary", error) == 0);
        for (unsigned i=0; i<copies; ++i) {
            body.value_type_roots[1+2*i] = *graph->identity(effect ? 1 : 2);
            if (effect) body.instructions.push_back({.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,
                .result=1+2*i, .result_type=VJ_CPP_SCALAR_STRING});
            else {
                if (variant) body.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST, .result=1+2*i,
                    .result_type=VJ_CPP_SCALAR_HANDLE, .host_module_index=variant_runtime_module,
                    .host_function_ordinal=static_cast<unsigned>(VariantOperation::Copy),
                    .host_result_type_index=*layouts->layout(2), .first_call_argument=i, .call_argument_count=1});
                else body.instructions.push_back({.opcode=VJ_CPP_OPCODE_RECORD_PRIMITIVE, .result=1+2*i,
                    .result_type=VJ_CPP_SCALAR_HANDLE, .local_slot=*layouts->layout(2), .immediate=4,
                    .first_call_argument=i, .call_argument_count=1});
                body.call_arguments.push_back({0});
            }
            body.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=2+2*i,
                .result_type=VJ_CPP_SCALAR_INT, .immediate=42});
        }
        body.blocks = {{.instruction_count=2*copies, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=2*copies, .result_type=VJ_CPP_SCALAR_INT}}};
        auto& entry = tables.functions_[1]; entry.descriptor.value_count = 1;
        entry.descriptor.result_type = VJ_CPP_SCALAR_INT;
        entry.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=0, .result_type=VJ_CPP_SCALAR_INT}};
        entry.blocks = {{.instruction_count=1, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=0, .result_type=VJ_CPP_SCALAR_INT}}};
        auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
        if (!source) std::cerr << "native reentry fixture: " << error << '\n';
        VJ_TEST_REQUIRE(source && source->product_entry_admitted());
        auto program = CheckedComponentProgram::freeze(source, 4096, error); VJ_TEST_REQUIRE(program);
        std::shared_ptr<const ComponentNativeImage> image;
        if (lane==2) {
            auto emitted = ComponentBaselineCode::emit_image(program, error); VJ_TEST_REQUIRE(emitted);
            image = std::make_shared<ComponentNativeImage>(std::move(*emitted));
        }
        auto runtime = ComponentJobRuntime::create(program, 16, 4096, error, {}, stdout, {}, nullptr, nullptr,
            lane==2, image); VJ_TEST_REQUIRE(runtime);
        const auto tiers = runtime->tiers();
        if (lane) {
            VJ_TEST_REQUIRE(await_test_baseline(tiers,error)); tiers->enable_native_promotion();
            for (unsigned i=0; i<=ComponentExecutionTiers::native_promotion_threshold; ++i)
                (void)tiers->promote_native_for_invocation(0);
        }
        VJ_TEST_REQUIRE(!tiers->trace_for(0));
        std::unique_ptr<std::FILE, decltype(&std::fclose)> file(std::tmpfile(), &std::fclose); VJ_TEST_REQUIRE(file);
        auto profile = std::make_unique<ComponentCostProfile>(file.get(), +[]() noexcept -> std::uint64_t { return 0; });
        profile->bind(source->function_names(), source->entry_function());
        ComponentJobScheduler scheduler(program, runtime->references(), runtime->roots(), runtime->tasks(), 16, 4096, 128,
            runtime->environments(), runtime->roots(), runtime->module(), nullptr, profile.get());
        auto text = runtime->heap()->make_string(*graph->identity(1), "argument", error); VJ_TEST_REQUIRE(text);
        const std::array<std::uint64_t,2> payload{7, text->payload};
        const std::array<std::span<const std::uint64_t>,1> arguments{payload};
        auto submitted = scheduler.submit_synchronous_root(0, arguments, error, tiers, runtime->operations());
        VJ_TEST_REQUIRE(submitted);
        if (effect) {
            // Force a transient native capacity decline, then collect only
            // after releasing the native borrow at the existing Effect owner.
            const auto available = runtime->heap()->available_entries(error); VJ_TEST_REQUIRE(available);
            for (std::size_t i=0; i<*available; ++i)
                VJ_TEST_REQUIRE(runtime->heap()->make_string(*graph->identity(1), "garbage", error));
        }
        bool returned = false;
        auto job = scheduler.pop(error);
        for (unsigned turn=0; turn<2*copies+4 && !returned; ++turn) {
            VJ_TEST_REQUIRE(job);
            auto advanced = scheduler.advance(*job, quantum, error); VJ_TEST_REQUIRE(advanced && advanced->boundary);
            VJ_TEST_REQUIRE(advanced->boundary->steps <= quantum);
            if (advanced->boundary->action == ComponentJobFrames::Action::Effect) {
                VJ_TEST_REQUIRE(effect);
                const auto completion = scheduler.complete_allocating_kernel(*job, error);
                if (completion == ComponentJobFrames::KernelCompletion::NeedsCollection) {
                    { ComponentJobScheduler::CollectionLease lease(scheduler); auto roots=scheduler.root_source();
                      VJ_TEST_REQUIRE(runtime->heap()->collect(&roots, error)); }
                    VJ_TEST_REQUIRE(scheduler.complete_allocating_kernel(*job, error)==ComponentJobFrames::KernelCompletion::Completed);
                } else VJ_TEST_REQUIRE(completion==ComponentJobFrames::KernelCompletion::Completed);
            } else if (advanced->boundary->action == ComponentJobFrames::Action::Return) {
                VJ_TEST_REQUIRE(scheduler.finish(*job, error)); returned = true;
            } else {
                VJ_TEST_REQUIRE(advanced->boundary->action == ComponentJobFrames::Action::Yield);
                { ComponentJobScheduler::CollectionLease lease(scheduler); auto roots=scheduler.root_source();
                  VJ_TEST_REQUIRE(runtime->heap()->collect(&roots, error)); }
                job = scheduler.pop(error);
            }
        }
        VJ_TEST_REQUIRE(returned && submitted->synchronous_result->at(0)==42);
        if (effect && lane) {
            // A temporary capacity miss must not permanently blacklist this
            // operation in the shared handoff-site cache of later activations.
            auto fresh = runtime->heap()->make_string(*graph->identity(1), "fresh", error); VJ_TEST_REQUIRE(fresh);
            const std::array<std::uint64_t,2> next_payload{7, fresh->payload};
            const std::array<std::span<const std::uint64_t>,1> next_arguments{next_payload};
            auto next = scheduler.submit_synchronous_root(0, next_arguments, error, tiers, runtime->operations());
            VJ_TEST_REQUIRE(next); job = scheduler.pop(error); VJ_TEST_REQUIRE(job);
            auto advanced = scheduler.advance(*job, 4096, error);
            VJ_TEST_REQUIRE(advanced && advanced->boundary && advanced->boundary->action==ComponentJobFrames::Action::Return);
            VJ_TEST_REQUIRE(scheduler.finish(*job, error) && next->synchronous_result->at(0)==42);
        }
        VJ_TEST_REQUIRE(!tiers->trace_for(0) && !tiers->jit_candidate(0));
        profile->close(); VJ_TEST_REQUIRE(std::fseek(file.get(), 0, SEEK_SET)==0);
        std::string report; char bytes[4096];
        while (const auto count=std::fread(bytes,1,sizeof(bytes),file.get())) report.append(bytes,count);
        const auto counter = [&](const char* name) {
            const auto key=std::string("\"")+name+"\":"; const auto pos=report.find(key); VJ_TEST_REQUIRE(pos!=std::string::npos);
            unsigned long long value=0; VJ_TEST_REQUIRE(std::sscanf(report.c_str()+pos+key.size(),"%llu",&value)==1); return value;
        };
        VJ_TEST_REQUIRE(counter("checkedInstructions") == (lane ? (effect ? copies : 0) : 2*copies));
        VJ_TEST_REQUIRE(counter("nativeInstructions") == (lane ? (effect ? copies+2 : 2*copies) : 0));
        VJ_TEST_REQUIRE(counter("nativeRuns") <= 2*copies+2);
    }
    std::cout << "checked/native reentry: managed kernels and Effect boundaries, bounded quanta, exact accounting and unchanged promotion heat passed\n";
#endif
}
static void native_trace_small_quantum_recovers_through_checked_loop() {
    {
        using Status=ComponentTracePlan::BuildStatus;
        auto status=Status::Ready;std::string error;
        VJ_TEST_REQUIRE(!ComponentTracePlan::build({},0,error,&status) && status==Status::Unavailable && !error.empty());
        const auto program=counter_program();
        VJ_TEST_REQUIRE(ComponentTracePlan::build(program,4,error,&status) && status==Status::Ready && error.empty());
        VJ_TEST_REQUIRE(!ComponentTracePlan::build(program,UINT32_MAX,error,&status) && status==Status::Unavailable && !error.empty());
        VJ_TEST_REQUIRE(ComponentTracePlan::build(program,4,error,&status) && status==Status::Ready && error.empty());
        std::cout<<"trace admission outcomes: unavailable and ready reset across repeated builder calls passed\n";
    }
    std::string error;auto runtime=ComponentJobRuntime::create(counter_program(),8,4096,error);
    VJ_TEST_REQUIRE(runtime);
    const auto tiers=runtime->tiers();
    // Runtime startup may already be compiling the baseline asynchronously.
    // Trace publication requires that baseline; do not assume it is ready.
    VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
    if(!tiers->prepare_trace(4,error)) { std::cerr << "trace preparation: " << error << '\n'; VJ_TEST_REQUIRE(false); }
    tiers->enable_native_promotion();
    for(unsigned n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)
        (void)tiers->promote_native_for_invocation(4);
    ComponentJobScheduler scheduler(runtime->program(),runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
        runtime->environments(),runtime->roots(),runtime->module(),nullptr,runtime->cost_profile());
    const std::array<std::uint64_t,1> input{42};
    const std::array<std::span<const std::uint64_t>,1> arguments{input};
    auto submitted=scheduler.submit_synchronous_root(4,arguments,error,tiers,runtime->operations());
    VJ_TEST_REQUIRE(submitted);
    unsigned turns=0;
    for (;;) {
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        auto step=scheduler.advance(*job,1,error);VJ_TEST_REQUIRE(step && step->boundary);
        VJ_TEST_REQUIRE(++turns<=4);
        if(step->boundary->action==ComponentJobFrames::Action::Return) {
            VJ_TEST_REQUIRE(scheduler.finish(*job,error));break;
        }
        VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);
    }
    // Native/trace promotion may collapse the three checked quanta into one
    // activation; correctness is the result and bounded termination.
    VJ_TEST_REQUIRE(turns>=1 && turns<=3 && submitted->synchronous_result->at(0)==42);
}

static std::shared_ptr<const CheckedComponentProgram> native_parameter_call_program(
    bool with_host=false,bool twice=false,bool force_native_frame=false,bool write_parameter_local=false){
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_FUNCTION,{0}),fixture::node(IR_TYPE_FUNCTION,{0,0})},{1,2},error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_signatures_={*graph->identity(1),*graph->identity(2)};
    tables.function_results_={*graph->identity(0),*graph->identity(0)};
    tables.function_names_={"main","multiplySix"};tables.functions_.resize(2);
    auto& caller=tables.functions_[0];caller.descriptor.value_count=3;caller.descriptor.result_type=VJ_CPP_SCALAR_INT;
    caller.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=7},
        {.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=1,.target_function=1},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.left=1,.target_function=1,.call_argument_count=1}};
    caller.call_arguments={{0}};
    caller.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    if(twice){
        caller.descriptor.value_count=4;
        auto second=caller.instructions.back();second.result=3;
        caller.instructions.push_back(second);
        caller.blocks[0].instruction_count=4;caller.blocks[0].terminator.value=3;
    }
    auto& child=tables.functions_[1];child.descriptor.value_count=4;child.descriptor.local_count=1;child.descriptor.result_type=VJ_CPP_SCALAR_INT;
    child.parameters={{0,VJ_CPP_SCALAR_INT,0}};
    child.value_type_roots={0,0,0,0};
    if(write_parameter_local){
        child.descriptor.value_count=5;child.value_type_roots.resize(5,0);
        child.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=6},
            {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_INT,.left=1,.local_slot=0},
            {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=2,.result_type=VJ_CPP_SCALAR_INT},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.immediate=6},
            {.opcode=VJ_CPP_OPCODE_MULTIPLY_INT,.result=4,.result_type=VJ_CPP_SCALAR_INT,.left=2,.right=3}};
        child.blocks={{.instruction_count=5,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=4,
            .result_type=VJ_CPP_SCALAR_INT}}};
    }else{
        child.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=1,.result_type=VJ_CPP_SCALAR_INT},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.immediate=6},
            {.opcode=VJ_CPP_OPCODE_MULTIPLY_INT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.left=1,.right=2}};
        child.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_INT}}};
    }
    if(force_native_frame){
        // Keep this fixture outside the scalar-leaf inline path so the test
        // exercises the generation-owned native child-frame dispatch proof.
        child.descriptor.value_count=10;child.value_type_roots.resize(10,0);
        for(std::uint32_t value=4;value<10;++value)
            child.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=value,
                .result_type=VJ_CPP_SCALAR_INT,.immediate=static_cast<std::int64_t>(value)});
        child.blocks[0].instruction_count=static_cast<std::uint32_t>(child.instructions.size());
    }
    if(with_host){
        const auto identity=VJCompilerHostIdentity::ClockUnixSeconds;
        const auto* contract=vj_compiler_host_contract(identity);VJ_TEST_REQUIRE(contract);
        tables.host_signatures_={{static_cast<unsigned>(identity),1},
            {static_cast<unsigned>(VJCompilerHostIdentity::ClockUnixMilliseconds),1}};
        tables.function_names_[1]="readClock";
        child.descriptor.value_count=5;child.value_type_roots.resize(5,0);
        child.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=4,.result_type=VJ_CPP_SCALAR_INT,
            .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
            .host_result_type_index=static_cast<unsigned>(contract->result)});
        child.blocks[0].instruction_count=4;child.blocks[0].terminator.value=4;
    }
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);return program;
}
static std::shared_ptr<const CheckedComponentProgram> native_borrowed_string_call_program(){
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_FUNCTION,{0}),fixture::node(IR_TYPE_FUNCTION,{0,0})},{2,3},error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_signatures_={*graph->identity(2),*graph->identity(3)};
    tables.function_results_={*graph->identity(0),*graph->identity(0)};
    tables.function_names_={"main","readBorrowedString"};tables.functions_.resize(2);
    VJ_TEST_REQUIRE(tables.literals_.append("borrowed-reference-survives-call",error)==0);
    VJ_TEST_REQUIRE(tables.literals_.append("borrowed-trigger-allocation",error)==1);
    auto& caller=tables.functions_[0];caller.descriptor.value_count=4;
    caller.descriptor.result_type=VJ_CPP_SCALAR_STRING;
    caller.value_type_roots={*graph->identity(0),*graph->identity(3),*graph->identity(0),*graph->identity(0)};
    caller.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=1,.target_function=1},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_STRING,.left=1,
            .target_function=1,.call_argument_count=1},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=3,.result_type=VJ_CPP_SCALAR_STRING,.left=1,
            .target_function=1,.call_argument_count=1}};
    caller.call_arguments={{0},{0}};
    caller.blocks={{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,
        .result_type=VJ_CPP_SCALAR_STRING}}};
    auto& child=tables.functions_[1];child.descriptor.value_count=11;child.descriptor.local_count=1;
    child.descriptor.result_type=VJ_CPP_SCALAR_STRING;child.parameters={{0,VJ_CPP_SCALAR_STRING,0}};
    child.local_type_roots={*graph->identity(0)};child.value_type_roots.resize(11,*graph->identity(1));
    child.value_type_roots[0]=*graph->identity(0);child.value_type_roots[1]=*graph->identity(0);
    child.value_type_roots[2]=*graph->identity(0);
    child.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_STRING,.immediate=1},
        {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=1,.result_type=VJ_CPP_SCALAR_STRING}};
    for(std::uint32_t value=3;value<11;++value)
        child.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=value,
            .result_type=VJ_CPP_SCALAR_INT,.immediate=static_cast<std::int64_t>(value)});
    child.blocks={{.instruction_count=static_cast<std::uint32_t>(child.instructions.size()),
        .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_STRING}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);
    if(!source)std::cerr<<"native borrowed reference fixture: "<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);return program;
}
static void native_borrowed_reference_parameter_survives_call(){
    std::string error;auto program=native_borrowed_string_call_program();
    VJ_TEST_REQUIRE(program->ensure_function_plan(0,error) &&
        program->ensure_call_site(0,2,error) && program->ensure_call_site(0,3,error));
    const auto borrowed_plan=program->native_call_plan(0,2,error);
    const auto repeated_borrowed_plan=program->native_call_plan(0,3,error);
    VJ_TEST_REQUIRE(borrowed_plan && borrowed_plan->borrowed_parameter_candidate &&
        borrowed_plan->parameter_moves.size()==2 &&
        std::all_of(borrowed_plan->parameter_moves.begin(), borrowed_plan->parameter_moves.end(),
            [](const auto& move) { return !move.reference_leaves.empty(); }));
    VJ_TEST_REQUIRE(repeated_borrowed_plan && repeated_borrowed_plan->borrowed_parameter_candidate &&
        repeated_borrowed_plan->parameter_moves.size()==2 &&
        std::all_of(repeated_borrowed_plan->parameter_moves.begin(), repeated_borrowed_plan->parameter_moves.end(),
            [](const auto& move) { return !move.reference_leaves.empty(); }));
    auto runtime=ComponentJobRuntime::create(program,8,4096,error);VJ_TEST_REQUIRE(runtime);
    const auto tiers=runtime->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
    std::unique_ptr<std::FILE,decltype(&std::fclose)> file(std::tmpfile(),&std::fclose);VJ_TEST_REQUIRE(file);
    ComponentCostProfile profile(file.get(),attribution_test_clock,1);profile.bind(program->source()->function_names());
    ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
        runtime->environments(),runtime->roots(),runtime->module(),nullptr,&profile);
    const auto available=runtime->heap()->available_entries(error);VJ_TEST_REQUIRE(available);
    VJ_TEST_REQUIRE(*available>0);
    for(std::size_t index=1;index<*available;++index)
        VJ_TEST_REQUIRE(runtime->heap()->make_string(*program->shapes()->graph().identity(0),"garbage",error));
    auto submitted=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
    bool finished=false;
    bool collected=false;
    for(unsigned turn=0;turn<16 && !finished;++turn){
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);auto step=scheduler.advance(*job,128,error);
        VJ_TEST_REQUIRE(step && error.empty() && step->boundary);
        if(step->boundary->action==ComponentJobFrames::Action::Effect){
            auto completion=scheduler.complete_allocating_kernel(*job,error);
            if(completion==ComponentJobFrames::KernelCompletion::NeedsCollection){
                {ComponentJobScheduler::CollectionLease lease(scheduler);auto roots=scheduler.root_source();
                    VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error));}
                collected=true;completion=scheduler.complete_allocating_kernel(*job,error);
            }
            VJ_TEST_REQUIRE(completion==ComponentJobFrames::KernelCompletion::Completed);
            step=scheduler.advance(*job,128,error);VJ_TEST_REQUIRE(step && error.empty() && step->boundary);
        }
        if(step->boundary->action==ComponentJobFrames::Action::Return){
            VJ_TEST_REQUIRE(scheduler.finish(*job,error));finished=true;
        }else VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Continue ||
            step->boundary->action==ComponentJobFrames::Action::Yield);
    }
    VJ_TEST_REQUIRE(finished && submitted->synchronous_result && submitted->synchronous_result->size()==1);
    const VjValue result{VJ_VALUE_HEAP_HANDLE,runtime->references()->value_arena,
        submitted->synchronous_result->at(0)};
    VJ_TEST_REQUIRE(collected && runtime->heap()->string(result,error)=="borrowed-reference-survives-call");
    VJ_TEST_REQUIRE(scheduler.shutdown(error));profile.close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
    std::string report;char buffer[4096];while(const auto count=std::fread(buffer,1,sizeof(buffer),file.get()))report.append(buffer,count);
    VJ_TEST_REQUIRE(!std::ferror(file.get()));const auto marker=report.find("\"nativeParameterBorrowedSlots\":");
    VJ_TEST_REQUIRE(marker!=std::string::npos);unsigned long long borrowed_count=0;
    VJ_TEST_REQUIRE(std::sscanf(report.c_str()+marker,"\"nativeParameterBorrowedSlots\":%llu",&borrowed_count)==1 && borrowed_count>=2);
    const auto leaf_map_marker=report.find("\"nativeParameterBorrowedLeafMapValues\":");
    VJ_TEST_REQUIRE(leaf_map_marker!=std::string::npos);unsigned long long leaf_map_count=0;
    VJ_TEST_REQUIRE(std::sscanf(report.c_str()+leaf_map_marker,
        "\"nativeParameterBorrowedLeafMapValues\":%llu",&leaf_map_count)==1 && leaf_map_count>=2);
    std::cout<<"native borrowed reference parameter: repeated same-depth alias reuse, forced GC, caller root retention, and returned heap identity passed\n";
}
static void native_call_helper_shares_exact_remaining_budget() {
    std::string error;auto program=native_parameter_call_program();
    auto code=ComponentBaselineCode::compile(program,error);VJ_TEST_REQUIRE(code);
    VJ_TEST_REQUIRE(program->ensure_function_plan(0,error));
    const auto& layout=*program->functions()[0].executable->frame;
    for(const auto status:{ComponentNativeHelperStatus::CallActivation,ComponentNativeHelperStatus::Success,
                          ComponentNativeHelperStatus::Rejected,ComponentNativeHelperStatus::Handoff}) {
        std::vector<std::uint64_t> words(layout.ranges().words),staging(words.size());
        std::vector<std::uint8_t> flags(layout.storage().values),destinations(flags.size());
        ComponentNativeControl control{32};
        struct Context {ComponentNativeControl* control;std::uint64_t seen=0;ComponentNativeHelperStatus status;
            std::uint64_t* words;std::uint8_t* flags;std::uint64_t receiver;};
        Context context{&control,0,status,words.data(),flags.data(),layout.ranges().values[2].offset};
        ComponentNativeFrame frame{.words=words.data(),.initialized=flags.data(),.staging=staging.data(),
            .destinations=destinations.data(),.word_count=words.size(),.value_count=flags.size(),.helper_context=&context,
            .publish_reference=+[](void* raw,std::uint32_t value,std::uint64_t bits) noexcept {
                auto& c=*static_cast<Context*>(raw);c.words[value]=bits;c.flags[value]=1;return ComponentNativeHelperStatus::Success;
            },
            .parallel_transfer=+[](void*,const ComponentTransfer*,std::uint64_t) noexcept {
                return ComponentNativeHelperStatus::Rejected;
            },
            .synchronous_operation=+[](void*,const ComponentOperationPlan*) noexcept {
                return ComponentNativeHelperStatus::Rejected;
            },
            .synchronous_operation_batch=+[](void*,const ComponentOperationPlan*,std::uint64_t) noexcept {
                return ComponentNativeHelperStatus::Rejected;
            },
            .direct_call=+[](void* raw,std::uint32_t,std::uint32_t) noexcept {
                auto& c=*static_cast<Context*>(raw);c.seen=c.control->remaining;
                if(c.status!=ComponentNativeHelperStatus::Handoff)c.control->remaining-=3;
                if(c.status==ComponentNativeHelperStatus::Success){c.words[c.receiver]=42;c.flags[2]=1;}
                return c.status;
            }};
        ComponentNativeCursor cursor{};VJ_TEST_REQUIRE(run_test_native(code,0,frame,cursor,control,error));
        VJ_TEST_REQUIRE(context.seen==29);
        // The direct-call helper receives the already-reserved caller
        // quantum. It may consume child work in place, but native success
        // does not charge a second caller instruction after the callback.
        const auto expected=status==ComponentNativeHelperStatus::Handoff?30u:26u;
        VJ_TEST_REQUIRE(control.remaining==expected);
        if(status==ComponentNativeHelperStatus::Success)VJ_TEST_REQUIRE(control.exit==ComponentNativeExit::Return);
        if(status==ComponentNativeHelperStatus::CallActivation)VJ_TEST_REQUIRE(control.exit==ComponentNativeExit::Continue);
    }
    std::cout << "native helper budget: prefix, call, success, partial and rejected exits conserve exact units passed\n";
}
static void native_call_partial_cursor_conserves_scheduler_quantum() {
    for(unsigned lane=0;lane<5;++lane){
        std::string error;auto program=native_parameter_call_program(false,true);
        auto runtime=ComponentJobRuntime::create(program,8,4096,error,{},stdout,{},nullptr,nullptr,lane==4);VJ_TEST_REQUIRE(runtime);
        const auto file=std::unique_ptr<std::FILE,decltype(&std::fclose)>(std::tmpfile(),std::fclose);
        VJ_TEST_REQUIRE(file);
        ComponentCostProfile profile(file.get(),attribution_test_clock,1);
        profile.bind(program->source()->function_names());
        const auto tiers=runtime->tiers();
        if(lane){
            VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
            for(unsigned function=0;function<2;++function)
                for(unsigned n=0;n<=(lane==3?ComponentExecutionTiers::trace_promotion_threshold:
                        (lane==2?ComponentExecutionTiers::jit_promotion_threshold:ComponentExecutionTiers::native_promotion_threshold));++n)
                    (void)tiers->promote_native_for_invocation(function);
            if(lane==2)VJ_TEST_REQUIRE(tiers->prepare_jit(1,error));
            if(lane==3)VJ_TEST_REQUIRE(tiers->prepare_trace(1,error));
            if(lane==4)VJ_TEST_REQUIRE(tiers->prepare_native_optimized(error));
        }
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),nullptr,&profile);
        auto submitted=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());
        VJ_TEST_REQUIRE(submitted);
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        // Native direct-call promotion may complete both calls in one trace
        // activation; the checked and baseline lanes retain the partial
        // cursor boundary exercised below.
        const std::uint64_t first_quantum=lane==3?11:9;
        auto step=scheduler.advance(*job,first_quantum,error);
        if(!step)std::cerr<<error<<'\n';
        VJ_TEST_REQUIRE(step && step->boundary);
        if(step->boundary->action==ComponentJobFrames::Action::Return){
            VJ_TEST_REQUIRE(step->boundary->steps==10);
            VJ_TEST_REQUIRE(scheduler.finish(*job,error));
            VJ_TEST_REQUIRE(submitted->synchronous_result->at(0)==42);
        } else {
            VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield && step->boundary->steps==first_quantum);
            std::uint64_t consumed=first_quantum;
            for(unsigned turn=0;turn<8;++turn){
                job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
                step=scheduler.advance(*job,1,error);
                if(!step)std::cerr<<error<<'\n';
                VJ_TEST_REQUIRE(step && step->boundary && step->boundary->steps<=1);
                consumed+=step->boundary->steps;
                if(step->boundary->action==ComponentJobFrames::Action::Return){
                    VJ_TEST_REQUIRE(consumed==(lane==0?13:10));
                    VJ_TEST_REQUIRE(scheduler.finish(*job,error));
                    VJ_TEST_REQUIRE(submitted->synchronous_result->at(0)==42);break;
                }
                VJ_TEST_REQUIRE(turn<7 && step->boundary->action==ComponentJobFrames::Action::Yield);
            }
        }
        // A ready peer must run while this job retains a partial child. Its
        // result must survive cancellation of the independent parent scope.
        auto cancelled=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());
        const std::array<std::uint64_t,1> input{7};
        const std::array<std::span<const std::uint64_t>,1> arguments{input};
        auto peer=scheduler.submit_synchronous_root(1,arguments,error,tiers,runtime->operations());
        VJ_TEST_REQUIRE(cancelled && peer);
        job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        step=scheduler.advance(*job,first_quantum,error);
        VJ_TEST_REQUIRE(step && step->boundary);
        bool cancelled_completed=false;
        if(step->boundary->action==ComponentJobFrames::Action::Return){
            VJ_TEST_REQUIRE(step->boundary->steps==10);
            VJ_TEST_REQUIRE(scheduler.finish(*job,error));
            VJ_TEST_REQUIRE(cancelled->synchronous_result->at(0)==42);
            cancelled_completed=true;
        } else {
            VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield &&
                step->boundary->steps==first_quantum);
        }
        auto peer_job=scheduler.pop(error);VJ_TEST_REQUIRE(peer_job && *peer_job==peer->id);
        auto peer_step=scheduler.advance(*peer_job,4,error);
        VJ_TEST_REQUIRE(peer_step && peer_step->boundary && peer_step->boundary->action==ComponentJobFrames::Action::Return);
        VJ_TEST_REQUIRE(scheduler.finish(*peer_job,error));
        VJ_TEST_REQUIRE(peer->synchronous_result->at(0)==42);
        if(!cancelled_completed){
            VJ_TEST_REQUIRE(scheduler.cancel(cancelled->id,error));
            VJ_TEST_REQUIRE(cancelled->synchronous_result->empty());
        }
        VJ_TEST_REQUIRE(!scheduler.pop(error) && error.empty());
        profile.close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
        std::string output;char buffer[4096];
        while(const auto count=std::fread(buffer,1,sizeof(buffer),file.get()))output.append(buffer,count);
        VJ_TEST_REQUIRE(!std::ferror(file.get()));
        const auto child=output.find("\"id\":1,\"nameHex\":");VJ_TEST_REQUIRE(child!=std::string::npos);
        const auto borrowed=output.find("\"borrowedTierInstructions\":[",child);VJ_TEST_REQUIRE(borrowed!=std::string::npos);
        unsigned long long work[3]{};
        VJ_TEST_REQUIRE(std::sscanf(output.c_str()+borrowed,"\"borrowedTierInstructions\":[%llu,%llu,%llu]",&work[0],&work[1],&work[2])==3);
        if(lane==0)VJ_TEST_REQUIRE(work[0]+work[1]+work[2]==0);
        else if(lane==3)VJ_TEST_REQUIRE(work[0]+work[1]+work[2]>0);
        else VJ_TEST_REQUIRE(work[lane==2?1:(lane==4?2:0)]>0);
        if(lane==3){
            const auto trace=output.find("\"nativeTraceInstructions\":",child);VJ_TEST_REQUIRE(trace!=std::string::npos);
            unsigned long long traced=0;
            VJ_TEST_REQUIRE(std::sscanf(output.c_str()+trace,"\"nativeTraceInstructions\":%llu",&traced)==1 && traced>0);
        }
    }
    std::cout<<"native call continuation: five tiers conserve 13 checked units across bounded quanta; partial cancel and peer isolation passed\n";
}
static void jit_partial_job_can_be_cancelled() {
    std::string error;
    auto program = native_parameter_call_program(false, false, true);
    auto runtime = ComponentJobRuntime::create(program, 8, 4096, error);
    VJ_TEST_REQUIRE(runtime);
    const auto tiers = runtime->tiers();
    VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
    tiers->enable_native_promotion();
    for (unsigned index = 0; index <= ComponentExecutionTiers::jit_promotion_threshold; ++index)
        (void)tiers->promote_native_for_invocation(1);
    VJ_TEST_REQUIRE(tiers->prepare_jit(1, error));
    VJ_TEST_REQUIRE(tiers->promote_jit_for_invocation(1));
    VJ_TEST_REQUIRE(!tiers->promote_optimized_for_invocation(1));

    auto file = std::unique_ptr<std::FILE, decltype(&std::fclose)>(std::tmpfile(), std::fclose);
    VJ_TEST_REQUIRE(file);
    ComponentCostProfile profile(file.get(), attribution_test_clock, 1);
    profile.bind(program->source()->function_names());
    ComponentJobScheduler scheduler(program, runtime->references(), runtime->roots(), runtime->tasks(),
        8, 4096, 128, runtime->environments(), runtime->roots(), runtime->module(), nullptr, &profile);
    const std::array<std::uint64_t, 1> input{7};
    const std::array<std::span<const std::uint64_t>, 1> arguments{input};
    auto submitted = scheduler.submit_synchronous_root(1, arguments, error, tiers, runtime->operations());
    VJ_TEST_REQUIRE(submitted);
    scheduler.bind_http_request_diagnostic(submitted->id, 42);
    auto job = scheduler.pop(error);
    VJ_TEST_REQUIRE(job && *job == submitted->id);
    const auto step = scheduler.advance(*job, 3, error);
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action == ComponentJobFrames::Action::Yield);
    scheduler.capture_http_abort_diagnostic(submitted->id, 42);
    VJ_TEST_REQUIRE(scheduler.cancel(submitted->id, error));
    VJ_TEST_REQUIRE(submitted->synchronous_result->empty());
    VJ_TEST_REQUIRE(!scheduler.pop(error) && error.empty());

    profile.close();
    VJ_TEST_REQUIRE(std::fseek(file.get(), 0, SEEK_SET) == 0);
    std::string output;
    char buffer[4096];
    while (const auto count = std::fread(buffer, 1, sizeof(buffer), file.get())) output.append(buffer, count);
    VJ_TEST_REQUIRE(!std::ferror(file.get()));
    const auto function = output.find("\"id\":1,\"nameHex\":");
    VJ_TEST_REQUIRE(function != std::string::npos);
    const auto rooted = output.find("\"rootedTierInstructions\":[", function);
    VJ_TEST_REQUIRE(rooted != std::string::npos);
    unsigned long long work[3]{};
    VJ_TEST_REQUIRE(std::sscanf(output.c_str() + rooted,
        "\"rootedTierInstructions\":[%llu,%llu,%llu]", &work[0], &work[1], &work[2]) == 3);
    VJ_TEST_REQUIRE(work[1] > 0 && work[2] == 0);
    const auto request = output.find("\"request\":42,");
    VJ_TEST_REQUIRE(request != std::string::npos);
    const auto request_jit = output.find("\"function\":1,\"instructions\":[", request);
    VJ_TEST_REQUIRE(request_jit != std::string::npos);
    unsigned long long request_work[3]{};
    VJ_TEST_REQUIRE(std::sscanf(output.c_str() + request_jit,
        "\"function\":1,\"instructions\":[%llu,%llu,%llu]", &request_work[0], &request_work[1], &request_work[2]) == 3);
    VJ_TEST_REQUIRE(request_work[1] > 0 && request_work[2] == 0);
    const auto captured = output.find("\"abortCaptured\":true,\"abortInstructions\":[", request_jit);
    VJ_TEST_REQUIRE(captured != std::string::npos);
    unsigned long long abort_work[3]{};
    VJ_TEST_REQUIRE(std::sscanf(output.c_str() + captured,
        "\"abortCaptured\":true,\"abortInstructions\":[%llu,%llu,%llu]", &abort_work[0], &abort_work[1], &abort_work[2]) == 3);
    VJ_TEST_REQUIRE(abort_work[1] == request_work[1] && abort_work[1] > 0);
    VJ_TEST_REQUIRE(scheduler.shutdown(error));
}

static void checked_entry_admits_safe_native_callee() {
    std::string error;
    auto program=native_parameter_call_program(false,false,true);
    auto runtime=ComponentJobRuntime::create(program,8,4096,error);VJ_TEST_REQUIRE(runtime);
    const auto tiers=runtime->tiers();
    VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
    tiers->enable_native_promotion();
    // Keep both functions cold: the checked root's first direct call must be
    // able to publish the callee's proof without a prior native caller.
    auto file=std::unique_ptr<std::FILE,decltype(&std::fclose)>(std::tmpfile(),std::fclose);
    VJ_TEST_REQUIRE(file);
    ComponentCostProfile profile(file.get(),attribution_test_clock,1);
    profile.bind(program->source()->function_names());
    ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
        runtime->environments(),runtime->roots(),runtime->module(),nullptr,&profile);
    auto submitted=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());
    VJ_TEST_REQUIRE(submitted);
    bool finished=false;
    for(unsigned turn=0;turn<8 && !finished;++turn){
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        auto step=scheduler.advance(*job,128,error);VJ_TEST_REQUIRE(step && error.empty());
        VJ_TEST_REQUIRE(step->boundary);
        if(step->boundary->action==ComponentJobFrames::Action::Return){
            VJ_TEST_REQUIRE(scheduler.finish(*job,error));
            finished=true;
        }else VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Continue);
    }
    VJ_TEST_REQUIRE(finished && submitted->synchronous_result &&
        submitted->synchronous_result->size()==1 && submitted->synchronous_result->at(0)==42);
    VJ_TEST_REQUIRE(scheduler.shutdown(error));
    profile.close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
    std::string report;char buffer[4096];
    while(const auto count=std::fread(buffer,1,sizeof(buffer),file.get()))report.append(buffer,count);
    VJ_TEST_REQUIRE(!std::ferror(file.get()));
    VJ_TEST_REQUIRE(report.find("\"nativeMachineCallCompletions\":1")!=std::string::npos);
    const auto borrowed_slots = report.find("\"nativeParameterBorrowedSlots\":");
    VJ_TEST_REQUIRE(borrowed_slots != std::string::npos);
    unsigned long long borrowed_count = 0;
    VJ_TEST_REQUIRE(std::sscanf(report.c_str()+borrowed_slots,
        "\"nativeParameterBorrowedSlots\":%llu",&borrowed_count)==1 && borrowed_count >= 2);
    VJ_TEST_REQUIRE(report.find("\"nativeDirectEligibilityRejects\":{}")!=std::string::npos);
    std::cout<<"checked entry publishes one safe native callee proof; checked fallback remains available\n";
}
static void borrowed_parameter_candidate_rejects_local_mutation(){
    std::string error;auto program=native_parameter_call_program(false,false,false,true);
    VJ_TEST_REQUIRE(program->ensure_function_plan(0,error) && program->ensure_function_plan(1,error));
    VJ_TEST_REQUIRE(program->ensure_call_site(0,2,error));
    const auto plan=program->native_call_plan(0,2,error);
    VJ_TEST_REQUIRE(plan && !plan->borrowed_parameter_candidate);
    std::cout<<"borrowed parameter admission rejects STORE_LOCAL to the aliased parameter slot\n";
}
static void checked_entry_keeps_managed_fallback_when_native_admission_runs_out_of_memory() {
    std::string error;
    auto program=native_parameter_call_program(false,false,true);
    // Materialize the ordinary checked and native call-site metadata first so
    // the injected failure reaches the optional eligibility proof allocation.
    VJ_TEST_REQUIRE(program->ensure_function_plan(0,error));
    VJ_TEST_REQUIRE(program->ensure_function_plan(1,error));
    VJ_TEST_REQUIRE(program->ensure_call_site(0,2,error));
    VJ_TEST_REQUIRE(program->native_call_plan(0,2,error));
    auto runtime=ComponentJobRuntime::create(program,8,4096,error);VJ_TEST_REQUIRE(runtime);
    const auto tiers=runtime->tiers();
    VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
    tiers->enable_native_promotion();
    auto file=std::unique_ptr<std::FILE,decltype(&std::fclose)>(std::tmpfile(),std::fclose);
    VJ_TEST_REQUIRE(file);
    ComponentCostProfile profile(file.get(),attribution_test_clock,1);
    profile.bind(program->source()->function_names());
    ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
        runtime->environments(),runtime->roots(),runtime->module(),nullptr,&profile);
    auto submitted=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());
    VJ_TEST_REQUIRE(submitted);
    auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
    // Warm the admitted caller frame and stop at CALL_DIRECT. The injected
    // failure now reaches the optional native eligibility proof itself,
    // rather than an unrelated first-frame allocation.
    auto warm=scheduler.advance(*job,2,error);
    VJ_TEST_REQUIRE(warm && error.empty() && warm->boundary &&
        warm->boundary->action==ComponentJobFrames::Action::Yield);
    job=scheduler.pop(error);VJ_TEST_REQUIRE(job && error.empty());
    fail_after=0;
    std::optional<ComponentJobScheduler::Step> step;
    bool propagated=false;
    try { step=scheduler.advance(*job,128,error); }
    catch(const std::bad_alloc&) { propagated=true; }
    fail_after=-1;
    VJ_TEST_REQUIRE(!propagated && step && error.empty() && step->boundary);
    bool finished=false;
    for(unsigned turn=0;turn<8 && !finished;++turn){
        if(step->boundary->action==ComponentJobFrames::Action::Return){
            VJ_TEST_REQUIRE(scheduler.finish(*job,error));finished=true;break;
        }
        VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Continue);
        job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        step=scheduler.advance(*job,128,error);VJ_TEST_REQUIRE(step && error.empty() && step->boundary);
    }
    VJ_TEST_REQUIRE(finished && submitted->synchronous_result &&
        submitted->synchronous_result->size()==1 && submitted->synchronous_result->at(0)==42);
    VJ_TEST_REQUIRE(scheduler.shutdown(error));
    profile.close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
    std::string report;char buffer[4096];
    while(const auto count=std::fread(buffer,1,sizeof(buffer),file.get()))report.append(buffer,count);
    VJ_TEST_REQUIRE(!std::ferror(file.get()));
    VJ_TEST_REQUIRE(report.find("\"nativeMachineCallCompletions\":0")!=std::string::npos);
    VJ_TEST_REQUIRE(report.find("\"nativeDirectEligibilityTransientRejects\":1")!=std::string::npos);
    std::cout<<"native admission proof OOM preserves checked call and caches managed fallback\n";
}
static std::shared_ptr<const CheckedComponentProgram> rooted_variant_reference_program(){
    std::string error;auto choice=fixture::node(IR_TYPE_STRUCT,{0,2});
    choice.name="Choice";choice.defining_module="application";choice.has_declaration_offset=true;choice.declaration_offset=1;
    choice.is_variant=true;choice.field_names={"Text","Empty"};choice.variant_tags={7,9};
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_VOID),fixture::node(IR_TYPE_I1),choice,
        fixture::node(IR_TYPE_FUNCTION,{2}),fixture::node(IR_TYPE_FUNCTION,{0,0}),
        fixture::node(IR_TYPE_FUNCTION,{0})},{4,5,6,7,0,1,2,3},error);VJ_TEST_REQUIRE(graph);
    auto layouts=CheckedAggregateLayoutPlan::capture(*graph,error);VJ_TEST_REQUIRE(layouts);
    const auto variant_layout=layouts->layout(4);VJ_TEST_REQUIRE(variant_layout);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_signatures_={*graph->identity(5),*graph->identity(6),*graph->identity(7)};
    tables.function_results_={*graph->identity(2),*graph->identity(0),*graph->identity(0)};
    tables.function_names_={"main","copyPayload","generatePayload"};tables.functions_.resize(3);
    auto& entry=tables.functions_[0];entry.descriptor.result_type=VJ_CPP_SCALAR_VOID;
    entry.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    const auto host=[&](unsigned result,unsigned type,VariantOperation kind,unsigned first,unsigned count){
        return VjCppScalarCfgInstruction{.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=result,.result_type=type,
            .host_module_index=variant_runtime_module,.host_function_ordinal=static_cast<unsigned>(kind),
            .host_result_type_index=*variant_layout,.first_call_argument=first,.call_argument_count=count};
    };
    auto& copy=tables.functions_[1];copy.descriptor.value_count=7;copy.descriptor.local_count=1;
    copy.descriptor.result_type=VJ_CPP_SCALAR_STRING;copy.parameters={{0,VJ_CPP_SCALAR_STRING,0}};
    copy.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=7},
        host(2,VJ_CPP_SCALAR_HANDLE,VariantOperation::Construct,0,2),
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.immediate=42},
        host(4,VJ_CPP_SCALAR_HANDLE,VariantOperation::Copy,2,1),
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=5,.result_type=VJ_CPP_SCALAR_INT},
        host(6,VJ_CPP_SCALAR_STRING,VariantOperation::Payload,3,2)};
    copy.call_arguments={{1},{0},{2},{4},{1}};
    copy.blocks={{.instruction_count=6,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=6,.result_type=VJ_CPP_SCALAR_STRING}}};
    const auto identity=VJCompilerHostIdentity::StringHostToLower;const auto* contract=vj_compiler_host_contract(identity);VJ_TEST_REQUIRE(contract);
    tables.host_signatures_={{static_cast<unsigned>(identity),6}};VJ_TEST_REQUIRE(tables.literals_.append("PAYLOAD",error)==0);
    auto& generated=tables.functions_[2];generated.descriptor.value_count=8;generated.descriptor.result_type=VJ_CPP_SCALAR_STRING;
    generated.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=1,.result_type=VJ_CPP_SCALAR_STRING,.host_module_index=contract->module,
            .host_function_ordinal=static_cast<unsigned>(identity),.host_result_type_index=static_cast<unsigned>(contract->result),.call_argument_count=1},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.immediate=7},
        host(3,VJ_CPP_SCALAR_HANDLE,VariantOperation::Construct,1,2),
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=4,.result_type=VJ_CPP_SCALAR_INT,.immediate=42},
        host(5,VJ_CPP_SCALAR_HANDLE,VariantOperation::Copy,3,1),
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=6,.result_type=VJ_CPP_SCALAR_INT},
        host(7,VJ_CPP_SCALAR_STRING,VariantOperation::Payload,4,2)};
    generated.call_arguments={{0},{2},{1},{3},{5},{2}};
    generated.blocks={{.instruction_count=8,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=7,.result_type=VJ_CPP_SCALAR_STRING}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);return program;
}
static std::uint64_t scalar(const ComponentProductResult& result){std::string error;auto value=result.scalar(error);VJ_TEST_REQUIRE(value && error.empty());return value->bits;}
static void native_call_plans_are_lazy_and_generation_owned(){
    std::string error;auto program=native_parameter_call_program();
    VJ_TEST_REQUIRE(program->ensure_function_plan(0,error));
    VJ_TEST_REQUIRE(program->ensure_call_site(0,2,error));
    // Publishing a reached semantic caller does not demand an uncalled callee.
    VJ_TEST_REQUIRE(!program->functions()[1].executable);
    const auto site_index=program->functions()[0].direct_indices[2];
    VJ_TEST_REQUIRE(!std::atomic_load(&program->direct_sites()[site_index].native_state->published));
    fail_after=0;bool failed=false;
    try{(void)program->native_call_plan(0,2,error);}catch(const std::bad_alloc&){failed=true;}
    fail_after=-1;VJ_TEST_REQUIRE(failed);
    VJ_TEST_REQUIRE(!std::atomic_load(&program->direct_sites()[site_index].native_state->published));
    for(int budget=0;budget<3;++budget){
        auto candidate=native_parameter_call_program();
        VJ_TEST_REQUIRE(candidate->ensure_function_plan(0,error) && candidate->ensure_call_site(0,2,error));
        VJ_TEST_REQUIRE(candidate->ensure_function_plan(1,error));
        const auto slot=candidate->functions()[0].direct_indices[2];
        fail_after=budget;bool rejected=false;
        try{(void)candidate->native_call_plan(0,2,error);}catch(const std::bad_alloc&){rejected=true;}
        fail_after=-1;VJ_TEST_REQUIRE(rejected);
        VJ_TEST_REQUIRE(!std::atomic_load(&candidate->direct_sites()[slot].native_state->published));
        const auto retried=candidate->native_call_plan(0,2,error);
        VJ_TEST_REQUIRE(retried && retried->parameter_moves.size()==2 && retried->scalar_parameter_sources.size()==1);
    }
    std::array<std::shared_ptr<const CheckedComponentProgram::NativeCallPlan>,4> plans;
    std::array<std::thread,4> readers;
    for(std::size_t index=0;index<readers.size();++index)
        readers[index]=std::thread([&,index]{std::string detail;plans[index]=program->native_call_plan(0,2,detail);VJ_TEST_REQUIRE(plans[index] && detail.empty());});
    for(auto& reader:readers)reader.join();
    for(const auto& plan:plans)VJ_TEST_REQUIRE(plan==plans[0]);
    VJ_TEST_REQUIRE(plans[0]->activation_candidate && plans[0]->target==1);
    VJ_TEST_REQUIRE(plans[0]->parameter_moves.size()==2 && plans[0]->parameter_moves[0].source_value==0);
    // Retained frames keep their old plan alive while concurrent readers
    // rebuild an invalidated plan for the same authenticated body.
    auto plan_owner=native_parameter_call_program();
    auto held_call=plan_owner->native_call_plan(0,2,error);VJ_TEST_REQUIRE(held_call && held_call->target_plan);
    VJ_TEST_REQUIRE(plan_owner->is_current_function_plan(1,held_call->target_plan.get()));
    VJ_TEST_REQUIRE(plan_owner->invalidate_function_plan_if_body_shape_mismatch(1,0));
    VJ_TEST_REQUIRE(!plan_owner->is_current_function_plan(1,held_call->target_plan.get()));
    auto next_call=plan_owner->native_call_plan(0,2,error);
    VJ_TEST_REQUIRE(next_call && next_call!=held_call && next_call->target_plan!=held_call->target_plan &&
                    held_call->target_plan->body_owner==next_call->target_plan->body_owner);
    VJ_TEST_REQUIRE(plan_owner->is_current_function_plan(1,next_call->target_plan.get()));
    for(unsigned round=0;round<16;++round){
        auto old=plan_owner->function_plan(1,error);VJ_TEST_REQUIRE(old);
        VJ_TEST_REQUIRE(plan_owner->invalidate_function_plan_if_body_shape_mismatch(1,0));
        std::array<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>,4> rebuilt;
        std::array<std::thread,4> workers;
        std::barrier start(static_cast<std::ptrdiff_t>(workers.size()));
        for(std::size_t index=0;index<workers.size();++index)
            workers[index]=std::thread([&,index]{std::string detail;start.arrive_and_wait();
                rebuilt[index]=plan_owner->function_plan(1,detail);
                VJ_TEST_REQUIRE(rebuilt[index] && detail.empty());});
        for(auto& worker:workers)worker.join();
        for(const auto& plan:rebuilt)
            VJ_TEST_REQUIRE(plan==rebuilt[0] && plan!=old && plan->body_owner==old->body_owner);
        VJ_TEST_REQUIRE(old->frame && old->body_owner);
    }
    {
        std::array<std::thread,4> workers;
        std::barrier start(static_cast<std::ptrdiff_t>(workers.size()+1));
        std::atomic<unsigned> failures{0}, invalidations{0};
        for(auto& worker:workers)
            worker=std::thread([&]{std::string detail;start.arrive_and_wait();
                for(unsigned iteration=0;iteration<200;++iteration)
                    if(!plan_owner->function_plan(1,detail)) ++failures;});
        start.arrive_and_wait();
        for(unsigned iteration=0;iteration<200;++iteration){
            if(plan_owner->invalidate_function_plan_if_body_shape_mismatch(1,0)) ++invalidations;
            std::this_thread::yield();
        }
        for(auto& worker:workers)worker.join();
        VJ_TEST_REQUIRE(failures==0 && invalidations>0);
        VJ_TEST_REQUIRE(plan_owner->function_plan(1,error));
    }
    {
        auto runtime=ComponentJobRuntime::create(plan_owner,32,4096,error);VJ_TEST_REQUIRE(runtime);
        ComponentJobScheduler scheduler(plan_owner,runtime->references(),runtime->roots(),runtime->tasks(),32,4096,128,
            runtime->environments(),runtime->roots(),runtime->module());
        auto submitted=scheduler.submit_synchronous_root(0,{},error,{},runtime->operations());
        VJ_TEST_REQUIRE(submitted);
        auto running=scheduler.pop(error);VJ_TEST_REQUIRE(running && *running==submitted->id);
        auto step=scheduler.advance(*running,1,error);VJ_TEST_REQUIRE(step && step->boundary);
        running=scheduler.pop(error);VJ_TEST_REQUIRE(running && *running==submitted->id);
        auto held=scheduler.plan_for_turn(*running,error);VJ_TEST_REQUIRE(held);
        VJ_TEST_REQUIRE(plan_owner->invalidate_function_plan_if_body_shape_mismatch(0,0));
        VJ_TEST_REQUIRE(scheduler.plan_for_turn(*running,error)==held);
        // Finish the original activation while its globally published caller
        // plan is absent. Its checked cursor must keep using the held plan.
        step=scheduler.advance(*running,64,error);
        if(!step || !step->boundary || step->boundary->action!=ComponentJobFrames::Action::Return)
            std::cerr<<"invalidated caller continuation: error="<<error
                <<" failure="<<(step ? static_cast<int>(step->failure) : -1)
                <<" action="<<(step && step->boundary ? static_cast<int>(step->boundary->action) : -1)<<'\n';
        VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
        VJ_TEST_REQUIRE(scheduler.finish(*running,error));
        VJ_TEST_REQUIRE(submitted->synchronous_result && *submitted->synchronous_result==std::vector<std::uint64_t>{42});
        auto replacement=plan_owner->function_plan(0,error);VJ_TEST_REQUIRE(replacement && replacement!=held);
        // Exercise root argument publication while another thread repeatedly
        // retires the function's currently published plan. This is a stress
        // control, not a deterministic interleaving at the bind boundary.
        std::atomic<bool> keep_invalidating{true};
        std::atomic<unsigned> root_invalidations{0};
        std::barrier root_start(2);
        std::thread invalidator([&]{
            root_start.arrive_and_wait();
            while(keep_invalidating.load(std::memory_order_relaxed)){
                if(plan_owner->invalidate_function_plan_if_body_shape_mismatch(1,0))
                    root_invalidations.fetch_add(1,std::memory_order_relaxed);
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
        });
        root_start.arrive_and_wait();
        const std::array<std::uint64_t,1> value{7};
        const std::array<std::span<const std::uint64_t>,1> arguments{value};
        for(unsigned iteration=0;iteration<64;++iteration){
            auto root=scheduler.submit_synchronous_root(1,arguments,error,{},runtime->operations());
            VJ_TEST_REQUIRE(root);
            if(iteration%8==0){
                VJ_TEST_REQUIRE(scheduler.cancel(root->id,error));
                VJ_TEST_REQUIRE(root->synchronous_result->empty());
                continue;
            }
            auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job && *job==root->id);
            auto result=scheduler.advance(*job,64,error);
            VJ_TEST_REQUIRE(result && result->boundary && result->boundary->action==ComponentJobFrames::Action::Return);
            VJ_TEST_REQUIRE(scheduler.finish(*job,error));
            VJ_TEST_REQUIRE(root->synchronous_result && *root->synchronous_result==std::vector<std::uint64_t>{42});
        }
        keep_invalidating.store(false,std::memory_order_relaxed);invalidator.join();
        VJ_TEST_REQUIRE(root_invalidations.load(std::memory_order_relaxed)>0);
        VJ_TEST_REQUIRE(scheduler.shutdown(error));
    }
    CheckedProgramArtifact::Digest producer{};
    auto artifact=CheckedProgramArtifact::encode(*program,"nativeCall.vj",producer,{},error);
    VJ_TEST_REQUIRE(artifact);
    auto loaded=CheckedProgramArtifact::decode(*artifact,producer,{},error);VJ_TEST_REQUIRE(loaded && loaded->component);
    const auto restored_plan=loaded->component->native_call_plan(0,2,error);if(!restored_plan)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(restored_plan);
    VJ_TEST_REQUIRE(restored_plan!=plans[0] && restored_plan->activation_candidate &&
        restored_plan->parameter_moves.size()==plans[0]->parameter_moves.size() &&
        restored_plan->parameter_moves[0].source_value==plans[0]->parameter_moves[0].source_value &&
        restored_plan->parameter_moves[0].destination==plans[0]->parameter_moves[0].destination);
    auto restored_session=ComponentProductSession::create(loaded->component,32,4096,error);VJ_TEST_REQUIRE(restored_session);
    auto restored_result=restored_session->execute(error);VJ_TEST_REQUIRE(restored_result && scalar(*restored_result)==42);
    VJ_TEST_REQUIRE(restored_session->close(error));
    // Re-sign the mutated artifact so rejection proves the retired section
    // contract rather than an unrelated integrity mismatch.
    const std::array<std::uint8_t,4> magic{'E','X','I','2'};
    auto at=std::search(artifact->begin(),artifact->end(),magic.begin(),magic.end());
    VJ_TEST_REQUIRE(at!=artifact->end());at[3]='1';
    crypto_hash_sha256_state hash{};crypto_hash_sha256_init(&hash);
    crypto_hash_sha256_update(&hash,artifact->data(),56);
    crypto_hash_sha256_update(&hash,artifact->data()+88,artifact->size()-88);
    CheckedProgramArtifact::Digest digest{};crypto_hash_sha256_final(&hash,digest.data());
    std::copy(digest.begin(),digest.end(),artifact->begin()+56);
    VJ_TEST_REQUIRE(!CheckedProgramArtifact::decode(*artifact,producer,{},error));
    VJ_TEST_REQUIRE(error=="checked execution image metadata header is invalid");
    auto session=ComponentProductSession::create(program,32,4096,error);VJ_TEST_REQUIRE(session);
    const auto tiers=session->runtime()->tiers();
    // Session admission can already have scheduled asynchronous baseline
    // publication. A pending optional tier is not a completed synchronous
    // prepare; wait for the existing owner instead of assuming timing.
    VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
    for(std::uint32_t n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)(void)tiers->promote_native_for_invocation(0);
    auto result=session->execute(error);VJ_TEST_REQUIRE(result && scalar(*result)==42);
    for(unsigned n=0;n<8;++n){auto next=session->submit(0,error);VJ_TEST_REQUIRE(next && scalar(*next)==42);}
    VJ_TEST_REQUIRE(session->close(error));
}
static void indirect_host_catalogue_proof_requires_separate_callable_admission(bool shared,bool reference){
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_FUNCTION,{0}),
        fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_FUNCTION,{2})},{1,3},error);
    VJ_TEST_REQUIRE(graph);
    const auto identity=VJCompilerHostIdentity::ClockUnixSeconds;
    const auto* contract=vj_compiler_host_contract(identity);VJ_TEST_REQUIRE(contract);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    const auto capture_shape=reference ? 2u : 0u;
    const auto closure_shape=reference ? 3u : 1u;
    const auto capture_scalar=reference ? VJ_CPP_SCALAR_STRING : VJ_CPP_SCALAR_INT;
    tables.function_signatures_={*graph->identity(1),*graph->identity(closure_shape),*graph->identity(1)};
    tables.function_results_={*graph->identity(0),*graph->identity(capture_shape),*graph->identity(0)};
    tables.function_names_={"indirectClock","capturedClosure","directClock"};tables.functions_.resize(3);
    tables.host_signatures_={{static_cast<unsigned>(identity),1}};
    tables.captures_={{.source_local_slot=0,.target_local_slot=0,.scalar_type=capture_scalar,
        .mode=shared ? VJ_CPP_CAPTURE_SHARED_CELL : VJ_CPP_CAPTURE_VALUE}};
    tables.capture_types_={*graph->identity(capture_shape)};
    if(reference)VJ_TEST_REQUIRE(tables.literals_.append("captured-reference",error)==0);
    auto& body=tables.functions_[0];body.descriptor.value_count=7;body.descriptor.local_count=1;
    body.descriptor.result_type=VJ_CPP_SCALAR_INT;
    body.value_type_roots={*graph->identity(1),*graph->identity(0),*graph->identity(closure_shape),*graph->identity(capture_shape),*graph->identity(capture_shape),*graph->identity(0),*graph->identity(1)};
    body.local_type_roots={*graph->identity(capture_shape)};
    body.instructions={{.opcode=VJ_CPP_OPCODE_HOST_FUNCTION_ID,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,
        .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity)},
        {.opcode=VJ_CPP_OPCODE_CALL_INDIRECT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.left=0,
            .host_result_type_index=static_cast<unsigned>(contract->result)},
        {.opcode=reference ? VJ_CPP_OPCODE_STRING_CONSTANT : VJ_CPP_OPCODE_INT_CONSTANT,.result=3,.result_type=capture_scalar,.immediate=reference ? 0 : 7},
        {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=capture_scalar,.left=3,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=2,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=1,.reserved2=1}};
    // Exercise closure creation before the independent host call so the
    // direct-frame candidate control can stop at that effect boundary.
    std::rotate(body.instructions.begin(),body.instructions.begin()+2,body.instructions.end());
    body.instructions.insert(body.instructions.begin()+3,
        {.opcode=VJ_CPP_OPCODE_CALL_INDIRECT,.result=4,.result_type=capture_scalar,.left=2,
         .host_result_type_index=static_cast<unsigned>(*graph->identity(capture_shape))});
    body.instructions.insert(body.instructions.begin()+4,
        {.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=6,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=2,.target_function=2});
    body.instructions.insert(body.instructions.begin()+5,
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=5,.result_type=VJ_CPP_SCALAR_INT,.left=6,.target_function=2});
    body.blocks={{.instruction_count=8,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& closure_body=tables.functions_[1];closure_body.descriptor.value_count=1;
    closure_body.descriptor.local_count=1;closure_body.local_type_roots={*graph->identity(capture_shape)};
    closure_body.descriptor.result_type=capture_scalar;closure_body.value_type_roots={*graph->identity(capture_shape)};
    closure_body.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=0,.result_type=capture_scalar,.local_slot=0}};
    closure_body.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=capture_scalar}}};
    auto& direct_body=tables.functions_[2];direct_body.descriptor.value_count=97;
    direct_body.descriptor.result_type=VJ_CPP_SCALAR_INT;direct_body.value_type_roots.assign(97,*graph->identity(0));
    // Keep a real, non-inlinable host-effect boundary in the checked program.
    // The test stops at the first host operation and never executes the rest.
    for(std::uint32_t i=0;i<97;++i)direct_body.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=i,.result_type=VJ_CPP_SCALAR_INT,
        .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
        .host_result_type_index=static_cast<unsigned>(contract->result)});
    direct_body.blocks={{.instruction_count=97,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=96,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);
    if(!source)std::cerr<<"candidate direct fixture: "<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
    auto runtime=ComponentJobRuntime::create(program,8,4096,error);VJ_TEST_REQUIRE(runtime);
    auto proof=ComponentHostExecutor::prepare_candidate_host_bindings(program,error);VJ_TEST_REQUIRE(proof);
    VJ_TEST_REQUIRE(proof->requires_indirect_admission());
    VJ_TEST_REQUIRE(runtime->host().verify_candidate_host_bindings(proof,error));
    auto units=CheckedStorageUnitCapture::capture(*program,{},error);VJ_TEST_REQUIRE(units);
    auto canonical=CheckedStorageUnit::link(*units,error);VJ_TEST_REQUIRE(canonical);
    auto original=CheckedComponentProgram::freeze(canonical,4096,error);VJ_TEST_REQUIRE(original);
    VJ_TEST_REQUIRE(original->ensure_all_function_plans(error) && original->ensure_all_call_sites(error));
    VJ_TEST_REQUIRE(original->closure_sites().size()==1);
    auto original_runtime=ComponentJobRuntime::create(original,8,4096,error);VJ_TEST_REQUIRE(original_runtime);
    std::vector<ComponentEnvironmentStore::Capture> captures;
    auto value=ValueConstruction::create(original->shapes(),original_runtime->roots(),*graph->identity(capture_shape),error);
    VJ_TEST_REQUIRE(value);
    std::optional<VjValue> reference_value;
    if(reference) {reference_value=original_runtime->heap()->make_string(*graph->identity(capture_shape),"captured-reference",error);VJ_TEST_REQUIRE(reference_value);}
    const std::uint64_t words[]{reference ? reference_value->payload : 7u};VJ_TEST_REQUIRE(value->write({},words,error));
    if (shared) {
        auto cell=original_runtime->environments()->cell(*graph->identity(capture_shape),error);VJ_TEST_REQUIRE(cell);
        VJ_TEST_REQUIRE(original_runtime->environments()->set(*cell,*value,error));
        captures.push_back({nullptr,*cell});
    } else {
        auto owned=value->seal(error);VJ_TEST_REQUIRE(owned);
        captures.push_back({std::move(owned),{}});
    }
    auto closure=original_runtime->environments()->closure(0,std::move(captures),error);VJ_TEST_REQUIRE(closure);
    auto closure_root=ValueConstruction::create(original->shapes(),original_runtime->roots(),*graph->identity(closure_shape),error);
    VJ_TEST_REQUIRE(closure_root);
    const std::uint64_t closure_words[]{closure->payload};VJ_TEST_REQUIRE(closure_root->write({},closure_words,error));
    {
        ComponentJobScheduler::CollectionLease lease(original_runtime->scheduler());
        auto frozen=ConstructionRoots::freeze(original_runtime->roots(),error);VJ_TEST_REQUIRE(frozen);
        auto construction=original_runtime->roots()->root_source();
        auto roots=original_runtime->scheduler().root_source(&construction);
        VJ_TEST_REQUIRE(ComponentCollector::collect(*original_runtime->heap(),original_runtime->tasks().get(),
            &roots,error,original_runtime->environments().get()));
    }
    if(reference)VJ_TEST_REQUIRE(original_runtime->heap()->string(*reference_value,error)=="captured-reference");
    auto derivation=CheckedOptimizedGeneration::prepare_derived_candidate(original,4096,error);
    VJ_TEST_REQUIRE(derivation);
    auto candidate=derivation->program();
    if(!candidate)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(candidate);
    std::stop_source stopped_map;(void)stopped_map.request_stop();
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::prepare_closure_map(original,candidate,error,stopped_map.get_token()));
    VJ_TEST_REQUIRE(error=="candidate closure map cancelled");
    auto denied_index=std::make_shared<ComponentCandidateMemory>(0);
    bool index_limit=false;
    try {(void)CheckedOptimizedGeneration::prepare_closure_map(original,candidate,error,{},denied_index);}
    catch(const ComponentCandidateMemory::LimitExceeded&){index_limit=true;}
    VJ_TEST_REQUIRE(index_limit && denied_index->reserved_bytes()==0);
    auto admitted_index=std::make_shared<ComponentCandidateMemory>(1024*1024);
    std::weak_ptr<ComponentCandidateMemory> retained_index=admitted_index;
    auto mapping=CheckedOptimizedGeneration::prepare_closure_map(original,candidate,error,{},admitted_index);
    if(!mapping)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(mapping);
    VJ_TEST_REQUIRE(admitted_index->reserved_bytes()>0 && admitted_index->peak_reserved_bytes()>=admitted_index->reserved_bytes());
    admitted_index.reset();
    VJ_TEST_REQUIRE(!retained_index.expired());
    VJ_TEST_REQUIRE(derivation->matches(*mapping));
    const auto source_certificate=original->functions()[0].certificate;VJ_TEST_REQUIRE(source_certificate);
    auto source_snapshot=std::atomic_load_explicit(&source_certificate->source_body,std::memory_order_acquire);
    VJ_TEST_REQUIRE(source_snapshot);
    std::shared_ptr<const CheckedFunctionTables> foreign_source=std::make_shared<CheckedFunctionTables>(*source_snapshot);
    std::atomic_store_explicit(&source_certificate->source_body,foreign_source,std::memory_order_release);
    VJ_TEST_REQUIRE(!derivation->matches(*mapping));
    std::atomic_store_explicit(&source_certificate->source_body,source_snapshot,std::memory_order_release);
    VJ_TEST_REQUIRE(derivation->matches(*mapping));
    VJ_TEST_REQUIRE(mapping->current());
    auto matched_host_proof=ComponentHostExecutor::prepare_candidate_host_bindings(candidate,error);
    VJ_TEST_REQUIRE(matched_host_proof && matched_host_proof->matches_plan_set(*mapping));
    VJ_TEST_REQUIRE(original_runtime->host().verify_candidate_host_bindings(matched_host_proof,error));
    VJ_TEST_REQUIRE(original_runtime->host().verify_candidate_generation_bindings(matched_host_proof,*mapping,error));
    VJ_TEST_REQUIRE(!runtime->host().verify_candidate_generation_bindings(matched_host_proof,*mapping,error));
    VJ_TEST_REQUIRE(candidate->closure_sites().size()==1);
    const auto& candidate_site=candidate->closure_sites()[0];
    auto caller_plan=candidate->function_plan(candidate_site.caller,error);VJ_TEST_REQUIRE(caller_plan);
    VJ_TEST_REQUIRE(mapping->original()==original.get() && mapping->original_site(*candidate,0,*caller_plan)==std::optional<std::size_t>{0});
    VJ_TEST_REQUIRE(!mapping->original_site(*original,0,*caller_plan));
    const auto target=original->closure_sites()[0].target;
    auto target_plan=candidate->function_plan(target,error);VJ_TEST_REQUIRE(target_plan);
    VJ_TEST_REQUIRE(mapping->authorizes_function_plan(*candidate,target,target_plan.get()));
    VJ_TEST_REQUIRE(!mapping->authorizes_function_plan(*candidate,target,nullptr));
    VJ_TEST_REQUIRE(!mapping->authorizes_function_plan(*original,target,target_plan.get()));
    VJ_TEST_REQUIRE(!mapping->authorizes_function_plan(*candidate,UINT32_MAX,target_plan.get()));
    VJ_TEST_REQUIRE(!mapping->authorizes_function_plan(*candidate,target,caller_plan.get()));
    VJ_TEST_REQUIRE(!mapping->original_site(*candidate,0,*target_plan));
    VJ_TEST_REQUIRE(original_runtime->environments()->verify_candidate_closure(*closure,candidate,target_plan,error));
    {
        ComponentJobFrames frames(candidate->shapes(),original_runtime->references(),4096,128,64);
        auto frame=frames.push(caller_plan->frame,error);VJ_TEST_REQUIRE(frame);
        VJ_TEST_REQUIRE(frames.bind_execution(*frame,candidate,candidate_site.caller,error));
        VJ_TEST_REQUIRE(!frames.bind_environments(original_runtime->environments(),original_runtime->roots(),error));
        VJ_TEST_REQUIRE(frames.bind_environments(original_runtime->environments(),original_runtime->roots(),error,mapping));
        auto operations=std::make_shared<ComponentJobOperations>(candidate,original_runtime->heap(),original_runtime->references(),original_runtime->roots());
        VJ_TEST_REQUIRE(frames.bind_operations(operations,error));
        bool created=false;
        for(unsigned turn=0;turn<8 && !created;++turn){
            auto boundary=frames.advance(*frame,64,error);if(!boundary)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(boundary);
            VJ_TEST_REQUIRE(boundary->action==ComponentJobFrames::Action::Effect);
            const auto opcode=caller_plan->body_owner->instructions[boundary->instruction].opcode;
            if(opcode==VJ_CPP_OPCODE_MAKE_CLOSURE){VJ_TEST_REQUIRE(boundary->instruction==candidate_site.instruction && frames.complete_closure(*frame,error));created=true;}
            else if(opcode==VJ_CPP_OPCODE_STORE_LOCAL){VJ_TEST_REQUIRE(shared && frames.complete_shared_local(*frame,error));}
            else {VJ_TEST_REQUIRE(reference && opcode==VJ_CPP_OPCODE_STRING_CONSTANT);
                const auto completion=frames.complete_allocating_kernel(*frame,error);VJ_TEST_REQUIRE(completion && *completion==ComponentJobFrames::KernelCompletion::Completed);}
        }
        VJ_TEST_REQUIRE(created);
        std::uint64_t payload=0;
        const auto closure_value=caller_plan->body_owner->instructions[candidate_site.instruction].result;
        VJ_TEST_REQUIRE(frames.with_value(*frame,closure_value,[&](auto words){if(words.size()!=1)return false;payload=words[0];return true;},error));
        std::uint64_t captured=0;VjValue captured_cell{};
        VJ_TEST_REQUIRE(original_runtime->environments()->borrow_closure(
            VjValue{VJ_VALUE_FUNCTION_ID,original_runtime->references()->value_arena,payload},
            [&](const auto& site,const auto& values,std::string&){
                if(site.target!=candidate_site.target || values.size()!=1)return false;
                if(shared){captured_cell=values[0].cell;return captured_cell.payload!=0;}
                if(values[0].words.size()!=1)return false;captured=values[0].words[0];return true;
            },error));
        if(shared)VJ_TEST_REQUIRE(original_runtime->environments()->borrow_cell(captured_cell,[&](auto words,std::string&){
            if(words.size()!=1)return false;captured=words[0];return true;},error));
        if(reference)VJ_TEST_REQUIRE(original_runtime->heap()->string(
            VjValue{VJ_VALUE_HEAP_HANDLE,original_runtime->references()->value_arena,captured},error)=="captured-reference");
        else VJ_TEST_REQUIRE(captured==7);
        // Explicitly root this direct-frame closure before collecting. The
        // direct frame is not a scheduler job; this checks closure traversal,
        // not registration of arbitrary live candidate frames.
        auto created_root=ValueConstruction::create(original->shapes(),original_runtime->roots(),*graph->identity(closure_shape),error);
        VJ_TEST_REQUIRE(created_root);
        const std::uint64_t created_words[]{payload};VJ_TEST_REQUIRE(created_root->write({},created_words,error));
        {
            ComponentJobScheduler::CollectionLease lease(original_runtime->scheduler());
            auto frozen=ConstructionRoots::freeze(original_runtime->roots(),error);VJ_TEST_REQUIRE(frozen);
            auto construction=original_runtime->roots()->root_source();
            auto roots=original_runtime->scheduler().root_source(&construction);
            VJ_TEST_REQUIRE(ComponentCollector::collect(*original_runtime->heap(),original_runtime->tasks().get(),
                &roots,error,original_runtime->environments().get()));
        }
        // A live activation retains its admitted target even after that
        // target is no longer the program's current plan.
        VJ_TEST_REQUIRE(candidate->invalidate_function_plan_if_body_shape_mismatch(target,0));
        // Existing frames retain their admitted plan after invalidation. The
        // identity match does not replace the publisher's currentness check.
        VJ_TEST_REQUIRE(mapping->authorizes_function_plan(*candidate,target,target_plan.get()));
        auto refreshed_host_proof=ComponentHostExecutor::prepare_candidate_host_bindings(candidate,error);
        VJ_TEST_REQUIRE(refreshed_host_proof && !refreshed_host_proof->matches_plan_set(*mapping));
        VJ_TEST_REQUIRE(matched_host_proof->matches_plan_set(*mapping) && !mapping->current());
        VJ_TEST_REQUIRE(!original_runtime->host().verify_candidate_generation_bindings(refreshed_host_proof,*mapping,error));
        VJ_TEST_REQUIRE(!original_runtime->host().verify_candidate_generation_bindings(matched_host_proof,*mapping,error));
        VJ_TEST_REQUIRE(!mapping->current());
        auto call=frames.advance(*frame,64,error);if(!call)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(call);
        VJ_TEST_REQUIRE(call->action==ComponentJobFrames::Action::IndirectCall);
        const auto result_value=caller_plan->body_owner->instructions[call->instruction].result;
        auto child=frames.enter_indirect_call(*frame,error);if(!child)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(child);
        bool returned=false;
        for(unsigned turn=0;turn<8 && !returned;++turn){
            auto step=frames.advance(*child,64,error);if(!step)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(step);
            if(step->action==ComponentJobFrames::Action::Effect){VJ_TEST_REQUIRE(shared && frames.complete_shared_local(*child,error));continue;}
            VJ_TEST_REQUIRE(step->action==ComponentJobFrames::Action::Return);
            VJ_TEST_REQUIRE(frames.finish_call(*child,step->result,error));returned=true;
        }
        VJ_TEST_REQUIRE(returned);
        std::uint64_t invoked=0;
        VJ_TEST_REQUIRE(frames.with_value(*frame,result_value,[&](auto words){if(words.size()!=1)return false;invoked=words[0];return true;},error));
        VJ_TEST_REQUIRE(invoked==captured);
        if(reference)VJ_TEST_REQUIRE(original_runtime->heap()->string(
            VjValue{VJ_VALUE_HEAP_HANDLE,original_runtime->references()->value_arena,invoked},error)=="captured-reference");
        const auto direct_plan=mapping->function_plan(*candidate,2);VJ_TEST_REQUIRE(direct_plan && direct_plan->target);
        VJ_TEST_REQUIRE(candidate->invalidate_function_plan_if_body_shape_mismatch(2,0));
        auto direct=frames.advance(*frame,64,error);if(!direct)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(direct);
        VJ_TEST_REQUIRE(direct->action==ComponentJobFrames::Action::ManagedCall);
        VJ_TEST_REQUIRE(direct->instruction<caller_plan->direct_indices.size());
        const auto direct_index=caller_plan->direct_indices[direct->instruction];
        VJ_TEST_REQUIRE(direct_index<candidate->direct_sites().size());
        auto direct_child=frames.enter_admitted_call(*frame,candidate->direct_sites()[direct_index].site,direct_plan->target,error);
        if(!direct_child)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(direct_child);
        auto host_boundary=frames.advance(*direct_child,64,error);if(!host_boundary)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(host_boundary);
        VJ_TEST_REQUIRE(host_boundary->action==ComponentJobFrames::Action::Effect);
        VJ_TEST_REQUIRE(frames.cancel_call(*direct_child,error));
        VJ_TEST_REQUIRE(frames.pop(*frame,error));
    }
    VJ_TEST_REQUIRE(!original_runtime->environments()->verify_candidate_closure(*closure,candidate,target_plan,error));
    VJ_TEST_REQUIRE(candidate->invalidate_function_plan_if_body_shape_mismatch(candidate_site.caller,0));
    VJ_TEST_REQUIRE(!mapping->current());
    auto fresh_mapping=CheckedOptimizedGeneration::prepare_closure_map(original,candidate,error);
    VJ_TEST_REQUIRE(fresh_mapping && fresh_mapping->current());
    auto lease=CheckedOptimizedGeneration::acquire_plan_publication_lease(fresh_mapping,error);
    VJ_TEST_REQUIRE(lease);
    std::barrier invalidation_started(3);
    auto original_retirement=std::async(std::launch::async,[&]{
        invalidation_started.arrive_and_wait();
        return original->invalidate_function_plan_if_body_shape_mismatch(candidate_site.caller,0);
    });
    auto candidate_retirement=std::async(std::launch::async,[&]{
        invalidation_started.arrive_and_wait();
        return candidate->invalidate_function_plan_if_body_shape_mismatch(target,0);
    });
    invalidation_started.arrive_and_wait();
    VJ_TEST_REQUIRE(original_retirement.wait_for(std::chrono::milliseconds(20))==std::future_status::timeout);
    VJ_TEST_REQUIRE(candidate_retirement.wait_for(std::chrono::milliseconds(20))==std::future_status::timeout);
    lease.reset();
    VJ_TEST_REQUIRE(original_retirement.get() && candidate_retirement.get());
    VJ_TEST_REQUIRE(!fresh_mapping->current());
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::acquire_plan_publication_lease(fresh_mapping,error));
    // An original function without a closure creation site also belongs to
    // the candidate's source generation and must invalidate publication.
    auto all_functions_mapping=CheckedOptimizedGeneration::prepare_closure_map(original,candidate,error);
    VJ_TEST_REQUIRE(all_functions_mapping && all_functions_mapping->current());
    VJ_TEST_REQUIRE(!derivation->matches(*all_functions_mapping));
    // Model the interval after a different body is published but before a
    // stale plan is retired. Even a byte-identical copy is a different
    // published body authority. No execution occurs during this control.
    const auto certificate=original->functions()[target].certificate;VJ_TEST_REQUIRE(certificate);
    auto original_body=std::atomic_load_explicit(&certificate->body,std::memory_order_acquire);
    VJ_TEST_REQUIRE(original_body);
    std::shared_ptr<const CheckedFunctionTables> replacement_body=std::make_shared<CheckedFunctionTables>(*original_body);
    std::atomic_store_explicit(&certificate->body,replacement_body,std::memory_order_release);
    VJ_TEST_REQUIRE(!all_functions_mapping->current());
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::acquire_plan_publication_lease(all_functions_mapping,error));
    std::atomic_store_explicit(&certificate->body,original_body,std::memory_order_release);
    VJ_TEST_REQUIRE(all_functions_mapping->current());
    VJ_TEST_REQUIRE(original->invalidate_function_plan_if_body_shape_mismatch(target,0));
    VJ_TEST_REQUIRE(!all_functions_mapping->current());
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::acquire_plan_publication_lease(all_functions_mapping,error));
    mapping.reset();
    VJ_TEST_REQUIRE(retained_index.expired());
}
static void candidate_scheduler_publication_keeps_existing_roots(){
    {
        auto memory=std::make_shared<ComponentCandidateMemory>(4096);
        {
            CheckedComponentProgram::BlockPlan plan(0,memory);
            auto& transfers=plan.incoming.try_emplace(3,
                ComponentCandidateAllocator<ComponentTransfer>{memory}).first->second;
            transfers.push_back({1,2});
            VJ_TEST_REQUIRE(memory->reserved_bytes()>0);
        }
        VJ_TEST_REQUIRE(memory->reserved_bytes()==0);
        auto denied=std::make_shared<ComponentCandidateMemory>(0);
        bool rejected=false;
        try {
            CheckedComponentProgram::BlockPlan plan(0,denied);
            auto& transfers=plan.incoming.try_emplace(3,
                ComponentCandidateAllocator<ComponentTransfer>{denied}).first->second;
            transfers.push_back({1,2});
        }catch(const ComponentCandidateMemory::LimitExceeded&){rejected=true;}
        VJ_TEST_REQUIRE(rejected&&denied->reserved_bytes()==0);

        auto operation_memory=std::make_shared<ComponentCandidateMemory>(4096);
        {
            ComponentOperationTable operations(operation_memory);
            operations.reserve(8);
            VJ_TEST_REQUIRE(operation_memory->reserved_bytes()>0);
        }
        VJ_TEST_REQUIRE(operation_memory->reserved_bytes()==0);
        auto denied_operations=std::make_shared<ComponentCandidateMemory>(0);
        bool operation_rejected=false;
        try {
            ComponentOperationTable operations(denied_operations);
            operations.reserve(1);
        }catch(const ComponentCandidateMemory::LimitExceeded&){operation_rejected=true;}
        VJ_TEST_REQUIRE(operation_rejected&&denied_operations->reserved_bytes()==0);

        std::array<VjCppScalarCfgBlock,2> cfg_blocks{};
        cfg_blocks[0].id=0;
        cfg_blocks[0].terminator={VJ_CPP_TERMINATOR_BRANCH,0,1,0,0,0};
        cfg_blocks[1].id=1;
        cfg_blocks[1].terminator={VJ_CPP_TERMINATOR_BRANCH,0,1,0,0,0};
        const std::array<std::size_t,2> cfg_indices{0,1};
        auto denied_feedback=std::make_shared<ComponentCandidateMemory>(0);
        bool feedback_rejected=false;
        try {(void)CheckedCfgBackedges::derive(cfg_blocks,cfg_indices,0,denied_feedback);}
        catch(const ComponentCandidateMemory::LimitExceeded&){feedback_rejected=true;}
        VJ_TEST_REQUIRE(feedback_rejected&&denied_feedback->reserved_bytes()==0);
        auto feedback_memory=std::make_shared<ComponentCandidateMemory>(4096);
        {
            auto cfg_feedback=CheckedCfgBackedges::derive(cfg_blocks,cfg_indices,0,feedback_memory);
            VJ_TEST_REQUIRE(feedback_memory->reserved_bytes()>0);
        }
        VJ_TEST_REQUIRE(feedback_memory->reserved_bytes()==0);
    }
    std::string error;auto original=counter_program();VJ_TEST_REQUIRE(original);
    {
        using Binding = CheckedPackageUnit::Binding;
        CheckedPackageId identity{};
        auto package_memory=std::make_shared<ComponentCandidateMemory>(1024*1024);
        {
            CheckedComponentProgram::CandidateVector<Binding> rows{
                ComponentCandidateAllocator<Binding>{package_memory}};
            rows.push_back({42,0});
            auto unit=CheckedPackageUnit::create_view(identity,original->source(),std::move(rows),
                error,{},package_memory);
            VJ_TEST_REQUIRE(unit && error.empty() && package_memory->reserved_bytes()>0);
            unit.reset();
        }
        VJ_TEST_REQUIRE(package_memory->reserved_bytes()==0);

        auto bounded_package_memory=std::make_shared<ComponentCandidateMemory>(sizeof(Binding));
        bool rejected=false;
        {
            CheckedComponentProgram::CandidateVector<Binding> rows{
                ComponentCandidateAllocator<Binding>{bounded_package_memory}};
            rows.push_back({42,0});
            try {
                (void)CheckedPackageUnit::create_view(identity,original->source(),std::move(rows),
                    error,{},bounded_package_memory);
            } catch(const ComponentCandidateMemory::LimitExceeded&) { rejected=true; }
            VJ_TEST_REQUIRE(rejected && bounded_package_memory->reserved_bytes()==0);
        }
        VJ_TEST_REQUIRE(bounded_package_memory->reserved_bytes()==0);

        auto shared_memory=std::make_shared<ComponentCandidateMemory>(4096);
        {
            CheckedComponentProgram::CandidateVector<std::uint8_t> flags{
                ComponentCandidateAllocator<std::uint8_t>{shared_memory}};
            VJ_TEST_REQUIRE(original->ensure_shared_locals(4,flags,error));
            VJ_TEST_REQUIRE(flags.size()==1 && shared_memory->reserved_bytes()>0);
        }
        VJ_TEST_REQUIRE(shared_memory->reserved_bytes()==0);
        auto denied_shared_memory=std::make_shared<ComponentCandidateMemory>(0);
        bool shared_rejected=false;
        try {
            CheckedComponentProgram::CandidateVector<std::uint8_t> flags{
                ComponentCandidateAllocator<std::uint8_t>{denied_shared_memory}};
            (void)original->ensure_shared_locals(4,flags,error);
        } catch(const ComponentCandidateMemory::LimitExceeded&) { shared_rejected=true; }
        VJ_TEST_REQUIRE(shared_rejected && denied_shared_memory->reserved_bytes()==0);
    }
    auto feedback=ComponentExecutionTiers::create(original,{},error);VJ_TEST_REQUIRE(feedback);
    feedback->enable_native_promotion();VJ_TEST_REQUIRE(!feedback->optimized_generation_hot());
    for(std::uint32_t i=0;i<ComponentExecutionTiers::optimized_promotion_threshold;++i)
        (void)feedback->promote_native_for_invocation(4);
    VJ_TEST_REQUIRE(feedback->optimized_generation_hot());
    feedback->retire();VJ_TEST_REQUIRE(!feedback->optimized_generation_hot());
    std::stop_source stopped;VJ_TEST_REQUIRE(stopped.request_stop());
    VJ_TEST_REQUIRE(!original->ensure_all_function_plans(error,[&]{return stopped.stop_requested();}) && error=="function plan preparation cancelled");
    VJ_TEST_REQUIRE(!original->ensure_all_call_sites(error,[&]{return stopped.stop_requested();}) && error=="call-site preparation cancelled");
    auto call_fixture=counter_program(true);VJ_TEST_REQUIRE(call_fixture);
    unsigned cancellation_checks=0;
    VJ_TEST_REQUIRE(!call_fixture->ensure_call_sites(5,error,[&]{return ++cancellation_checks>=2;}) &&
        error=="call-site preparation cancelled");
    auto runtime=ComponentJobRuntime::create(original,16,4096,error);VJ_TEST_REQUIRE(runtime);
    auto denied_proof_memory=std::make_shared<ComponentCandidateMemory>(0);
    bool derivation_limit=false;
    try {(void)CheckedOptimizedGeneration::prepare_derived_candidate(original,4096,error,{},denied_proof_memory);}
    catch(const ComponentCandidateMemory::LimitExceeded&){derivation_limit=true;}
    VJ_TEST_REQUIRE(derivation_limit && denied_proof_memory->reserved_bytes()==0);
    auto proof_memory=std::make_shared<ComponentCandidateMemory>(1024*1024);
    std::weak_ptr<ComponentCandidateMemory> retained_proof_memory=proof_memory;
    auto derivation=CheckedOptimizedGeneration::prepare_derived_candidate(original,4096,error,{},proof_memory);
    if(!derivation)std::cerr<<"candidate scheduler derivation: "<<error<<'\n';VJ_TEST_REQUIRE(derivation);
    const auto derivation_bytes=proof_memory->reserved_bytes();
    VJ_TEST_REQUIRE(derivation_bytes>0);
    bool closure_owner_limit=false;
    try {(void)CheckedOptimizedGeneration::prepare_closure_map(
        original,derivation->program(),error,{},denied_proof_memory);}
    catch(const ComponentCandidateMemory::LimitExceeded&){closure_owner_limit=true;}
    VJ_TEST_REQUIRE(closure_owner_limit && denied_proof_memory->reserved_bytes()==0);
    auto map=CheckedOptimizedGeneration::prepare_closure_map(original,derivation->program(),error,{},proof_memory);VJ_TEST_REQUIRE(map);
    const auto closure_bytes=proof_memory->reserved_bytes();
    VJ_TEST_REQUIRE(closure_bytes>derivation_bytes);
    bool module_limit=false;
    try {(void)CheckedOptimizedGeneration::prepare_module_proof(
        original,derivation->program(),runtime->module(),error,denied_proof_memory);}
    catch(const ComponentCandidateMemory::LimitExceeded&){module_limit=true;}
    VJ_TEST_REQUIRE(module_limit && denied_proof_memory->reserved_bytes()==0);
    auto module=CheckedOptimizedGeneration::prepare_module_proof(
        original,derivation->program(),runtime->module(),error,proof_memory);VJ_TEST_REQUIRE(module);
    const auto module_bytes=proof_memory->reserved_bytes();
    VJ_TEST_REQUIRE(module_bytes>closure_bytes);
    const auto remaining=1024U*1024U-module_bytes;
    void* reservation=proof_memory->allocate(remaining);
    bool shared_host_limit=false;
    try {(void)ComponentHostExecutor::prepare_candidate_host_bindings(derivation->program(),error,{},proof_memory);}
    catch(const ComponentCandidateMemory::LimitExceeded&){shared_host_limit=true;}
    VJ_TEST_REQUIRE(shared_host_limit && proof_memory->reserved_bytes()==1024U*1024U);
    proof_memory->deallocate(reservation,remaining);
    VJ_TEST_REQUIRE(proof_memory->reserved_bytes()==module_bytes);
    bool host_limit=false;
    try {(void)ComponentHostExecutor::prepare_candidate_host_bindings(derivation->program(),error,{},denied_proof_memory);}
    catch(const ComponentCandidateMemory::LimitExceeded&){host_limit=true;}
    VJ_TEST_REQUIRE(host_limit && denied_proof_memory->reserved_bytes()==0);
    auto host=ComponentHostExecutor::prepare_candidate_host_bindings(derivation->program(),error,{},proof_memory);VJ_TEST_REQUIRE(host);
    VJ_TEST_REQUIRE(proof_memory->reserved_bytes()>closure_bytes);
    proof_memory.reset();
    auto& scheduler=runtime->scheduler();
    const std::array<std::uint64_t,1> value{73};
    const std::array<std::span<const std::uint64_t>,1> arguments{value};
    auto old=scheduler.submit_synchronous_root(4,arguments,error,runtime->tiers(),runtime->operations());VJ_TEST_REQUIRE(old);
    auto foreign=ComponentHostExecutor::prepare_candidate_host_bindings(counter_program(true),error);VJ_TEST_REQUIRE(foreign);
    VJ_TEST_REQUIRE(!runtime->publish_optimized_candidate(derivation,map,module,foreign,error));
    VJ_TEST_REQUIRE(runtime->publish_optimized_candidate(derivation,map,module,host,error));
    VJ_TEST_REQUIRE(!runtime->publish_optimized_candidate(derivation,map,module,host,error));
    auto promoted=scheduler.submit_synchronous_root(4,arguments,error,runtime->tiers(),runtime->operations());
    if(!promoted)std::cerr<<"candidate root admission: "<<error<<'\n';VJ_TEST_REQUIRE(promoted);
    VJ_TEST_REQUIRE(!retained_proof_memory.expired());
    VJ_TEST_REQUIRE(original->invalidate_function_plan_if_body_shape_mismatch(4,0));
    auto fallback=scheduler.submit_synchronous_root(4,arguments,error,runtime->tiers(),runtime->operations());
    if(!fallback)std::cerr<<"candidate root fallback: "<<error<<'\n';VJ_TEST_REQUIRE(fallback);
    for(auto* expected:{&*old,&*promoted,&*fallback}){
        auto id=scheduler.pop(error);VJ_TEST_REQUIRE(id && *id==expected->id);
        auto step=scheduler.advance(*id,64,error);
        if(!step || (!step->boundary && !step->finished))std::cerr<<"candidate scheduled root advance: index="<<(expected==&*old ? 0 : expected==&*promoted ? 1 : 2)
            <<" error="<<error<<" failure="<<(step ? static_cast<unsigned>(step->failure) : UINT32_MAX)<<'\n';
        VJ_TEST_REQUIRE(step && step->failure==ComponentTaskStore::FailureKind::None);
        if(step->boundary)
            VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Return && scheduler.finish(*id,error));
        else VJ_TEST_REQUIRE(step->finished);
        VJ_TEST_REQUIRE(expected->synchronous_result && expected->synchronous_result->size()==1 &&
            expected->synchronous_result->front()==73);
    }
    VJ_TEST_REQUIRE(!runtime->publish_optimized_candidate(derivation,map,module,host,error));
    map.reset();
    host.reset();
    derivation.reset();
    // The module proof also pins the candidate, whose units retain the budget.
    VJ_TEST_REQUIRE(!retained_proof_memory.expired());
    module.reset();
    VJ_TEST_REQUIRE(retained_proof_memory.expired());
    auto background_program=counter_program();VJ_TEST_REQUIRE(background_program);
    auto background=ComponentJobRuntime::create(background_program,16,4096,error);VJ_TEST_REQUIRE(background);
    background->tiers()->enable_native_promotion();
    for(std::uint32_t i=0;i<ComponentExecutionTiers::optimized_promotion_threshold;++i)
        (void)background->tiers()->promote_native_for_invocation(4);
    VJ_TEST_REQUIRE(background->start_candidate_work(error));
    VJ_TEST_REQUIRE(!background->start_candidate_work(error));
    auto stopped_program=counter_program();VJ_TEST_REQUIRE(stopped_program);
    auto stopping=ComponentJobRuntime::create(stopped_program,16,4096,error);VJ_TEST_REQUIRE(stopping);
    stopping->tiers()->enable_native_promotion();
    for(std::uint32_t i=0;i<ComponentExecutionTiers::optimized_promotion_threshold;++i)
        (void)stopping->tiers()->promote_native_for_invocation(4);
    VJ_TEST_REQUIRE(!stopping->start_candidate_work(error) && error=="candidate compiler capacity is busy");
    bool installed=false;
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(60);
    while(!installed && std::chrono::steady_clock::now()<deadline){
        installed=background->poll_candidate_work(error);
        if(!installed && !error.empty())std::cerr<<"background candidate: "<<error<<'\n';
        VJ_TEST_REQUIRE(error.empty());
        if(!installed)std::this_thread::yield();
    }
    VJ_TEST_REQUIRE(installed);
    const auto before_invalidation=background_program->candidate_retry_epoch();
    VJ_TEST_REQUIRE(background_program->invalidate_function_plan_if_body_shape_mismatch(4,0));
    VJ_TEST_REQUIRE(background_program->candidate_retry_epoch()>before_invalidation);
    auto restored_root=background->scheduler().submit_synchronous_root(4,arguments,error,
        background->tiers(),background->operations());VJ_TEST_REQUIRE(restored_root);
    auto restored_id=background->scheduler().pop(error);VJ_TEST_REQUIRE(restored_id);
    auto restored_step=background->scheduler().advance(*restored_id,64,error);
    VJ_TEST_REQUIRE(restored_step && restored_step->failure==ComponentTaskStore::FailureKind::None);
    if(restored_step->boundary)
        VJ_TEST_REQUIRE(restored_step->boundary->action==ComponentJobFrames::Action::Return && background->scheduler().finish(*restored_id,error));
    else VJ_TEST_REQUIRE(restored_step->finished);
    VJ_TEST_REQUIRE(restored_root->synchronous_result && restored_root->synchronous_result->at(0)==73);
    VJ_TEST_REQUIRE(background->start_candidate_work(error));
    VJ_TEST_REQUIRE(!background->start_candidate_work(error));
    bool reinstalled=false;
    const auto retry_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(60);
    while(!reinstalled && std::chrono::steady_clock::now()<retry_deadline){
        reinstalled=background->poll_candidate_work(error);
        if(!reinstalled && !error.empty())std::cerr<<"background candidate retry: "<<error<<'\n';
        VJ_TEST_REQUIRE(error.empty());
        if(!reinstalled)std::this_thread::yield();
    }
    VJ_TEST_REQUIRE(reinstalled);
    auto retried_root=background->scheduler().submit_synchronous_root(4,arguments,error,
        background->tiers(),background->operations());VJ_TEST_REQUIRE(retried_root);
    auto retried_id=background->scheduler().pop(error);VJ_TEST_REQUIRE(retried_id);
    auto retried_step=background->scheduler().advance(*retried_id,64,error);
    VJ_TEST_REQUIRE(retried_step && retried_step->failure==ComponentTaskStore::FailureKind::None);
    if(retried_step->boundary)
        VJ_TEST_REQUIRE(retried_step->boundary->action==ComponentJobFrames::Action::Return && background->scheduler().finish(*retried_id,error));
    else VJ_TEST_REQUIRE(retried_step->finished);
    VJ_TEST_REQUIRE(retried_root->synchronous_result && retried_root->synchronous_result->at(0)==73);
    background->stop_candidate_work();
    VJ_TEST_REQUIRE(!background->start_candidate_work(error));
    VJ_TEST_REQUIRE(stopped_program->ensure_all_function_plans(error));
    VJ_TEST_REQUIRE(stopped_program->ensure_all_call_sites(error));
    fail_after=0;
    const bool pressure_started=stopping->start_candidate_work(error);
    const bool pressure_injected=fail_after<0;
    fail_after=-1;
    VJ_TEST_REQUIRE(!pressure_started && pressure_injected && error=="candidate compiler submission out of memory");
    VJ_TEST_REQUIRE(!stopping->start_candidate_work(error));
    std::this_thread::sleep_for(ComponentCandidateRetry::pressure_delay);
    VJ_TEST_REQUIRE(stopping->start_candidate_work(error));
    stopping->stop_candidate_work();
    VJ_TEST_REQUIRE(!stopping->start_candidate_work(error));
    auto survivor=stopping->scheduler().submit_synchronous_root(4,arguments,error,stopping->tiers(),stopping->operations());VJ_TEST_REQUIRE(survivor);
    auto survivor_id=stopping->scheduler().pop(error);VJ_TEST_REQUIRE(survivor_id);
    auto survivor_step=stopping->scheduler().advance(*survivor_id,64,error);
    VJ_TEST_REQUIRE(survivor_step && survivor_step->failure==ComponentTaskStore::FailureKind::None);
    if(survivor_step->boundary)
        VJ_TEST_REQUIRE(survivor_step->boundary->action==ComponentJobFrames::Action::Return && stopping->scheduler().finish(*survivor_id,error));
    else VJ_TEST_REQUIRE(survivor_step->finished);
    VJ_TEST_REQUIRE(survivor->synchronous_result && survivor->synchronous_result->at(0)==73);
    background.reset();
    stopping.reset();
    auto worker_program=counter_program();VJ_TEST_REQUIRE(worker_program);
    VJ_TEST_REQUIRE(worker_program->ensure_all_function_plans(error));
    VJ_TEST_REQUIRE(worker_program->ensure_all_call_sites(error));
    auto worker_runtime=ComponentJobRuntime::create(worker_program,16,4096,error);VJ_TEST_REQUIRE(worker_runtime);
    worker_runtime->tiers()->enable_native_promotion();
    for(std::uint32_t i=0;i<ComponentExecutionTiers::optimized_promotion_threshold;++i)
        (void)worker_runtime->tiers()->promote_native_for_invocation(4);
    fail_compiler_worker_allocation.store(true);
    VJ_TEST_REQUIRE(worker_runtime->start_candidate_work(error));
    const auto pressure_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(60);
    while(error.empty() && std::chrono::steady_clock::now()<pressure_deadline){
        VJ_TEST_REQUIRE(!worker_runtime->poll_candidate_work(error));
        if(error.empty())std::this_thread::yield();
    }
    VJ_TEST_REQUIRE(!fail_compiler_worker_allocation.load() && error=="candidate compiler out of memory");
    VJ_TEST_REQUIRE(!worker_runtime->start_candidate_work(error));
    std::this_thread::sleep_for(ComponentCandidateRetry::pressure_delay);
    VJ_TEST_REQUIRE(worker_runtime->start_candidate_work(error));
    worker_runtime->stop_candidate_work();
    auto worker_survivor=worker_runtime->scheduler().submit_synchronous_root(4,arguments,error,
        worker_runtime->tiers(),worker_runtime->operations());VJ_TEST_REQUIRE(worker_survivor);
    auto worker_id=worker_runtime->scheduler().pop(error);VJ_TEST_REQUIRE(worker_id);
    auto worker_step=worker_runtime->scheduler().advance(*worker_id,64,error);
    VJ_TEST_REQUIRE(worker_step && worker_step->failure==ComponentTaskStore::FailureKind::None);
    if(worker_step->boundary)
        VJ_TEST_REQUIRE(worker_step->boundary->action==ComponentJobFrames::Action::Return && worker_runtime->scheduler().finish(*worker_id,error));
    else VJ_TEST_REQUIRE(worker_step->finished);
    VJ_TEST_REQUIRE(worker_survivor->synchronous_result && worker_survivor->synchronous_result->at(0)==73);
}
static void host_effect_keeps_pinned_plan_after_invalidation(){
    std::string error;auto program=native_parameter_call_program(true);
    auto runtime=ComponentJobRuntime::create(program,16,4096,error);VJ_TEST_REQUIRE(runtime);
    auto host_proof=ComponentHostExecutor::prepare_candidate_host_bindings(program,error);VJ_TEST_REQUIRE(host_proof);
    VJ_TEST_REQUIRE(runtime->host().verify_candidate_host_bindings(host_proof,error));
    auto foreign_proof=ComponentHostExecutor::prepare_candidate_host_bindings(counter_program(true),error);VJ_TEST_REQUIRE(foreign_proof);
    VJ_TEST_REQUIRE(!runtime->host().verify_candidate_host_bindings(foreign_proof,error));
    auto units=CheckedStorageUnitCapture::capture(*program,{},error);VJ_TEST_REQUIRE(units);
    auto canonical=CheckedStorageUnit::link(*units,error);VJ_TEST_REQUIRE(canonical);
    auto original=CheckedComponentProgram::freeze(canonical,4096,error);VJ_TEST_REQUIRE(original);
    auto optimized=CheckedOptimizedGeneration::derive_for_shared_runtime(original,4096,error);
    if(!optimized)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(optimized);
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_host_catalogs(*original,*optimized,error));
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::identical_host_catalogs(*program,*counter_program(true),error));
    auto original_runtime=ComponentJobRuntime::create(original,16,4096,error);VJ_TEST_REQUIRE(original_runtime);
    std::string background_proof_error;
    auto background_proof=std::async(std::launch::async,[&] {
        return ComponentHostExecutor::prepare_candidate_host_bindings(optimized,background_proof_error);
    });
    auto optimized_proof=background_proof.get();
    if(!optimized_proof)std::cerr<<background_proof_error<<'\n';VJ_TEST_REQUIRE(optimized_proof);
    VJ_TEST_REQUIRE(original_runtime->host().verify_candidate_host_bindings(optimized_proof,error));
    ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),16,4096,128,
        runtime->environments(),runtime->roots(),runtime->module());
    const std::array<std::uint64_t,1> input{7};
    const std::array<std::span<const std::uint64_t>,1> args{input};
    auto submitted=scheduler.submit_synchronous_root(1,args,error,{},runtime->operations());VJ_TEST_REQUIRE(submitted);
    bool completed=false,finished=false;
    for(unsigned turn=0;turn<16 && !finished;++turn){
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        auto step=scheduler.advance(*job,1,error);VJ_TEST_REQUIRE(step && step->boundary);
        if(step->boundary->action==ComponentJobFrames::Action::Effect){
            const auto plan=scheduler.plan_for_turn(*job,error);VJ_TEST_REQUIRE(plan);
            VJ_TEST_REQUIRE(program->invalidate_function_plan_if_body_shape_mismatch(1,0));
            VJ_TEST_REQUIRE(scheduler.complete_effect(*job,[&](const auto& instruction,const auto& body,auto& access,std::string& detail){
                const auto foreign=instruction;std::string rejected;bool published=false;
                VJ_TEST_REQUIRE(!runtime->host().complete_job_effect(1,foreign,body,*plan,access,
                    [&](std::uint32_t,std::span<const std::uint64_t>,std::string&){published=true;return true;},
                    [&](auto effect,std::string& e){return effect(e);},rejected));
                VJ_TEST_REQUIRE(!published && rejected=="job host completion instruction is outside its pinned body");
                // Model a retained body whose host at this instruction offset
                // differs from the original executor's cached host site.
                auto moved_body=std::make_shared<CheckedFunctionTables>(body);
                const auto offset=static_cast<std::size_t>(&instruction-body.instructions.data());
                moved_body->instructions[offset].host_function_ordinal=
                    static_cast<unsigned>(VJCompilerHostIdentity::ClockUnixMilliseconds);
                CheckedComponentProgram::FunctionPlan moved_plan{};
                moved_plan.body_owner=moved_body;moved_plan.frame=plan->frame;
                std::uint64_t milliseconds=0;
                VJ_TEST_REQUIRE(runtime->host().complete_job_effect(1,moved_body->instructions[offset],
                    *moved_body,moved_plan,access,
                    [&](std::uint32_t,std::span<const std::uint64_t> words,std::string&){
                        if(words.size()!=1)return false;milliseconds=words[0];return true;
                    },[&](auto effect,std::string& e){return effect(e);},rejected));
                VJ_TEST_REQUIRE(milliseconds>1000000000000ULL);
                moved_body->instructions[offset].host_function_ordinal=
                    static_cast<unsigned>(VJCompilerHostIdentity::ClockMonotonicMilliseconds);
                published=false;
                VJ_TEST_REQUIRE(!runtime->host().complete_job_effect(1,moved_body->instructions[offset],
                    *moved_body,moved_plan,access,
                    [&](std::uint32_t,std::span<const std::uint64_t>,std::string&){published=true;return true;},
                    [&](auto effect,std::string& e){return effect(e);},rejected));
                VJ_TEST_REQUIRE(!published);
                return runtime->host().complete_job_effect(1,instruction,body,*plan,access,
                    [&](std::uint32_t result,std::span<const std::uint64_t> words,std::string& e){return access.publish(result,words,e);},
                    [&](auto effect,std::string& e){return effect(e);},detail);
            },error));
            completed=true;
            step=scheduler.advance(*job,8,error);VJ_TEST_REQUIRE(step && step->boundary);
        }
        if(step->boundary->action==ComponentJobFrames::Action::Return){
            VJ_TEST_REQUIRE(scheduler.finish(*job,error));finished=true;
        }else VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);
    }
    VJ_TEST_REQUIRE(completed && finished && submitted->synchronous_result && submitted->synchronous_result->size()==1);
    VJ_TEST_REQUIRE(scheduler.shutdown(error));
}
static void borrowed_host_boundary_uses_one_owned_effect(){
    struct CountingClock final : ComponentInlineHost {
        unsigned calls=0;
        ComponentInlineHostResult try_execute_inline(std::uint32_t,const VjCppScalarCfgInstruction& instruction,
            const CheckedFunctionTables&,const ComponentOperationPlan&,const CheckedComponentProgram::FunctionPlan&,ComponentValueAccess& access,std::string& error) override {
            VJ_TEST_REQUIRE(instruction.host_function_ordinal==static_cast<unsigned>(VJCompilerHostIdentity::ClockUnixSeconds));
            ++calls;
            return access.publish_scalar(instruction.result,77,error)
                ? ComponentInlineHostResult::Completed : ComponentInlineHostResult::Failed;
        }
    } host;
    std::string error;auto program=native_parameter_call_program(true);
    auto runtime=ComponentJobRuntime::create(program,32,4096,error);VJ_TEST_REQUIRE(runtime);
    const auto tiers=runtime->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
    for(std::uint32_t n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n){
        (void)tiers->promote_native_for_invocation(0);(void)tiers->promote_native_for_invocation(1);
    }
    const auto file=std::unique_ptr<std::FILE,decltype(&std::fclose)>(std::tmpfile(),std::fclose);
    VJ_TEST_REQUIRE(file);
    ComponentCostProfile profile(file.get(),attribution_test_clock,1);
    profile.bind(program->source()->function_names());
    ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),32,4096,128,
        runtime->environments(),runtime->roots(),runtime->module(),&host,&profile);
    const std::array<std::span<const std::uint64_t>,0> arguments{};
    for(unsigned call=0;call<9;++call){
        auto submitted=scheduler.submit_synchronous_root(0,arguments,error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
        bool finished=false;
        for(unsigned turn=0;turn<32 && !finished;++turn){
            auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
            auto step=scheduler.advance(*job,128,error);VJ_TEST_REQUIRE(step && error.empty());
            finished=step->finished;
            if(step->boundary && step->boundary->action==ComponentJobFrames::Action::Return){
                auto completion=scheduler.finish(*job,error);
                VJ_TEST_REQUIRE(completion && *completion==ComponentTaskStore::FailureKind::None);
                finished=true;
            }
        }
        VJ_TEST_REQUIRE(finished && host.calls==call+1 && submitted->synchronous_result &&
            submitted->synchronous_result->size()==1 && submitted->synchronous_result->at(0)==77);
    }
    profile.close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
    std::string report;char buffer[4096];
    while(const auto count=std::fread(buffer,1,sizeof(buffer),file.get()))report.append(buffer,count);
    VJ_TEST_REQUIRE(!std::ferror(file.get()));
#if defined(__x86_64__)
    VJ_TEST_REQUIRE(report.find("\"nativeMachineHandoffReasons\":{}")!=std::string::npos);
    VJ_TEST_REQUIRE(report.find("\"nativeMachineHelperEntriesByFunction\":{\"1:1\":9}")!=std::string::npos);
#endif

}
static void borrowed_host_decline_failure_and_exception_keep_one_owner() {
#if defined(__x86_64__)
    for (unsigned mode=0; mode<4; ++mode) {
        struct Host final : ComponentInlineHost {
            unsigned mode=0,attempts=0,commits=0;
            ComponentInlineHostResult try_execute_inline(std::uint32_t,
                const VjCppScalarCfgInstruction& instruction, const CheckedFunctionTables&,
                const ComponentOperationPlan&, const CheckedComponentProgram::FunctionPlan&, ComponentValueAccess& access, std::string& error) override {
                ++attempts;
                if (mode==0 && attempts==1) { error.clear(); return ComponentInlineHostResult::Unsupported; }
                if (mode==1) { error.clear(); return ComponentInlineHostResult::Unsupported; }
                if (mode==2) { error="injected borrowed host failure"; return ComponentInlineHostResult::Failed; }
                if (mode==3) throw std::runtime_error("injected borrowed host exception");
                if (!access.publish_scalar(instruction.result,77,error)) return ComponentInlineHostResult::Failed;
                ++commits; return ComponentInlineHostResult::Completed;
            }
        } host; host.mode=mode;
        std::string error;auto program=native_parameter_call_program(true);
        auto runtime=ComponentJobRuntime::create(program,16,4096,error);VJ_TEST_REQUIRE(runtime);
        const auto tiers=runtime->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
        for(unsigned fn=0;fn<2;++fn)for(unsigned n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)
            (void)tiers->promote_native_for_invocation(fn);
        std::unique_ptr<std::FILE,decltype(&std::fclose)> file(std::tmpfile(),&std::fclose);VJ_TEST_REQUIRE(file);
        ComponentCostProfile profile(file.get(),attribution_test_clock,1);profile.bind(program->source()->function_names());
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),16,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),&host,&profile);
        auto submitted=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        auto step=scheduler.advance(*job,128,error);VJ_TEST_REQUIRE(step);
        unsigned effects=0;
        if(mode>=2){
            VJ_TEST_REQUIRE(!step->boundary && step->failure==ComponentTaskStore::FailureKind::Execution);
            VJ_TEST_REQUIRE(host.attempts==1 && host.commits==0 && submitted->synchronous_result->empty());
            VJ_TEST_REQUIRE(error.find(mode==2?"injected borrowed host failure":"injected borrowed host exception")!=std::string::npos);
        } else {
            VJ_TEST_REQUIRE(step->boundary);
            if(mode==1){
                VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Effect);
                VJ_TEST_REQUIRE(scheduler.complete_effect(*job,[&](const auto& instruction,const auto&,auto& access,std::string& detail){
                    ++effects;return access.publish_scalar(instruction.result,99,detail);
                },error));
                step=scheduler.advance(*job,128,error);VJ_TEST_REQUIRE(step && step->boundary);
            }
            VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Return && scheduler.finish(*job,error));
            VJ_TEST_REQUIRE(submitted->synchronous_result->at(0)==(mode==1?99u:77u));
            VJ_TEST_REQUIRE(host.commits==(mode==0?1u:0u) && effects==(mode==1?1u:0u));
            if(mode==0)VJ_TEST_REQUIRE(host.attempts==2);
        }
        const bool closed=scheduler.shutdown(error);
        if(!closed)std::cerr<<"borrowed host mode="<<mode<<" shutdown: "<<error<<'\n';
        VJ_TEST_REQUIRE(closed);
        profile.close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
        std::string report;char bytes[4096];while(auto n=std::fread(bytes,1,sizeof(bytes),file.get()))report.append(bytes,n);
        VJ_TEST_REQUIRE(report.find("\"nativeMachineHelperEntriesByFunction\":{\"1:1\":1}")!=std::string::npos);
    }
#endif
}
static void borrowed_host_managed_result_survives_quiescent_collection() {
#if defined(__x86_64__)
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_FUNCTION,{0})},{1},error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_names_={"main","newId"};tables.functions_.resize(2);
    tables.function_signatures_={*graph->identity(1),*graph->identity(1)};
    tables.function_results_={*graph->identity(0),*graph->identity(0)};
    auto& caller=tables.functions_[0];caller.descriptor.value_count=2;caller.descriptor.result_type=VJ_CPP_SCALAR_STRING;
    caller.value_type_roots={*graph->identity(1),*graph->identity(0)};
    caller.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=1,.target_function=1},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=1,.result_type=VJ_CPP_SCALAR_STRING,.left=0,.target_function=1}};
    caller.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_STRING}}};
    const auto identity=VJCompilerHostIdentity::CryptoUuid;const auto* contract=vj_compiler_host_contract(identity);VJ_TEST_REQUIRE(contract);
    tables.host_signatures_={{static_cast<unsigned>(identity),1}};
    auto& child=tables.functions_[1];child.descriptor.value_count=2;child.descriptor.result_type=VJ_CPP_SCALAR_STRING;
    child.value_type_roots={*graph->identity(0),*graph->identity(0)};
    child.instructions={{.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=0,.result_type=VJ_CPP_SCALAR_STRING,
        .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
        .host_result_type_index=static_cast<unsigned>(contract->result)}};
    // The next real host instruction forces a budget yield after the first
    // publication, while its returned String remains live in the child.
    child.instructions.push_back(child.instructions.front());child.instructions.back().result=1;
    child.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_STRING}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
    auto runtime=ComponentJobRuntime::create(program,8,4096,error);VJ_TEST_REQUIRE(runtime);
    const auto tiers=runtime->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
    for(unsigned fn=0;fn<2;++fn)for(unsigned n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)
        (void)tiers->promote_native_for_invocation(fn);
    std::unique_ptr<std::FILE,decltype(&std::fclose)> file(std::tmpfile(),&std::fclose);VJ_TEST_REQUIRE(file);
    ComponentCostProfile profile(file.get(),attribution_test_clock,1);profile.bind(source->function_names());
    ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
        runtime->environments(),runtime->roots(),runtime->module(),&runtime->host(),&profile);
    auto submitted=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
    auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
    auto step=scheduler.advance(*job,3,error);
    if(!step || !step->boundary || step->boundary->action!=ComponentJobFrames::Action::Yield)
        std::cerr<<"borrowed managed host quantum: "<<error<<" action="<<(step && step->boundary?static_cast<unsigned>(step->boundary->action):UINT32_MAX)<<'\n';
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Yield);
    { ComponentJobScheduler::CollectionLease lease(scheduler);auto roots=scheduler.root_source();
        VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error)); }
    job=scheduler.pop(error);VJ_TEST_REQUIRE(job);step=scheduler.advance(*job,128,error);
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return && scheduler.finish(*job,error));
    VJ_TEST_REQUIRE(submitted->synchronous_result->size()==1);
    const VjValue value{VJ_VALUE_HEAP_HANDLE,runtime->heap()->arena_id(),submitted->synchronous_result->at(0)};
    const auto text=runtime->heap()->string(value,error);VJ_TEST_REQUIRE(text && text->size()==36);
    profile.close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
    std::string report;char bytes[4096];while(auto n=std::fread(bytes,1,sizeof(bytes),file.get()))report.append(bytes,n);
    VJ_TEST_REQUIRE(report.find("\"nativeMachineHandoffReasons\":{}")!=std::string::npos);
    VJ_TEST_REQUIRE(report.find("\"nativeMachineHelperEntriesByFunction\":{\"1:1\":1}")!=std::string::npos);
#endif
}
static std::shared_ptr<const CheckedComponentProgram> rooted_array_allocation_program(bool asynchronous=false){
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_ARRAY,{0}),fixture::node(IR_TYPE_FUNCTION,{2,0}),
        fixture::node(IR_TYPE_TASK,{2}),fixture::node(IR_TYPE_FUNCTION,{4,0}),
        fixture::node(IR_TYPE_VOID),fixture::node(IR_TYPE_FUNCTION,{6})},{2,3,4,5,0,1,6,7},error);VJ_TEST_REQUIRE(graph);
    auto layouts=CheckedAggregateLayoutPlan::capture(*graph,error);VJ_TEST_REQUIRE(layouts);
    const auto array_layout=layouts->layout(2);VJ_TEST_REQUIRE(array_layout);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_signatures_={*graph->identity(7),*graph->identity(asynchronous?5:3)};
    tables.function_results_={*graph->identity(6),*graph->identity(2)};tables.function_names_={"main","buildUpdateAppend"};tables.functions_.resize(2);
    auto& entry=tables.functions_[0];entry.descriptor.result_type=VJ_CPP_SCALAR_VOID;
    entry.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    auto& body=tables.functions_[1];body.descriptor.value_count=5;body.descriptor.local_count=1;
    body.descriptor.result_type=VJ_CPP_SCALAR_HANDLE;body.descriptor.asynchronous=asynchronous;
    body.parameters={{0,VJ_CPP_SCALAR_STRING,0}};
    body.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.result=2,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=*array_layout,.immediate=1,.call_argument_count=1},
        {.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.result=3,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=*array_layout,.immediate=3,.first_call_argument=1,.call_argument_count=3},
        {.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.result=4,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=*array_layout,.immediate=6,.first_call_argument=4,.call_argument_count=2}};
    body.call_arguments={{0},{2},{1},{0},{3},{0}};
    body.blocks={{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=4,.result_type=VJ_CPP_SCALAR_HANDLE}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);return program;
}
static void rooted_native_kernels_share_checked_publication() {
#if defined(__x86_64__)
    for (unsigned lane=0; lane<4; ++lane) for (unsigned quantum : {1u, 4096u}) {
        std::string error;
        auto record=fixture::node(IR_TYPE_STRUCT,{0,1}); record.field_names={"number","text"};
        auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_STRING),record,
            fixture::node(IR_TYPE_ARRAY,{2}),fixture::node(IR_TYPE_VOID),
            fixture::node(IR_TYPE_FUNCTION,{4}),fixture::node(IR_TYPE_FUNCTION,{2,1})},{5,6},error);
        VJ_TEST_REQUIRE(graph);
        auto layouts=CheckedAggregateLayoutPlan::capture(*graph,error);
        VJ_TEST_REQUIRE(layouts && layouts->layout(2) && layouts->layout(3));
        CheckedProgramTables tables; tables.checked_types_=*graph;
        tables.function_names_={"main","aggregateKernels"}; tables.functions_.resize(2);
        tables.function_signatures_={*graph->identity(5),*graph->identity(6)};
        tables.function_results_={*graph->identity(4),*graph->identity(2)};
        auto& entry=tables.functions_[0]; entry.descriptor.result_type=VJ_CPP_SCALAR_VOID;
        entry.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
        auto& body=tables.functions_[1]; body.descriptor.value_count=15; body.descriptor.local_count=1;
        body.descriptor.result_type=VJ_CPP_SCALAR_HANDLE; body.parameters={{0,VJ_CPP_SCALAR_STRING,0}};
        body.local_type_roots={*graph->identity(1)};
        for (unsigned type : {1u,0u,2u,0u,0u,2u,0u,3u,0u,2u,2u,0u,1u,0u,2u})
            body.value_type_roots.push_back(*graph->identity(type));
        const auto integer=[&](unsigned result,std::int64_t value){
            body.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=result,
                .result_type=VJ_CPP_SCALAR_INT,.immediate=value});
        };
        const auto aggregate=[&](bool array,unsigned result,unsigned type,unsigned operation,
                                 std::initializer_list<unsigned> operands){
            const auto first=static_cast<unsigned>(body.call_arguments.size());
            for (auto value:operands) body.call_arguments.push_back({value});
            body.instructions.push_back({.opcode=array?VJ_CPP_OPCODE_ARRAY_PRIMITIVE:VJ_CPP_OPCODE_RECORD_PRIMITIVE,
                .result=result,.result_type=type,.local_slot=*layouts->layout(array?3:2),.immediate=operation,
                .first_call_argument=first,.call_argument_count=static_cast<unsigned>(operands.size())});
        };
        integer(1,7); aggregate(false,2,VJ_CPP_SCALAR_HANDLE,1,{1,0});
        integer(3,0); integer(4,42); aggregate(false,5,VJ_CPP_SCALAR_HANDLE,3,{2,3,4});
        aggregate(false,6,VJ_CPP_SCALAR_INT,2,{5,3}); aggregate(true,7,VJ_CPP_SCALAR_HANDLE,1,{5});
        aggregate(true,8,VJ_CPP_SCALAR_INT,5,{7}); aggregate(true,9,VJ_CPP_SCALAR_HANDLE,2,{7,3});
        aggregate(false,10,VJ_CPP_SCALAR_HANDLE,4,{9}); integer(11,1);
        aggregate(false,12,VJ_CPP_SCALAR_STRING,2,{10,11});
        body.instructions.push_back({.opcode=VJ_CPP_OPCODE_ADD_INT,.result=13,.result_type=VJ_CPP_SCALAR_INT,.left=6,.right=8});
        aggregate(false,14,VJ_CPP_SCALAR_HANDLE,1,{13,12});
        body.blocks={{.instruction_count=14,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=14,.result_type=VJ_CPP_SCALAR_HANDLE}}};
        auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);
        if(!source)std::cerr<<error<<'\n'; VJ_TEST_REQUIRE(source && source->product_entry_admitted());
        auto program=CheckedComponentProgram::freeze(source,4096,error); VJ_TEST_REQUIRE(program);
        std::shared_ptr<const ComponentNativeImage> image;
        if(lane==2){auto emitted=ComponentBaselineCode::emit_image(program,error);VJ_TEST_REQUIRE(emitted);
            image=std::make_shared<ComponentNativeImage>(std::move(*emitted));}
        auto runtime=ComponentJobRuntime::create(program,8,4096,error,{},stdout,{},nullptr,nullptr,lane==2,image);
        VJ_TEST_REQUIRE(runtime); const auto tiers=runtime->tiers();
        if(lane){VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
            for(unsigned i=0;i<=(lane==3?ComponentExecutionTiers::trace_promotion_threshold:
                ComponentExecutionTiers::native_promotion_threshold);++i)(void)tiers->promote_native_for_invocation(1);
            if(lane==3)VJ_TEST_REQUIRE(tiers->prepare_trace(1,error));}
        std::unique_ptr<std::FILE,decltype(&std::fclose)> file(std::tmpfile(),&std::fclose); VJ_TEST_REQUIRE(file);
        auto profile=std::make_unique<ComponentCostProfile>(file.get(),+[]() noexcept -> std::uint64_t{return 0;});
        profile->bind(source->function_names(),source->entry_function());
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),nullptr,profile.get());
        auto payload=runtime->heap()->make_string(*graph->identity(1),"rooted payload",error);VJ_TEST_REQUIRE(payload);
        const std::array<std::uint64_t,1> input{payload->payload};const std::array<std::span<const std::uint64_t>,1> arguments{input};
        auto submitted=scheduler.submit_synchronous_root(1,arguments,error,tiers,runtime->operations()); VJ_TEST_REQUIRE(submitted);
        auto job=scheduler.pop(error); bool returned=false;
        for(unsigned turn=0;turn<32 && !returned;++turn){
            VJ_TEST_REQUIRE(job); auto step=scheduler.advance(*job,quantum,error);
            if(!step)std::cerr<<error<<'\n'; VJ_TEST_REQUIRE(step && step->boundary && step->boundary->steps<=quantum);
            if(step->boundary->action==ComponentJobFrames::Action::Return){VJ_TEST_REQUIRE(scheduler.finish(*job,error));returned=true;}
            else if(step->boundary->action==ComponentJobFrames::Action::Effect)
                VJ_TEST_REQUIRE(lane==0 && scheduler.complete_allocating_kernel(*job,error)==ComponentJobFrames::KernelCompletion::Completed);
            else {VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);
                {ComponentJobScheduler::CollectionLease lease(scheduler);auto roots=scheduler.root_source();
                    VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error));}
                job=scheduler.pop(error);}
        }
        VJ_TEST_REQUIRE(returned && submitted->synchronous_result->size()==2 && submitted->synchronous_result->at(0)==43);
        VJ_TEST_REQUIRE(submitted->synchronous_result->at(1)==payload->payload && runtime->heap()->string(*payload,error)=="rooted payload");
        profile->close(); VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
        std::string report;char bytes[4096];while(auto n=std::fread(bytes,1,sizeof(bytes),file.get()))report.append(bytes,n);
        const auto counter=[&](const char* name){const auto key=std::string("\"")+name+"\":";
            auto pos=report.find(key);VJ_TEST_REQUIRE(pos!=std::string::npos);unsigned long long value=0;
            VJ_TEST_REQUIRE(std::sscanf(report.c_str()+pos+key.size(),"%llu",&value)==1);return value;};
        // Admitted scalar aggregate operations use the common native helper.
        // One-step mode still checks the existing trace-budget fallback.
        // A trace entry reached after spending the one available unit also
        // hands off with Budget. The next advance checks that cursor once:
        // indices2,5,7,10,12 are checked in the one-step trace lane.
        const auto checked=lane==0?14u:(lane==3 && quantum==1?5u:0u);
        if(counter("checkedInstructions")!=checked || counter("nativeInstructions")!=14-checked)
            std::cerr<<"managed kernel lane="<<lane<<" quantum="<<quantum<<" checked="
                <<counter("checkedInstructions")<<" native="<<counter("nativeInstructions")<<'\n';
        VJ_TEST_REQUIRE(counter("checkedInstructions")==checked);
        VJ_TEST_REQUIRE(counter("nativeInstructions")==14-checked);
    }
    std::cout<<"rooted native kernels: record build/read/update/copy, array build/read/length, image and per-step GC passed\n";
#endif
}
static void rooted_native_host_declines_keep_one_effect_owner() {
#if defined(__x86_64__)
    for(bool serialized:{false,true}) {
        std::string error;
        auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_FUNCTION,{0})},{1},error);
        VJ_TEST_REQUIRE(graph);
        const auto identity=VJCompilerHostIdentity::ClockUnixSeconds;
        const auto* contract=vj_compiler_host_contract(identity);VJ_TEST_REQUIRE(contract);
        CheckedProgramTables tables;tables.checked_types_=*graph;
        tables.function_names_={"hostEffect"};tables.functions_.resize(1);
        tables.function_signatures_={*graph->identity(1)};tables.function_results_={*graph->identity(0)};
        tables.host_signatures_={{static_cast<unsigned>(identity),1}};
        auto& body=tables.functions_[0];body.descriptor.value_count=1;body.descriptor.result_type=VJ_CPP_SCALAR_INT;
        body.instructions={{.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=0,.result_type=VJ_CPP_SCALAR_INT,
            .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
            .host_result_type_index=static_cast<unsigned>(contract->result)}};
        body.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
        auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);VJ_TEST_REQUIRE(source && source->product_entry_admitted());
        auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
        std::shared_ptr<const ComponentNativeImage> image;
        if(serialized){auto emitted=ComponentBaselineCode::emit_image(program,error);VJ_TEST_REQUIRE(emitted);
            image=std::make_shared<ComponentNativeImage>(std::move(*emitted));}
        auto runtime=ComponentJobRuntime::create(program,8,4096,error,{},stdout,{},nullptr,nullptr,serialized,image);
        VJ_TEST_REQUIRE(runtime);const auto tiers=runtime->tiers();
        VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
        for(unsigned i=0;i<=ComponentExecutionTiers::native_promotion_threshold;++i)(void)tiers->promote_native_for_invocation(0);
        struct Host final:ComponentInlineHost {
            unsigned attempts=0,commits=0,declines=1;bool fail=false;
            ComponentInlineHostResult try_execute_inline(std::uint32_t,const VjCppScalarCfgInstruction& instruction,
                const CheckedFunctionTables&,const ComponentOperationPlan&,const CheckedComponentProgram::FunctionPlan&,ComponentValueAccess& access,std::string& error) override {
                ++attempts;
                if(fail){error="injected host failure";return ComponentInlineHostResult::Failed;}
                if(declines){--declines;error.clear();return ComponentInlineHostResult::Unsupported;}
                if(!access.publish_scalar(instruction.result,41+commits,error))return ComponentInlineHostResult::Failed;
                ++commits;return ComponentInlineHostResult::Completed;
            }
        } host;
        std::unique_ptr<std::FILE,decltype(&std::fclose)> file(std::tmpfile(),&std::fclose);VJ_TEST_REQUIRE(file);
        auto profile=std::make_unique<ComponentCostProfile>(file.get(),+[]() noexcept -> std::uint64_t{return 0;});
        profile->bind(source->function_names(),source->entry_function());
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),&host,profile.get());
        for(unsigned invocation=0;invocation<4;++invocation){
            if(invocation==2)host.declines=2;
            auto submitted=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
            auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);auto step=scheduler.advance(*job,8,error);VJ_TEST_REQUIRE(step && step->boundary);
            if(invocation==2){
                VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Effect && submitted->synchronous_result->empty());
                unsigned completions=0;
                VJ_TEST_REQUIRE(scheduler.complete_effect(*job,[&](const auto& instruction,const auto&,auto& access,std::string& detail){
                    ++completions;return access.publish_scalar(instruction.result,99,detail);
                },error));
                VJ_TEST_REQUIRE(completions==1);step=scheduler.advance(*job,8,error);VJ_TEST_REQUIRE(step && step->boundary);
            }
            VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Return && scheduler.finish(*job,error));
            VJ_TEST_REQUIRE(submitted->synchronous_result->at(0)==(invocation==2?99u:41u+(invocation==3?2u:invocation)));
        }
        VJ_TEST_REQUIRE(host.commits==3 && host.attempts==6);
        host.declines=2;
        auto cancelled=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());VJ_TEST_REQUIRE(cancelled);
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);auto step=scheduler.advance(*job,8,error);
        VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Effect);
        VJ_TEST_REQUIRE(scheduler.cancel(*job,error) && cancelled->synchronous_result->empty());
        bool replayed=false;
        VJ_TEST_REQUIRE(!scheduler.complete_effect(*job,[&](const auto&,const auto&,auto&,std::string&){replayed=true;return true;},error));
        VJ_TEST_REQUIRE(!replayed && host.commits==3);
        host.fail=true;
        auto failed=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());VJ_TEST_REQUIRE(failed);
        job=scheduler.pop(error);VJ_TEST_REQUIRE(job);step=scheduler.advance(*job,8,error);
        VJ_TEST_REQUIRE(step && !step->boundary && step->failure==ComponentTaskStore::FailureKind::Execution);
        VJ_TEST_REQUIRE(failed->synchronous_result->empty() && host.commits==3 && host.attempts==9);
        profile->close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
        std::string report;char bytes[4096];while(auto n=std::fread(bytes,1,sizeof(bytes),file.get()))report.append(bytes,n);
        const auto counter=[&](const char* name){const auto key=std::string("\"")+name+"\":";auto pos=report.find(key);
            VJ_TEST_REQUIRE(pos!=std::string::npos);unsigned long long value=0;
            VJ_TEST_REQUIRE(std::sscanf(report.c_str()+pos+key.size(),"%llu",&value)==1);return value;};
        VJ_TEST_REQUIRE(counter("checkedInstructions")==3 && counter("nativeInstructions")==3);
    }
    std::cout<<"rooted host: retryable decline, single Effect completion, next native activation, cancel and terminal failure passed\n";
#endif
}
static void rooted_globals_keep_package_roots_and_committed_stores() {
#if defined(__x86_64__)
    for(unsigned lane=0;lane<3;++lane)for(unsigned quantum:{1u,4096u}){
        std::string error;
        auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_VOID),
            fixture::node(IR_TYPE_FUNCTION,{1}),fixture::node(IR_TYPE_FUNCTION,{0,0}),
            fixture::node(IR_TYPE_FUNCTION,{0})},{2,3,4},error);VJ_TEST_REQUIRE(graph);
        CheckedProgramTables tables;tables.checked_types_=*graph;
        tables.function_names_={"main","writeValue","readValue","peerWrite","peerRead"};tables.functions_.resize(5);
        tables.function_signatures_={*graph->identity(2),*graph->identity(3),*graph->identity(4),*graph->identity(3),*graph->identity(4)};
        tables.function_results_={*graph->identity(1),*graph->identity(0),*graph->identity(0),*graph->identity(0),*graph->identity(0)};
        CheckedPackageId primary{},peer{};primary.digest[0]=31;peer.digest[0]=47;
        tables.global_types_={*graph->identity(0),*graph->identity(0)};
        tables.globals_={{VJ_CPP_SCALAR_STRING,0,{}},{VJ_CPP_SCALAR_STRING,0,{}}};
        tables.global_bindings_={{{primary,0},CheckedGlobalRole::Definition},{{peer,0},CheckedGlobalRole::Definition}};
        auto& main=tables.functions_[0];main.descriptor.result_type=VJ_CPP_SCALAR_VOID;
        main.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
        for(unsigned fn=1;fn<5;++fn){
            auto& body=tables.functions_[fn];const bool write=fn==1 || fn==3;const unsigned global=fn>=3?1u:0u;
            body.descriptor.value_count=write?2u:1u;body.descriptor.local_count=write?1u:0u;body.descriptor.result_type=VJ_CPP_SCALAR_STRING;
            body.value_type_roots.resize(body.descriptor.value_count,*graph->identity(0));
            if(write){body.parameters={{0,VJ_CPP_SCALAR_STRING,0}};body.local_type_roots={*graph->identity(0)};
                body.instructions.push_back({.opcode=VJ_CPP_OPCODE_STORE_GLOBAL,.result=UINT32_MAX,
                    .result_type=VJ_CPP_SCALAR_STRING,.left=0,.local_slot=global});}
            body.instructions.push_back({.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL,.result=write?1u:0u,
                .result_type=VJ_CPP_SCALAR_STRING,.local_slot=global});
            body.blocks={{.instruction_count=static_cast<unsigned>(body.instructions.size()),
                .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=write?1u:0u,.result_type=VJ_CPP_SCALAR_STRING}}};
        }
        auto metadata=std::make_shared<CheckedLinkedProgramMetadata>();
        VJ_TEST_REQUIRE(metadata->add_package(primary,error) && metadata->add_package(peer,error));
        for(unsigned i=0;i<3;++i)VJ_TEST_REQUIRE(metadata->add_body({primary,i},error));
        for(unsigned i=0;i<2;++i)VJ_TEST_REQUIRE(metadata->add_body({peer,i},error));
        metadata->set_primary_package(primary,3);
        auto source=CheckedSourceProgram::publish_tables(std::move(tables),error,nullptr,
            CheckedSourceProgram::PublicationTier::Baseline,nullptr,{},{},{},metadata);
        if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source && source->product_entry_admitted());
        auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
        std::shared_ptr<const ComponentNativeImage> image;
        if(lane==2){auto emitted=ComponentBaselineCode::emit_image(program,error);VJ_TEST_REQUIRE(emitted);
            image=std::make_shared<ComponentNativeImage>(std::move(*emitted));}
        auto runtime=ComponentJobRuntime::create(program,8,4096,error,{},stdout,{},nullptr,nullptr,lane==2,image);
        if(!runtime)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(runtime && runtime->module() && runtime->module()->global_domain_count()==2);
        const auto tiers=runtime->tiers();
        if(lane){VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
            for(unsigned fn=1;fn<5;++fn)for(unsigned i=0;i<=ComponentExecutionTiers::native_promotion_threshold;++i)
                (void)tiers->promote_native_for_invocation(fn);}
        std::unique_ptr<std::FILE,decltype(&std::fclose)> file(std::tmpfile(),&std::fclose);VJ_TEST_REQUIRE(file);
        auto profile=std::make_unique<ComponentCostProfile>(file.get(),+[]()noexcept->std::uint64_t{return 0;});
        profile->bind(source->function_names(),source->entry_function());
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),16,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),nullptr,profile.get());
        const auto collect=[&]{ComponentJobScheduler::CollectionLease jobs(scheduler);
            ComponentModuleState::CollectionLease module(*runtime->module());
            auto frozen=ConstructionRoots::freeze(runtime->roots(),error);VJ_TEST_REQUIRE(frozen);
            auto construction=runtime->roots()->root_source();auto globals=runtime->module()->root_source(&construction);
            auto roots=scheduler.root_source(&globals);
            VJ_TEST_REQUIRE(ComponentCollector::collect(*runtime->heap(),runtime->tasks().get(),&roots,error,runtime->environments().get()));};
        const auto drive=[&](auto& submitted,VjValue expected){auto job=scheduler.pop(error);bool returned=false;
            for(unsigned turn=0;turn<16 && !returned;++turn){
                VJ_TEST_REQUIRE(job && *job==submitted.id);auto step=scheduler.advance(*job,quantum,error);
                if(!step || !step->boundary)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(step && step->boundary && step->boundary->steps<=quantum);
                if(step->boundary->action==ComponentJobFrames::Action::Effect){VJ_TEST_REQUIRE(lane==0 && scheduler.complete_global(*job,error));collect();}
                else if(step->boundary->action==ComponentJobFrames::Action::Yield){collect();job=scheduler.pop(error);}
                else{VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Return);collect();
                    VJ_TEST_REQUIRE(scheduler.finish(*job,error));returned=true;}}
            VJ_TEST_REQUIRE(returned && submitted.synchronous_result->size()==1 && submitted.synchronous_result->at(0)==expected.payload);};
        const auto write=[&](unsigned fn,VjValue value){const std::array<std::uint64_t,1> input{value.payload};
            const std::array<std::span<const std::uint64_t>,1> arguments{input};
            return scheduler.submit_synchronous_root(fn,arguments,error,tiers,runtime->operations());};
        const auto read=[&](unsigned fn,VjValue expected){auto job=scheduler.submit_synchronous_root(fn,{},error,tiers,runtime->operations());
            VJ_TEST_REQUIRE(job);drive(*job,expected);};
        auto initial=runtime->heap()->make_string(*graph->identity(0),"primary value",error);VJ_TEST_REQUIRE(initial);
        auto first=write(1,*initial);VJ_TEST_REQUIRE(first);drive(*first,*initial);
        auto other=runtime->heap()->make_string(*graph->identity(0),"peer value",error);VJ_TEST_REQUIRE(other);
        auto second=write(3,*other);VJ_TEST_REQUIRE(second);drive(*second,*other);collect();read(2,*initial);read(4,*other);
        auto committed=runtime->heap()->make_string(*graph->identity(0),"committed before cancel",error);VJ_TEST_REQUIRE(committed);
        auto cancelled=write(1,*committed);VJ_TEST_REQUIRE(cancelled);auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
        auto step=scheduler.advance(*job,1,error);VJ_TEST_REQUIRE(step && step->boundary);
        if(lane==0){VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Effect && scheduler.complete_global(*job,error));}
        else VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield && step->boundary->instruction==1);
        VJ_TEST_REQUIRE(scheduler.cancel(cancelled->id,error) && cancelled->synchronous_result->empty());collect();
        VJ_TEST_REQUIRE(!runtime->heap()->string(*initial,error));error.clear();read(2,*committed);read(4,*other);
        auto never=runtime->heap()->make_string(*graph->identity(0),"cancelled before store",error);VJ_TEST_REQUIRE(never);
        auto uncommitted=write(1,*never);VJ_TEST_REQUIRE(uncommitted && scheduler.cancel(uncommitted->id,error));collect();
        VJ_TEST_REQUIRE(!runtime->heap()->string(*never,error));error.clear();read(2,*committed);read(4,*other);
        VJ_TEST_REQUIRE(runtime->heap()->string(*committed,error)=="committed before cancel" && runtime->heap()->string(*other,error)=="peer value");
        profile->close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
        std::string report;char bytes[4096];while(auto n=std::fread(bytes,1,sizeof(bytes),file.get()))report.append(bytes,n);
        const auto counter=[&](const char* name){const auto key=std::string("\"")+name+"\":";auto pos=report.find(key);
            VJ_TEST_REQUIRE(pos!=std::string::npos);unsigned long long value=0;
            VJ_TEST_REQUIRE(std::sscanf(report.c_str()+pos+key.size(),"%llu",&value)==1);return value;};
        if(lane)VJ_TEST_REQUIRE(counter("checkedInstructions")==0);else VJ_TEST_REQUIRE(counter("nativeInstructions")==0);
    }
    std::cout<<"rooted globals: two package domains, typed string publication, GC retention/reclamation and cancellation before/after commit passed\n";
#endif
}
static void indirect_host_selection_boundary_is_scoped() {
#if defined(__x86_64__)
    for(bool serialized:{false,true})for(unsigned quantum:{1u,4096u})for(bool decline:{false,true}){
        std::string error;
        auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),
            fixture::node(IR_TYPE_FUNCTION,{0})},{1},error);VJ_TEST_REQUIRE(graph);
        const auto identity=VJCompilerHostIdentity::ClockUnixSeconds;
        const auto* contract=vj_compiler_host_contract(identity);VJ_TEST_REQUIRE(contract);
        CheckedProgramTables tables;tables.checked_types_=*graph;
        tables.function_names_={"indirectHost","closure"};tables.functions_.resize(2);
        tables.function_signatures_={*graph->identity(1),*graph->identity(1)};
        tables.function_results_={*graph->identity(0),*graph->identity(0)};
        tables.host_signatures_={{static_cast<unsigned>(identity),1}};
        auto& body=tables.functions_[0];body.descriptor.value_count=5;body.descriptor.result_type=VJ_CPP_SCALAR_INT;
        body.value_type_roots={*graph->identity(1),*graph->identity(0),*graph->identity(1),*graph->identity(0),*graph->identity(0)};
        body.instructions={{.opcode=VJ_CPP_OPCODE_HOST_FUNCTION_ID,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,
            .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity)},
            {.opcode=VJ_CPP_OPCODE_CALL_INDIRECT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.left=0,
                .host_result_type_index=static_cast<unsigned>(contract->result)},
            {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=2,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=1},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.immediate=1},
            {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=4,.result_type=VJ_CPP_SCALAR_INT,.left=1,.right=3}};
        body.blocks={{.instruction_count=5,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=4,.result_type=VJ_CPP_SCALAR_INT}}};
        auto& closure=tables.functions_[1];closure.descriptor.value_count=1;closure.descriptor.result_type=VJ_CPP_SCALAR_INT;
        closure.value_type_roots={*graph->identity(0)};
        closure.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
        closure.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
        auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);
        if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source && source->product_entry_admitted());
        auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
        std::shared_ptr<const ComponentNativeImage> image;
        if(serialized){auto emitted=ComponentBaselineCode::emit_image(program,error);VJ_TEST_REQUIRE(emitted);
            image=std::make_shared<ComponentNativeImage>(std::move(*emitted));}
        auto runtime=ComponentJobRuntime::create(program,8,4096,error,{},stdout,{},nullptr,nullptr,serialized,image);VJ_TEST_REQUIRE(runtime);
        auto indirect_proof=ComponentHostExecutor::prepare_candidate_host_bindings(program,error);
        VJ_TEST_REQUIRE(indirect_proof && indirect_proof->requires_indirect_admission());
        VJ_TEST_REQUIRE(runtime->host().verify_candidate_host_bindings(indirect_proof,error));
        const auto tiers=runtime->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
        for(unsigned i=0;i<=ComponentExecutionTiers::native_promotion_threshold;++i)(void)tiers->promote_native_for_invocation(0);
        struct Host final:ComponentInlineHost {
            unsigned attempts=0,commits=0,declines=0;
            ComponentInlineHostResult try_execute_inline(std::uint32_t,const VjCppScalarCfgInstruction& instruction,
                const CheckedFunctionTables&,const ComponentOperationPlan&,const CheckedComponentProgram::FunctionPlan&,ComponentValueAccess& access,std::string& error) override {
                VJ_TEST_REQUIRE(instruction.opcode==VJ_CPP_OPCODE_CALL_INDIRECT);++attempts;
                if(declines){--declines;return ComponentInlineHostResult::Unsupported;}
                if(!access.publish_scalar(instruction.result,41,error))return ComponentInlineHostResult::Failed;
                ++commits;return ComponentInlineHostResult::Completed;
            }
        } host;host.declines=decline?1u:0u;
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),&host);
        auto submitted=scheduler.submit_synchronous_root(0,{},error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
        auto job=scheduler.pop(error);bool returned=false;unsigned literal_completions=0;
        for(unsigned turn=0;turn<16 && !returned;++turn){
            VJ_TEST_REQUIRE(job);auto step=scheduler.advance(*job,quantum,error);
            if(!step || !step->boundary)std::cerr<<"indirect host quantum="<<quantum<<" decline="<<decline<<" "<<error<<'\n';
            VJ_TEST_REQUIRE(step && step->boundary && step->boundary->steps<=quantum);
            if(step->boundary->action==ComponentJobFrames::Action::Effect){
                VJ_TEST_REQUIRE(step->boundary->instruction==0 && literal_completions++==0);
                const auto effect_plan=scheduler.plan_for_turn(*job,error);VJ_TEST_REQUIRE(effect_plan);
                VJ_TEST_REQUIRE(program->invalidate_function_plan_if_body_shape_mismatch(0,0));
                VJ_TEST_REQUIRE(scheduler.complete_effect(*job,[&](const auto& instruction,const auto& admitted,
                    auto& access,std::string& detail){
                    return runtime->host().complete_job_effect(0,instruction,admitted,*effect_plan,access,
                        [&](std::uint32_t result,std::span<const std::uint64_t> words,std::string& publish_error){
                            return access.publish(result,words,publish_error);},
                        [&](auto effect,std::string& effect_error){return effect(effect_error);},detail);
                },error));
            }
            else if(step->boundary->action==ComponentJobFrames::Action::Return){VJ_TEST_REQUIRE(scheduler.finish(*job,error));returned=true;}
            else{VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);job=scheduler.pop(error);}
        }
        VJ_TEST_REQUIRE(returned && submitted->synchronous_result->size()==1 && submitted->synchronous_result->at(0)==42);
        VJ_TEST_REQUIRE(literal_completions==1 && host.commits==1 && host.attempts==(decline?2u:1u));
    }
    std::cout<<"indirect host: synchronous completion and checked retry release selection before Yield and closure publication\n";
#endif
}
static void rooted_invocations_keep_managed_results_and_capture_roots() {
#if defined(__x86_64__)
    for(unsigned lane=0;lane<3;++lane)for(unsigned quantum:{1u,4096u}){
        std::string error;
        auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_VOID),
            fixture::node(IR_TYPE_FUNCTION,{1}),fixture::node(IR_TYPE_FUNCTION,{0,0}),
            fixture::node(IR_TYPE_FUNCTION,{0})},{2,3,4},error);VJ_TEST_REQUIRE(graph);
        CheckedProgramTables tables;tables.checked_types_=*graph;
        tables.function_names_={"main","echo","captured","caller"};tables.functions_.resize(4);
        tables.function_signatures_={*graph->identity(2),*graph->identity(3),*graph->identity(4),*graph->identity(3)};
        tables.function_results_={*graph->identity(1),*graph->identity(0),*graph->identity(0),*graph->identity(0)};
        tables.captures_={{.source_local_slot=0,.target_local_slot=0,.scalar_type=VJ_CPP_SCALAR_STRING,.mode=VJ_CPP_CAPTURE_VALUE}};
        tables.capture_types_={*graph->identity(0)};
        auto& main=tables.functions_[0];main.descriptor.result_type=VJ_CPP_SCALAR_VOID;
        main.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
        for(unsigned fn:{1u,2u}){
            auto& b=tables.functions_[fn];b.descriptor.value_count=fn==1?2:1;b.descriptor.local_count=1;
            b.descriptor.result_type=VJ_CPP_SCALAR_STRING;b.local_type_roots={*graph->identity(0)};
            if(fn==1)b.parameters={{0,VJ_CPP_SCALAR_STRING,0}};
            b.value_type_roots.resize(b.descriptor.value_count,*graph->identity(0));
            const auto result=fn==1?1u:0u;
            b.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=result,.result_type=VJ_CPP_SCALAR_STRING}};
            b.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=result,.result_type=VJ_CPP_SCALAR_STRING}}};
        }
        auto& b=tables.functions_[3];b.descriptor.value_count=5;b.descriptor.local_count=1;b.descriptor.result_type=VJ_CPP_SCALAR_STRING;
        b.parameters={{0,VJ_CPP_SCALAR_STRING,0}};b.local_type_roots={*graph->identity(0)};
        b.value_type_roots={*graph->identity(0),*graph->identity(3),*graph->identity(0),*graph->identity(4),*graph->identity(0)};
        b.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=1,.target_function=1},
            {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_STRING,.left=1,.target_function=1,.call_argument_count=1},
            {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_STRING,.left=2},
            {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=3,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=2,.reserved2=1},
            {.opcode=VJ_CPP_OPCODE_CALL_INDIRECT,.result=4,.result_type=VJ_CPP_SCALAR_STRING,.left=3}};
        b.call_arguments={{0}};b.blocks={{.instruction_count=5,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=4,.result_type=VJ_CPP_SCALAR_STRING}}};
        auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);
        if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source && source->product_entry_admitted());
        auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
        std::shared_ptr<const ComponentNativeImage> image;
        if(lane==2){auto emitted=ComponentBaselineCode::emit_image(program,error);VJ_TEST_REQUIRE(emitted);
            image=std::make_shared<ComponentNativeImage>(std::move(*emitted));}
        auto runtime=ComponentJobRuntime::create(program,8,4096,error,{},stdout,{},nullptr,nullptr,lane==2,image);
        if(!runtime)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(runtime);
        const auto tiers=runtime->tiers();
        if(lane){VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
            // Only the caller is hot. A callee that already entered published
            // native code must retain that decision across a borrowed handoff.
            for(unsigned i=0;i<=ComponentExecutionTiers::native_promotion_threshold;++i)
                (void)tiers->promote_native_for_invocation(3);}
        std::unique_ptr<std::FILE,decltype(&std::fclose)> file(std::tmpfile(),&std::fclose);VJ_TEST_REQUIRE(file);
        auto profile=std::make_unique<ComponentCostProfile>(file.get(),+[]() noexcept -> std::uint64_t{return 0;});
        profile->bind(source->function_names(),source->entry_function());
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),16,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),nullptr,profile.get());
        const auto collect=[&]{ComponentJobScheduler::CollectionLease lease(scheduler);
            auto global=runtime->roots()->root_source();auto roots=scheduler.root_source(&global);
            auto frozen=ConstructionRoots::freeze(runtime->roots(),error);VJ_TEST_REQUIRE(frozen);
            VJ_TEST_REQUIRE(ComponentCollector::collect(*runtime->heap(),runtime->tasks().get(),&roots,error,runtime->environments().get()));};
        auto payload=runtime->heap()->make_string(*graph->identity(0),"captured return",error);VJ_TEST_REQUIRE(payload);
        const std::array<std::uint64_t,1> input{payload->payload};const std::array<std::span<const std::uint64_t>,1> arguments{input};
        const auto drive=[&](auto& submitted,unsigned budget){bool returned=false;auto job=scheduler.pop(error);
            for(unsigned turn=0;turn<64 && !returned;++turn){VJ_TEST_REQUIRE(job && *job==submitted.id);
                auto step=scheduler.advance(*job,budget,error);if(!step)std::cerr<<error<<'\n';
                VJ_TEST_REQUIRE(step && step->boundary && step->boundary->steps<=budget);
                collect();
                if(step->boundary->action==ComponentJobFrames::Action::Return){VJ_TEST_REQUIRE(scheduler.finish(*job,error));returned=true;}
                else{VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);job=scheduler.pop(error);}}
            VJ_TEST_REQUIRE(returned && submitted.synchronous_result->size()==1 && submitted.synchronous_result->at(0)==payload->payload);};
        auto submitted=scheduler.submit_synchronous_root(3,arguments,error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);drive(*submitted,quantum);
        auto cancelled_text=runtime->heap()->make_string(*graph->identity(0),"cancelled capture",error);VJ_TEST_REQUIRE(cancelled_text);
        const std::array<std::uint64_t,1> cancelled_input{cancelled_text->payload};
        const std::array<std::span<const std::uint64_t>,1> cancelled_arguments{cancelled_input};
        auto cancelled=scheduler.submit_synchronous_root(3,cancelled_arguments,error,tiers,runtime->operations());
        VJ_TEST_REQUIRE(cancelled);auto partial=scheduler.pop(error);bool child_entered=false;
        for(unsigned turn=0;turn<64 && !child_entered;++turn){
            VJ_TEST_REQUIRE(partial && *partial==cancelled->id);
            auto step=scheduler.advance(*partial,1,error);VJ_TEST_REQUIRE(step && step->boundary);
            VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);
            child_entered=step->boundary->function==2 && step->boundary->instruction==0;
            if(!child_entered)partial=scheduler.pop(error);
        }
        VJ_TEST_REQUIRE(child_entered);
        auto peer=scheduler.submit_synchronous_root(3,arguments,error,tiers,runtime->operations());VJ_TEST_REQUIRE(peer);
        VJ_TEST_REQUIRE(scheduler.cancel(cancelled->id,error) && cancelled->synchronous_result->empty());collect();
        VJ_TEST_REQUIRE(!runtime->heap()->string(*cancelled_text,error));error.clear();drive(*peer,quantum);
        VJ_TEST_REQUIRE(runtime->heap()->string(*payload,error)=="captured return");
        profile->close();VJ_TEST_REQUIRE(std::fseek(file.get(),0,SEEK_SET)==0);
        std::string report;char bytes[4096];while(auto n=std::fread(bytes,1,sizeof(bytes),file.get()))report.append(bytes,n);
        const auto counter=[&](const char* name){const auto key=std::string("\"")+name+"\":";auto pos=report.find(key);
            VJ_TEST_REQUIRE(pos!=std::string::npos);unsigned long long value=0;VJ_TEST_REQUIRE(std::sscanf(report.c_str()+pos+key.size(),"%llu",&value)==1);return value;};
        if(lane){VJ_TEST_REQUIRE(counter("nativeDirectCalls")>=3 && counter("nativeIndirectFrameActivations")>=2);
            if(counter("checkedInstructions"))std::cerr<<"cold callee lane="<<lane<<" quantum="<<quantum
                <<" checked="<<counter("checkedInstructions")<<'\n';
            VJ_TEST_REQUIRE(counter("checkedInstructions")==0);
            const auto start=report.find("\"checkedInstructionOpcodes\":{");VJ_TEST_REQUIRE(start!=std::string::npos);
            const auto end=report.find('}',start);const auto opcodes=report.substr(start,end-start);
            VJ_TEST_REQUIRE(opcodes.find("\"20\":")==std::string::npos);}
        else VJ_TEST_REQUIRE(counter("nativeInstructions")==0);
    }
    std::cout<<"rooted invocations: managed direct return, closure/indirect call, runtime/image, joint GC and partial cancel peer isolation passed\n";
#endif
}
static void rooted_native_allocations_keep_capacity_fallback(){
    std::string error;
    for(bool serialized:{false,true})for(unsigned lane:{0u,1u,2u}){
        const unsigned capacity=lane==2?2:4;
        auto program=rooted_array_allocation_program();
        std::shared_ptr<const ComponentNativeImage> image;
        if(serialized){auto emitted=ComponentBaselineCode::emit_image(program,error);VJ_TEST_REQUIRE(emitted);
            image=std::make_shared<ComponentNativeImage>(std::move(*emitted));}
        auto runtime=ComponentJobRuntime::create(program,capacity,4096,error,{},stdout,{},nullptr,nullptr,serialized,image);
        if(!runtime)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(runtime);
        auto payload=runtime->heap()->make_string(*program->shapes()->graph().identity(0),"dynamic",error);VJ_TEST_REQUIRE(payload);
        std::optional<VjValue> garbage;
        if(lane==1){garbage=runtime->heap()->make_string(*program->shapes()->graph().identity(0),"garbage",error);VJ_TEST_REQUIRE(garbage);}
        const auto tiers=runtime->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
        for(unsigned n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)(void)tiers->promote_native_for_invocation(1);
        std::array<std::uint64_t,1> input{payload->payload};const std::array<std::span<const std::uint64_t>,1> arguments{input};
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),nullptr,runtime->cost_profile());
        auto submitted=scheduler.submit_synchronous_root(1,arguments,error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);input[0]=0;
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);auto step=scheduler.advance(*job,16,error);if(!step || !step->boundary)std::cerr<<"capacity "<<capacity<<": "<<error<<'\n';VJ_TEST_REQUIRE(step && step->boundary);
        if(lane!=0){
            VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Effect && step->boundary->instruction==(lane==1?3u:2u));
            VJ_TEST_REQUIRE(scheduler.complete_allocating_kernel(*job,error)==ComponentJobFrames::KernelCompletion::NeedsCollection);
            {ComponentJobScheduler::CollectionLease lease(scheduler);auto roots=scheduler.root_source();VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error));}
            VJ_TEST_REQUIRE(runtime->heap()->string(*payload,error)=="dynamic");
            if(capacity==2){
                VJ_TEST_REQUIRE(!scheduler.complete_allocating_kernel(*job,error));
                VJ_TEST_REQUIRE(error=="allocating kernel capacity exhausted after its collection retry");
                VJ_TEST_REQUIRE(submitted->synchronous_result->empty());
                VJ_TEST_REQUIRE(scheduler.cancel(*job,error));
                continue;
            }
            VJ_TEST_REQUIRE(garbage && !runtime->heap()->string(*garbage,error));
            // Both unrelated garbage and the dead predecessor array are gone.
            VJ_TEST_REQUIRE(runtime->heap()->available_entries(error)==2);
            VJ_TEST_REQUIRE(scheduler.complete_allocating_kernel(*job,error)==ComponentJobFrames::KernelCompletion::Completed);
            step=scheduler.advance(*job,16,error);VJ_TEST_REQUIRE(step && step->boundary);
        }
        VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Return && scheduler.finish(*job,error));
        VJ_TEST_REQUIRE(submitted->synchronous_result->size()==1);
        const VjValue result{VJ_VALUE_HEAP_HANDLE,runtime->heap()->arena_id(),submitted->synchronous_result->at(0)};
        VJ_TEST_REQUIRE(runtime->heap()->array_count(result,error)==2);
        for(unsigned i=0;i<2;++i){const auto element=runtime->heap()->array_element(result,i,error);VJ_TEST_REQUIRE(element && element->size()==1 && (*element)[0]==payload->payload);}
    }
    auto program=rooted_array_allocation_program(true);auto runtime=ComponentJobRuntime::create(program,3,4096,error);if(!runtime)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(runtime);
    auto payload=runtime->heap()->make_string(*program->shapes()->graph().identity(0),"cancelled",error);VJ_TEST_REQUIRE(payload);
    const auto tiers=runtime->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
    for(unsigned n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)(void)tiers->promote_native_for_invocation(1);
    const std::array<std::uint64_t,1> input{payload->payload};const std::array<std::span<const std::uint64_t>,1> arguments{input};
    auto& scheduler=runtime->scheduler();auto submitted=scheduler.submit_root(1,arguments,error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
    auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);auto step=scheduler.advance(*job,16,error);
    const auto cancellation_effect_instruction = 3u;
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Effect && step->boundary->instruction==cancellation_effect_instruction);
    VJ_TEST_REQUIRE(scheduler.cancel(*job,error) && runtime->tasks()->state(submitted->task,error)==ComponentTaskStore::State::Cancelled);
    {ComponentJobScheduler::CollectionLease lease(scheduler);auto roots=scheduler.root_source();VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error));}
    VJ_TEST_REQUIRE(runtime->heap()->available_entries(error)==3);
}
static void precise_reference_roots_reclaim_predecessor_arrays(){
    std::string error;
    for(bool promoted:{false,true}){
        auto program=rooted_array_allocation_program();auto runtime=ComponentJobRuntime::create(program,3,4096,error);VJ_TEST_REQUIRE(runtime);
        auto payload=runtime->heap()->make_string(*program->shapes()->graph().identity(0),"live payload",error);VJ_TEST_REQUIRE(payload);
        const auto tiers=runtime->tiers();
        if(promoted){VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
            for(unsigned n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)(void)tiers->promote_native_for_invocation(1);}
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),nullptr,runtime->cost_profile());
        std::array<std::uint64_t,1> input{payload->payload};const std::array<std::span<const std::uint64_t>,1> arguments{input};
        auto submitted=scheduler.submit_synchronous_root(1,arguments,error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);input[0]=0;
        auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);auto step=scheduler.advance(*job,16,error);VJ_TEST_REQUIRE(step && step->boundary);
        while(step->boundary->action==ComponentJobFrames::Action::Effect && step->boundary->instruction<3){
            VJ_TEST_REQUIRE(scheduler.complete_allocating_kernel(*job,error)==ComponentJobFrames::KernelCompletion::Completed);
            step=scheduler.advance(*job,16,error);VJ_TEST_REQUIRE(step && step->boundary);
        }
        VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Effect && step->boundary->instruction==3);
        VJ_TEST_REQUIRE(program->invalidate_function_plan_if_body_shape_mismatch(1,0));
        VJ_TEST_REQUIRE(scheduler.complete_allocating_kernel(*job,error)==ComponentJobFrames::KernelCompletion::NeedsCollection);
        const auto* map=program->root_liveness(1,error);VJ_TEST_REQUIRE(map && map->body_owner.get()==program->executable_body(1).get() &&
            !map->blocks[0].before[3][2] && map->blocks[0].before[3][3]);
        {ComponentJobScheduler::CollectionLease lease(scheduler);auto roots=scheduler.root_source();VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error));}
        VJ_TEST_REQUIRE(runtime->heap()->available_entries(error)==1 && runtime->heap()->string(*payload,error)=="live payload");
        VJ_TEST_REQUIRE(scheduler.complete_allocating_kernel(*job,error)==ComponentJobFrames::KernelCompletion::Completed);
        step=scheduler.advance(*job,16,error);VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
        VJ_TEST_REQUIRE(scheduler.finish(*job,error));
        const VjValue result{VJ_VALUE_HEAP_HANDLE,runtime->heap()->arena_id(),submitted->synchronous_result->at(0)};
        VJ_TEST_REQUIRE(runtime->heap()->array_count(result,error)==2);
        for(unsigned i=0;i<2;++i){const auto element=runtime->heap()->array_element(result,i,error);VJ_TEST_REQUIRE(element && (*element)[0]==payload->payload);}
    }
    auto program=rooted_array_allocation_program();VJ_TEST_REQUIRE(program->ensure_function_plan(1,error));
    fail_after=0;bool failed=false;try{(void)program->root_liveness(1,error);}catch(const std::bad_alloc&){failed=true;}
    fail_after=-1;VJ_TEST_REQUIRE(failed && !program->root_liveness_materialized(1));
    VJ_TEST_REQUIRE(program->root_liveness(1,error));
}
static void reference_phi_swaps_survive_quiescent_collection(){
    std::string error;
    for(bool artifact:{false,true})for(bool promoted:{false,true}){
        auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_VOID),
            fixture::node(IR_TYPE_FUNCTION,{1}),fixture::node(IR_TYPE_FUNCTION,{0,0,0}),
            fixture::node(IR_TYPE_I1),fixture::node(IR_TYPE_I64)},{0,1,2,3,4,5},error);VJ_TEST_REQUIRE(graph);
        CheckedProgramTables tables;tables.checked_types_=*graph;tables.function_signatures_={*graph->identity(2),*graph->identity(3)};
        tables.function_results_={*graph->identity(1),*graph->identity(0)};tables.function_names_={"main","swapTwice"};tables.functions_.resize(2);
        auto& entry=tables.functions_[0];entry.descriptor.result_type=VJ_CPP_SCALAR_VOID;
        entry.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
        auto& body=tables.functions_[1];body.descriptor.value_count=10;body.descriptor.local_count=3;
        body.descriptor.result_type=VJ_CPP_SCALAR_STRING;body.parameters={{0,VJ_CPP_SCALAR_STRING,0},{1,VJ_CPP_SCALAR_STRING,1}};
        body.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=4,.result_type=VJ_CPP_SCALAR_INT},
            {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_INT,.left=4,.local_slot=2},
            {.opcode=VJ_CPP_OPCODE_PHI,.result=2,.result_type=VJ_CPP_SCALAR_STRING,.phi_input_count=2},
            {.opcode=VJ_CPP_OPCODE_PHI,.result=3,.result_type=VJ_CPP_SCALAR_STRING,.first_phi_input=2,.phi_input_count=2},
            {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=5,.result_type=VJ_CPP_SCALAR_INT,.local_slot=2},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=6,.result_type=VJ_CPP_SCALAR_INT,.immediate=1},
            {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=7,.result_type=VJ_CPP_SCALAR_INT,.left=5,.right=6},
            {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_INT,.left=7,.local_slot=2},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=8,.result_type=VJ_CPP_SCALAR_INT,.immediate=2},
            {.opcode=VJ_CPP_OPCODE_LESS_THAN_INT,.result=9,.result_type=VJ_CPP_SCALAR_BOOL,.left=7,.right=8}};
        body.phi_inputs={{0,0},{1,3},{0,1},{1,2}};
        body.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1}},
            {.id=1,.first_instruction=2,.instruction_count=8,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.value=9,.first_block=1,.second_block=2}},
            {.id=2,.first_instruction=10,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_STRING}}};
        auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
        auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
#if defined(__x86_64__) || defined(_M_X64)
        auto native_image=ComponentBaselineCode::emit_image(program,error);
        VJ_TEST_REQUIRE(native_image);
        const auto transfer_relocations=std::count_if(native_image->functions[1].relocations.begin(),
            native_image->functions[1].relocations.end(),[](const auto& relocation){
                return relocation.kind==ComponentNativeImageRelocationKind::Transfer;
            });
        VJ_TEST_REQUIRE(transfer_relocations==2);
#endif
        if(artifact){
            CheckedProgramArtifact::Digest producer{};producer[0]=57;
            auto encoded=CheckedProgramArtifact::encode(*program,"referencePhi.vj",producer,{},error);VJ_TEST_REQUIRE(encoded);
            auto decoded=CheckedProgramArtifact::decode(*encoded,producer,{},error);VJ_TEST_REQUIRE(decoded && decoded->component);
            program=decoded->component;
        }
        auto runtime=ComponentJobRuntime::create(program,2,4096,error,{},stdout,{},nullptr,nullptr,false
#if defined(__x86_64__) || defined(_M_X64)
            ,std::make_shared<const ComponentNativeImage>(std::move(*native_image))
#endif
        );VJ_TEST_REQUIRE(runtime);
        auto left=runtime->heap()->make_string(*program->shapes()->graph().identity(0),"left",error);
        auto right=runtime->heap()->make_string(*program->shapes()->graph().identity(0),"right",error);VJ_TEST_REQUIRE(left && right);
        const auto tiers=runtime->tiers();if(promoted){VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
            for(unsigned n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)(void)tiers->promote_native_for_invocation(1);}
        ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
            runtime->environments(),runtime->roots(),runtime->module(),nullptr,runtime->cost_profile());
        const std::array<std::uint64_t,1> a{left->payload},b{right->payload};const std::array<std::span<const std::uint64_t>,2> arguments{a,b};
        auto submitted=scheduler.submit_synchronous_root(1,arguments,error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
        bool returned=false;
        for(unsigned turn=0;turn<32 && !returned;++turn){
            auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);auto step=scheduler.advance(*job,1,error);
            VJ_TEST_REQUIRE(step && step->boundary && step->failure==ComponentTaskStore::FailureKind::None);
            {ComponentJobScheduler::CollectionLease lease(scheduler);auto roots=scheduler.root_source();VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error));}
            if(step->boundary->action==ComponentJobFrames::Action::Return){VJ_TEST_REQUIRE(scheduler.finish(*job,error));returned=true;}
            else VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);
        }
        VJ_TEST_REQUIRE(returned && submitted->synchronous_result->at(0)==right->payload);
        VJ_TEST_REQUIRE(!runtime->heap()->string(*left,error) && runtime->heap()->string(*right,error)=="right");
    }
}
static void rooted_host_reference_results_survive_collection(){
    struct RejectingVariantHost final : ComponentInlineHost {
        unsigned calls=0;
        ComponentInlineHostResult try_execute_inline(std::uint32_t,const VjCppScalarCfgInstruction& instruction,
            const CheckedFunctionTables&,const ComponentOperationPlan&,const CheckedComponentProgram::FunctionPlan&,ComponentValueAccess&,std::string& error) override {
            if(instruction.opcode==VJ_CPP_OPCODE_CALL_HOST && instruction.host_module_index==variant_runtime_module)++calls;
            error.clear();return ComponentInlineHostResult::Unsupported;
        }
    } host;
    std::string error;auto program=rooted_variant_reference_program();
    auto runtime=ComponentJobRuntime::create(program,2,4096,error);VJ_TEST_REQUIRE(runtime);
    auto payload=runtime->heap()->make_string(*program->shapes()->graph().identity(0),"payload",error),garbage=runtime->heap()->make_string(*program->shapes()->graph().identity(0),"garbage",error);
    VJ_TEST_REQUIRE(payload && garbage);
    const auto tiers=runtime->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
    for(std::uint32_t n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)(void)tiers->promote_native_for_invocation(1);
    ComponentJobScheduler scheduler(program,runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
        runtime->environments(),runtime->roots(),runtime->module(),&host,runtime->cost_profile());
    std::array<std::uint64_t,1> input{payload->payload};const std::array<std::span<const std::uint64_t>,1> arguments{input};
    auto submitted=scheduler.submit_synchronous_root(1,arguments,error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
    input[0]=0;auto job=scheduler.pop(error);VJ_TEST_REQUIRE(job);
    auto step=scheduler.advance(*job,4,error);VJ_TEST_REQUIRE(step && step->boundary);
    VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield && step->boundary->instruction==4);
    VJ_TEST_REQUIRE(host.calls==0 && runtime->heap()->available_entries(error)==0);
    const auto* live=program->root_liveness(1,error);VJ_TEST_REQUIRE(live);
    VJ_TEST_REQUIRE(!live->blocks[0].before[4][0] && !live->blocks[0].before[4][2] && live->blocks[0].before[4][4] && !live->blocks[0].before[4][7]);
    {
        ComponentJobScheduler::CollectionLease lease(scheduler);
        const auto roots=scheduler.root_source();VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error));
    }
    VJ_TEST_REQUIRE(runtime->heap()->string(*payload,error)=="payload");
    VJ_TEST_REQUIRE(!runtime->heap()->string(*garbage,error));
    job=scheduler.pop(error);VJ_TEST_REQUIRE(job);step=scheduler.advance(*job,16,error);
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
    VJ_TEST_REQUIRE(scheduler.finish(*job,error));
    VJ_TEST_REQUIRE(host.calls==0 && submitted->synchronous_result->at(0)==payload->payload);
    auto session=ComponentProductSession::create(program,3,4096,error);VJ_TEST_REQUIRE(session && session->execute(error));
    const auto product_tiers=session->runtime()->tiers();VJ_TEST_REQUIRE(await_test_baseline(product_tiers,error));product_tiers->enable_native_promotion();
    for(std::uint32_t n=0;n<=ComponentExecutionTiers::native_promotion_threshold;++n)(void)product_tiers->promote_native_for_invocation(2);
    auto retained=session->submit(2,error);VJ_TEST_REQUIRE(retained && retained->string(error)=="payload");
    for(unsigned call=0;call<8;++call){auto next=session->submit(2,error);VJ_TEST_REQUIRE(next && next->string(error)=="payload");}
    VJ_TEST_REQUIRE(session->close(error));
    const auto retained_roots=session->runtime()->roots()->root_source();
    VJ_TEST_REQUIRE(session->runtime()->heap()->collect(&retained_roots,error));
    VJ_TEST_REQUIRE(retained->string(error)=="payload");
}
static void native_scalar_handoff_preserves_global_commits(){
    std::string error;auto program=counter_program(true);
    VJ_TEST_REQUIRE(program->ensure_function_plan(5,error));
    const auto site_index=program->functions()[5].direct_indices[1];
    VJ_TEST_REQUIRE(site_index<program->direct_sites().size());
    VJ_TEST_REQUIRE(!program->direct_sites()[site_index].site);
    auto session=ComponentProductSession::create(program,128,4096,error);VJ_TEST_REQUIRE(session);
    auto first=session->execute(error);VJ_TEST_REQUIRE(first && std::bit_cast<double>(scalar(*first))==101.0);
    const auto tiers=session->runtime()->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
    tiers->enable_native_promotion();
    for(std::uint32_t invocation=0;invocation<=ComponentExecutionTiers::native_promotion_threshold;++invocation){
        (void)tiers->promote_native_for_invocation(0);(void)tiers->promote_native_for_invocation(5);
    }
    auto baseline=session->submit(0,error);
    VJ_TEST_REQUIRE(baseline && std::bit_cast<double>(scalar(*baseline))==102.0);
    VJ_TEST_REQUIRE(tiers->prepare_jit(0,error));
    VJ_TEST_REQUIRE(tiers->jit_for(0)==tiers->native_baseline() &&
        tiers->native_baseline()->removed_scalar_loads(0)>0);
    for(unsigned expected=103;expected<115;++expected){
        auto next=session->submit(expected%2?5:0,error);
        if(!next)std::cerr<<error<<'\n';
        VJ_TEST_REQUIRE(next && std::bit_cast<double>(scalar(*next))==static_cast<double>(expected));
    }
    // The first promoted wrapper reaches a previously unpublished site. Its
    // checked publication stays attached to this generation after native use.
    VJ_TEST_REQUIRE(program->direct_sites()[site_index].site);
    VJ_TEST_REQUIRE(program->direct_sites()[site_index].resolved_target==0);
    VJ_TEST_REQUIRE(session->close(error));
}
static void native_aarch64_float_arithmetic_preserves_checked_result() {
    std::string error;
    auto session = ComponentProductSession::create(counter_program(true,
        CounterInitializerFailure::None, true), 128, 4096, error);
    VJ_TEST_REQUIRE(session);
    auto first = session->execute(error);
    VJ_TEST_REQUIRE(first && std::bit_cast<double>(scalar(*first)) == -101.0);
    const auto tiers = session->runtime()->tiers();
    VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
    tiers->enable_native_promotion();
    for (std::uint32_t invocation = 0;
         invocation <= ComponentExecutionTiers::native_promotion_threshold; ++invocation)
        (void)tiers->promote_native_for_invocation(0);
    auto promoted = session->submit(0, error);
    VJ_TEST_REQUIRE(promoted && std::bit_cast<double>(scalar(*promoted)) == -102.0);
    for (std::uint32_t invocation = ComponentExecutionTiers::native_promotion_threshold + 1;
         invocation <= ComponentExecutionTiers::optimized_promotion_threshold; ++invocation)
        (void)tiers->promote_native_for_invocation(0);
    VJ_TEST_REQUIRE(tiers->prepare_jit(0, error));
    const auto jit_catalog = tiers->jit_for(0);
    const auto baseline_catalog = tiers->native_baseline();
    const auto removed_loads = baseline_catalog ? baseline_catalog->removed_scalar_loads(0) : 0;
    VJ_TEST_REQUIRE(jit_catalog == baseline_catalog);
#if defined(__aarch64__)
    VJ_TEST_REQUIRE(removed_loads == 6);
#else
    VJ_TEST_REQUIRE(removed_loads > 0);
#endif
    auto optimized = session->submit(0, error);
    VJ_TEST_REQUIRE(optimized && std::bit_cast<double>(scalar(*optimized)) == -103.0);
    VJ_TEST_REQUIRE(session->close(error));
    std::cout << "AArch64 native float arithmetic: add/sub/mul/div/negate matched checked result\n";
}
static void x86_baseline_admits_checked_global_load() {
#if defined(__x86_64__)
    struct AdmissionTrace { bool native{}; } trace;
    const auto record = +[](void* opaque, const char* phase, double) {
        auto& seen = *static_cast<AdmissionTrace*>(opaque);
        seen.native = seen.native || std::string_view(phase ? phase : "") ==
            "cpp.component-baseline.eligibility.cursor.supported1.handoff0.f0";
    };
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({
        fixture::node(IR_TYPE_STRING), fixture::node(IR_TYPE_FUNCTION, {0})}, {1}, error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;
    tables.checked_types_ = *graph;
    tables.function_signatures_ = {*graph->identity(1)};
    tables.function_results_ = {*graph->identity(0)};
    tables.function_names_ = {"readGlobalString"};
    tables.functions_.resize(1);
    tables.global_types_ = {*graph->identity(0)};
    tables.globals_ = {{VJ_CPP_SCALAR_STRING, 0, {}}};
    CheckedPackageId package{};
    package.digest[0] = 73;
    tables.global_bindings_ = {{{package, 0}, CheckedGlobalRole::Definition}};
    auto& body = tables.functions_[0];
    body.descriptor.value_count = 1;
    body.descriptor.result_type = VJ_CPP_SCALAR_STRING;
    body.value_type_roots = {*graph->identity(0)};
    body.instructions = {{.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL, .result=0,
        .result_type=VJ_CPP_SCALAR_STRING, .local_slot=0}};
    body.blocks = {{.instruction_count=1, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=0, .result_type=VJ_CPP_SCALAR_STRING}}};
    auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    VJ_TEST_REQUIRE(metadata->add_package(package, error));
    VJ_TEST_REQUIRE(metadata->add_body({package, 0}, error));
    metadata->set_primary_package(package, 1);
    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error, nullptr,
        CheckedSourceProgram::PublicationTier::Baseline, nullptr, {}, {}, {}, metadata);
    VJ_TEST_REQUIRE(source);
    auto program = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(program);
    auto baseline = ComponentBaselineCode::compile(program, error, record, &trace, true);
    VJ_TEST_REQUIRE(baseline && error.empty() && trace.native);
    std::cout << "x86 checked global load admission through rooted helper passed\n";
#else
    std::cout << "x86 checked global load admission skipped on non-x86 target\n";
#endif
}
static void native_host_handoff_progresses_with_one_step_quantum(){
    VJ_TEST_REQUIRE(component_inline_host_operation_supported(vj_stdout_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::WriteStdout),VJ_CPP_OPCODE_CALL_HOST));
    VJ_TEST_REQUIRE(!component_inline_host_operation_supported(vj_stdout_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::WriteStdout),VJ_CPP_OPCODE_CALL_INDIRECT));
    VJ_TEST_REQUIRE(!component_inline_host_operation_supported(vj_stdout_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::Assert),VJ_CPP_OPCODE_CALL_HOST));
    VJ_TEST_REQUIRE(component_inline_host_operation_supported(vj_markdown_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::MarkdownRenderHtml),VJ_CPP_OPCODE_CALL_HOST));
    VJ_TEST_REQUIRE(!component_inline_host_operation_supported(vj_markdown_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::MarkdownRenderHtml),VJ_CPP_OPCODE_CALL_INDIRECT));
    VJ_TEST_REQUIRE(!component_inline_host_operation_supported(vj_markdown_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::Assert),VJ_CPP_OPCODE_CALL_HOST));
    VJ_TEST_REQUIRE(component_inline_host_operation_supported(vj_datetime_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::DatetimeFormatUtc),VJ_CPP_OPCODE_CALL_HOST));
    VJ_TEST_REQUIRE(!component_inline_host_operation_supported(vj_datetime_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::DatetimeFormatUtc),VJ_CPP_OPCODE_CALL_INDIRECT));
    VJ_TEST_REQUIRE(!component_inline_host_operation_supported(vj_datetime_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::DatetimeParseUtc),VJ_CPP_OPCODE_CALL_HOST));
    VJ_TEST_REQUIRE(component_inline_host_operation_supported(vj_crypto_host_module,
        static_cast<unsigned>(VJCompilerHostIdentity::CryptoBase64UrlDecode),VJ_CPP_OPCODE_CALL_HOST));
    struct DecliningHost final : ComponentInlineHost {
        unsigned calls=0;
        ComponentInlineHostResult try_execute_inline(std::uint32_t,const VjCppScalarCfgInstruction&,
            const CheckedFunctionTables&,const ComponentOperationPlan&,const CheckedComponentProgram::FunctionPlan&,ComponentValueAccess&,std::string& error) override {
            ++calls;error.clear();return ComponentInlineHostResult::Unsupported;
        }
    } host;
    std::string error;auto runtime=ComponentJobRuntime::create(fixture::program("null"),8,4096,error);VJ_TEST_REQUIRE(runtime);
    const auto tiers=runtime->tiers();VJ_TEST_REQUIRE(await_test_baseline(tiers,error));tiers->enable_native_promotion();
    for(std::uint32_t invocation=0;invocation<=ComponentExecutionTiers::native_promotion_threshold;++invocation)
        (void)tiers->promote_native_for_invocation(0);
    ComponentJobScheduler scheduler(runtime->program(),runtime->references(),runtime->roots(),runtime->tasks(),8,4096,128,
        runtime->environments(),runtime->roots(),runtime->module(),&host,runtime->cost_profile());
    const std::array<std::span<const std::uint64_t>,0> arguments{};
    auto submitted=scheduler.submit_synchronous_root(0,arguments,error,tiers,runtime->operations());VJ_TEST_REQUIRE(submitted);
    bool handed=false;
    for(unsigned turn=0;turn<64 && !handed;++turn){
        auto id=scheduler.pop(error);VJ_TEST_REQUIRE(id);
        auto step=scheduler.advance(*id,1,error);VJ_TEST_REQUIRE(step && step->boundary);
        if(step->boundary->action==ComponentJobFrames::Action::Effect){
            if(host.calls==0){

                VJ_TEST_REQUIRE(step->boundary->instruction==1);
                VJ_TEST_REQUIRE(host.calls>0);
                handed=true;

            }else{
                VJ_TEST_REQUIRE(step->boundary->instruction==1);
                handed=true;
            }
        }else VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);
    }
    VJ_TEST_REQUIRE(handed && host.calls>0);
    VJ_TEST_REQUIRE(scheduler.shutdown(error));
}
struct ImageFallbackTrace { bool observed = false; };
static void record_image_fallback(void* context, const char* phase, double) {
    auto* trace = static_cast<ImageFallbackTrace*>(context);
    if (trace && phase && std::string_view(phase) == "cpp.component-native-image.fallback") trace->observed = true;
}
static void invalid_native_image_falls_back_to_checked_owner() {
    std::string error;
    auto program=counter_program();
    auto emitted=ComponentBaselineCode::emit_image(program,error);VJ_TEST_REQUIRE(emitted);
    VJ_TEST_REQUIRE(ComponentBaselineCode::load_image(program,*emitted,error));
    ComponentNativeImage invalid=std::move(*emitted);
    invalid.emitter_version=2;
    VJ_TEST_REQUIRE(!ComponentBaselineCode::load_image(program,invalid,error));
    invalid.emitter_version=3; // Calls used the preceding unsynchronized budget ABI.
    VJ_TEST_REQUIRE(!ComponentBaselineCode::load_image(program,invalid,error));
    ImageFallbackTrace trace;
    auto runtime = ComponentJobRuntime::create(program, 64, 4096, error, {}, stdout, {},
        record_image_fallback, &trace, false, std::make_shared<const ComponentNativeImage>(invalid));
    VJ_TEST_REQUIRE(runtime && error.empty() && trace.observed);
    runtime.reset();
}
struct SiteLifetimeProbe {
    inline static unsigned live = 0;
    unsigned value = 0;
    SiteLifetimeProbe() { ++live; }
    ~SiteLifetimeProbe() { --live; }
};
static void site_table_allocation_preserves_visible_state() {
    StableSiteTable<unsigned> growing; growing.resize(2);
    auto retained_begin = growing.begin(); growing.resize(5);
    const auto end = growing.end(); unsigned visited = 0;
    while (retained_begin != end) { VJ_TEST_REQUIRE(visited < 2); ++visited; ++retained_begin; }
    VJ_TEST_REQUIRE(visited == 2);
    unsigned failures = 0;
    for (bool resize : {false, true}) {
        bool completed = false;
        for (int budget = 0; budget < 64; ++budget) {
            StableSiteTable<SiteLifetimeProbe> table;
            table.resize(5);
            auto* retained = &table[0]; retained->value = 42;
            VJ_TEST_REQUIRE(SiteLifetimeProbe::live == 5);
            fail_after = budget;
            bool oom = false;
            try { if (resize) table.resize(8); else (void)table.emplace_back(); }
            catch (const std::bad_alloc&) { oom = true; }
            fail_after = -1;
            if (oom) {
                ++failures;
                VJ_TEST_REQUIRE(table.size() == 5 && SiteLifetimeProbe::live == 5);
                if (resize) table.resize(8); else (void)table.emplace_back();
            } else completed = true;
            VJ_TEST_REQUIRE(table.size() == (resize ? 8 : 6));
            VJ_TEST_REQUIRE(SiteLifetimeProbe::live == table.size() && &table[0] == retained && retained->value == 42);
            if (completed) break;
        }
        VJ_TEST_REQUIRE(completed && SiteLifetimeProbe::live == 0);
    }
    VJ_TEST_REQUIRE(failures > 1);
    std::cout << "stable site publication sweep: " << failures << " failing points recovered\n";
}
static std::shared_ptr<CheckedLinkedProgramMetadata> linked_identity_fixture() {
    std::string error; auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    CheckedPackageId caller{}, target{}; caller.digest[0] = 141; target.digest[0] = 142;
    VJ_TEST_REQUIRE(metadata->add_package(caller, error) && metadata->add_package(target, error));
    VJ_TEST_REQUIRE(metadata->add_body({caller,0}, error) && metadata->add_body({target,0}, error));
    return metadata;
}
static void relocation_metadata_has_one_atomic_publication() {
    unsigned failures = 0;
    for (const bool populated : {false, true}) {
        bool completed = false;
        for (int budget = 0; budget < 64; ++budget) {
            std::string error; auto metadata = linked_identity_fixture();
            CheckedPackageId caller{}, target{}; caller.digest[0] = 141; target.digest[0] = 142;
            CheckedFunctionRelocation relocation{{caller,0},{target,0},4,1,0,false};
            if (populated) {
                auto prior = relocation; prior.caller_instruction = 3;
                VJ_TEST_REQUIRE(metadata->add_relocation(prior, error));
            }
            const auto prior_count = metadata->relocations().size();
            const auto* prior = metadata->relocation_target(relocation.caller,3);
            bool oom = false, added = false; fail_after = budget;
            try { added = metadata->add_relocation(relocation, error); }
            catch (const std::bad_alloc&) { oom = true; }
            fail_after = -1;
            if (oom) {
                ++failures;
                VJ_TEST_REQUIRE(metadata->relocations().size() == prior_count &&
                    !metadata->relocation_target(relocation.caller,4));
                added = metadata->add_relocation(relocation, error);
                if (!added) std::cerr << "relocation retry after OOM at " << budget << ": " << error << '\n';
                VJ_TEST_REQUIRE(added);
            } else { VJ_TEST_REQUIRE(added); completed = true; }
            VJ_TEST_REQUIRE(error.empty() && metadata->relocations().size() == prior_count+1);
            VJ_TEST_REQUIRE(metadata->relocation_target(relocation.caller,3) == prior);
            const auto* published = metadata->relocation_target(relocation.caller,4);
            VJ_TEST_REQUIRE(published && *published == relocation.target);
            auto duplicate = relocation; duplicate.target = relocation.caller;
            VJ_TEST_REQUIRE(!metadata->add_relocation(duplicate,error) && !error.empty());
            VJ_TEST_REQUIRE(metadata->relocations().size() == prior_count+1 && *published == relocation.target);
            std::string{}.swap(error);
            fail_after = 0; bool diagnostic_oom = false;
            try { (void)metadata->add_relocation(duplicate,error); }
            catch (const std::bad_alloc&) { diagnostic_oom = true; }
            fail_after = -1;
            VJ_TEST_REQUIRE(diagnostic_oom && metadata->relocations().size() == prior_count+1);
            for (unsigned invalid = 0; invalid < 4; ++invalid) {
                auto rejected = relocation; rejected.caller_instruction = 5;
                if (invalid == 0) rejected.caller.symbol = 1;
                if (invalid == 1) rejected.target.symbol = 1;
                if (invalid == 2) rejected.signature_word = 0;
                if (invalid == 3) rejected.argument_count = (1u<<20)+1;
                VJ_TEST_REQUIRE(!metadata->add_relocation(rejected,error) && !error.empty());
                VJ_TEST_REQUIRE(metadata->relocations().size() == prior_count+1 &&
                    !metadata->relocation_target(relocation.caller,5));
            }
            auto distinct = relocation; distinct.caller_instruction = 5;
            VJ_TEST_REQUIRE(metadata->add_relocation(distinct,error) && metadata->relocations().back().caller_instruction == 5);
            if (completed) break;
        }
        VJ_TEST_REQUIRE(completed);
    }
    VJ_TEST_REQUIRE(failures > 1);
    std::cout << "relocation metadata publication sweep: " << failures << " failing points recovered\n";
}
static void linked_function_binding_is_atomic() {
    unsigned failures = 0;
    for (const bool populated : {false,true}) {
        bool completed = false;
        for (int budget = 0; budget < 32; ++budget) {
            std::string error; auto metadata = linked_identity_fixture();
            auto linked = CheckedLinkedProgram::from_metadata(metadata,error);
            VJ_TEST_REQUIRE(linked);
            CheckedPackageId caller{}, target{}; caller.digest[0] = 141; target.digest[0] = 142;
            const CheckedFunctionId first{caller,0}, second{target,0};
            if (populated) VJ_TEST_REQUIRE(linked->bind_function_index(first,0,error));
            const auto binding = populated ? second : first; const unsigned index = populated ? 1 : 0;
            bool oom = false, bound = false; fail_after = budget;
            try { bound = linked->bind_function_index(binding,index,error); }
            catch (const std::bad_alloc&) { oom = true; }
            fail_after = -1;
            if (oom) {
                ++failures;
                VJ_TEST_REQUIRE(!linked->function_index(binding) && !linked->function_identity(index));
                VJ_TEST_REQUIRE(linked->bind_function_index(binding,index,error));
            } else { VJ_TEST_REQUIRE(bound); completed = true; }
            VJ_TEST_REQUIRE(linked->function_index(binding) == std::optional<std::uint32_t>(index) &&
                linked->function_identity(index) == std::optional<CheckedFunctionId>(binding));
            VJ_TEST_REQUIRE(!linked->bind_function_index(binding,index,error) && !error.empty());
            if (!populated) {
                VJ_TEST_REQUIRE(!linked->bind_function_index(second,0,error));
                VJ_TEST_REQUIRE(linked->bind_function_index(second,1,error));
            } else VJ_TEST_REQUIRE(linked->function_identity(0) == std::optional<CheckedFunctionId>(first));
            VJ_TEST_REQUIRE(linked->freeze(error));
            VJ_TEST_REQUIRE(!linked->bind_function_index(first,0,error));
            if (completed) break;
        }
        VJ_TEST_REQUIRE(completed);
    }
    VJ_TEST_REQUIRE(failures > 1);
    std::cout << "linked function binding sweep: " << failures << " failing points recovered\n";
}
static void export_catalog_publication_is_atomic() {
    unsigned failures=0; bool completed=false;
    for (long budget=0;budget<96 && !completed;++budget) {
        auto metadata=linked_identity_fixture(); std::string error;
        const auto target=metadata->body_order().back();
        const CheckedFunctionExport item{std::string(64,'a'),std::string(64,'x'),0,target};
        bool oom=false; fail_after=budget;
        try { completed=metadata->add_export(item,error); }
        catch (const std::bad_alloc&) { oom=true; }
        fail_after=-1;
        if (oom) {
            ++failures;
            VJ_TEST_REQUIRE(metadata->exports().empty() && !metadata->find_export(item.module_context,item.link_name,0));
            VJ_TEST_REQUIRE(metadata->add_export(item,error));
        }
        VJ_TEST_REQUIRE(metadata->exports().size()==1 &&
            metadata->find_export(item.module_context,item.link_name,0)==std::optional{target});
    }
    VJ_TEST_REQUIRE(completed && failures>3);
    std::cout << "dependency export publication: " << failures << " allocation failures recovered\n";
}
static void linked_runtime_retains_one_metadata_owner() {
    std::string error;
    VJ_TEST_REQUIRE(!CheckedLinkedProgram::from_metadata({},error) && !error.empty());
    VJ_TEST_REQUIRE(!CheckedLinkedProgram::from_metadata(std::make_shared<CheckedLinkedProgramMetadata>(),error));
    auto metadata = linked_identity_fixture();
    CheckedPackageId caller{}, target{}; caller.digest[0] = 141; target.digest[0] = 142;
    const CheckedFunctionId first{caller,0}, second{target,0};
    VJ_TEST_REQUIRE(metadata->add_relocation({first,second,4,1,0,false},error));
    const auto* packages = &metadata->packages(); const auto* bodies = &metadata->bodies();
    const auto* relocations = &metadata->relocations();
    const auto* target_pointer = metadata->relocation_target(first,4);
    std::weak_ptr<CheckedLinkedProgramMetadata> weak = metadata;
    auto linked = CheckedLinkedProgram::from_metadata(metadata,error); VJ_TEST_REQUIRE(linked);
    VJ_TEST_REQUIRE(&linked->packages() == packages && &linked->bodies() == bodies && &linked->relocations() == relocations);
    metadata.reset(); VJ_TEST_REQUIRE(!weak.expired());
    fail_after = 0;
    VJ_TEST_REQUIRE(linked->relocation_target(first,4) == target_pointer &&
        linked->relocation_target(first,5) == nullptr);
    fail_after = -1;
    VJ_TEST_REQUIRE(linked->validate_call(first,4,second,error));
    VJ_TEST_REQUIRE(!linked->validate_call(first,4,first,error));
    VJ_TEST_REQUIRE(!linked->validate_call(first,5,second,error));
    VJ_TEST_REQUIRE(linked->validate_call(first,5,first,error));
    VJ_TEST_REQUIRE(!linked->validate_call({caller,1},5,first,error));
    VJ_TEST_REQUIRE(!linked->validate_call(first,5,{caller,1},error));
    VJ_TEST_REQUIRE(!linked->freeze(error));
    VJ_TEST_REQUIRE(linked->bind_function_index(first,0,error) && linked->bind_function_index(second,1,error));
    VJ_TEST_REQUIRE(linked->freeze(error)); linked.reset(); VJ_TEST_REQUIRE(weak.expired());
}
static void primary_package_selection_requires_authenticated_identity() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_FUNCTION, {0})}, {1}, error);
    VJ_TEST_REQUIRE(graph);
    const auto make_tables = [&](std::initializer_list<int> values) {
        CheckedProgramTables tables; tables.checked_types_ = *graph;
        for (const auto value : values) {
            tables.function_signatures_.push_back(*graph->identity(1));
            tables.function_results_.push_back(*graph->identity(0));
            CheckedProgramTables::append_candidate_string(tables.function_names_, "ownerConstant" + std::to_string(value));
            auto& body = tables.functions_.emplace_back();
            body.descriptor.value_count = 1; body.descriptor.result_type = VJ_CPP_SCALAR_INT;
            body.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=value}};
            body.blocks = {{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
        }
        return tables;
    };
    CheckedPackageId first{}, second{}, foreign{};
    first.digest[0] = 131; second.digest[0] = 132; foreign.digest[0] = 133;
    auto first_owner = CheckedSourceProgram::publish_tables(make_tables({42}), error);
    auto second_owner = CheckedSourceProgram::publish_tables(make_tables({7}), error);
    VJ_TEST_REQUIRE(first_owner && second_owner);
    // Projected complete table owners isolate identity selection, not AST or
    // manifest checking. Real imported source/artifact gates remain separate.
    for (unsigned mode = 0; mode < 9; ++mode) {
        const bool single = mode == 2 || mode == 4;
        const bool empty = mode == 6;
        const bool swapped = mode == 1;
        const bool valid = mode < 3;
        auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
        std::vector<CheckedSourceProgram::StorageSource> packages;
        std::array<std::uint8_t,32> generation{}; generation[0] = 134;
        if (!empty) {
            VJ_TEST_REQUIRE(metadata->add_package(first, error) && metadata->add_body({first,0}, error));
            packages.push_back(fixture_storage(first,generation,first_owner));
            if (!single) {
                VJ_TEST_REQUIRE(metadata->add_package(second, error) && metadata->add_body({second,0}, error));
                packages.push_back(fixture_storage(second,generation,second_owner));
            }
        }
        if (swapped) { VJ_TEST_REQUIRE(metadata->replace_body_order({{second,0},{first,0}}, error)); std::reverse(packages.begin(),packages.end()); }
        if (mode < 2 || mode >= 7) metadata->set_primary_package(swapped ? second : first, 1);
        if (mode == 4 || mode == 5) metadata->set_primary_package(foreign, 1);
        if (mode < 2) VJ_TEST_REQUIRE(metadata->primary_package() && !metadata->single_package());
        // Invalid relocation capability metadata must reject during component
        // publication even when these projected owners never enter a call body.
        if (mode >= 7) VJ_TEST_REQUIRE(metadata->add_relocation({{first,0},{second,0},0,
            mode == 7 ? *graph->identity(0) : *graph->identity(1),0,mode == 8},error));
        auto tables = single || empty ? make_tables({42}) : (swapped ? make_tables({7,42}) : make_tables({42,7}));
                auto source = CheckedSourceProgram::publish_tables(std::move(tables), error, nullptr,
            CheckedSourceProgram::PublicationTier::Baseline, nullptr, {}, {}, {}, metadata);
        VJ_TEST_REQUIRE(source);
        auto program = CheckedComponentProgram::freeze(source, 4096, error);
        if (!valid) {
            const auto expected = mode == 7 ? "signature differs" : mode == 8 ? "asynchronous contract" :
                mode == 4 || mode == 5 ? "authenticated primary package owner" : "explicit primary owner";
            VJ_TEST_REQUIRE(!program && error.find(expected) != std::string::npos);
            continue;
        }
        if (!program) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(program && error.empty());
        const auto primary = swapped ? second : first;
        VJ_TEST_REQUIRE(program->primary_package_unit() && program->primary_package_unit()->identity() == primary);
        VJ_TEST_REQUIRE(program->function_matches_owner(0, {primary,0}));
        const auto linked = program->linked_program();
        VJ_TEST_REQUIRE(linked && linked->frozen());
        fail_after = 0;
        VJ_TEST_REQUIRE(linked->function_index({primary,0}) == 0);
        VJ_TEST_REQUIRE(!linked->function_index({primary,1}) && !linked->function_index({foreign,0}));
        if (!single) VJ_TEST_REQUIRE(linked->function_index({swapped ? first : second,0}) == 1);
        fail_after = -1;
        if (!single) VJ_TEST_REQUIRE(program->function_matches_owner(1, {swapped ? first : second,0}));
        auto session = ComponentProductSession::create(program, 32, 4096, error);
        VJ_TEST_REQUIRE(session && session->execute(error));
        auto result = session->submit(0, error);
        VJ_TEST_REQUIRE(result && scalar(*result) == (swapped ? 7 : 42));
        if (!single) {
            result = session->submit(1, error);
            VJ_TEST_REQUIRE(result && scalar(*result) == (swapped ? 42 : 7));
        }
        VJ_TEST_REQUIRE(session->close(error));
    }
    std::cout << "primary package identity/canonical resolver selection: nine cases passed\n";
}
static std::shared_ptr<const CheckedComponentProgram> projected_lazy_component() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_FUNCTION, {0})}, {1}, error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables; tables.checked_types_ = *graph;
    tables.function_signatures_ = {*graph->identity(1), *graph->identity(1), *graph->identity(1)};
    tables.function_results_ = {*graph->identity(0), *graph->identity(0), *graph->identity(0)};
    tables.function_names_ = {"projectionEntry", "projectionDeferred", "projectionClosure"}; tables.functions_.resize(3);
    auto& entry = tables.functions_[0]; entry.descriptor.value_count = 1; entry.descriptor.result_type = VJ_CPP_SCALAR_INT;
    entry.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=42}};
    entry.blocks = {{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    tables.functions_[2] = entry;
    tables.functions_[1].descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
    tables.functions_[1].descriptor.result_type = VJ_CPP_SCALAR_INT;
    auto owner = CheckedSourceProgram::publish_tables(tables, error); VJ_TEST_REQUIRE(owner);
    CheckedPackageId package{}; package.digest[0] = 111;
    std::array<std::uint8_t,32> generation{}; generation[0] = 112;
    auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    VJ_TEST_REQUIRE(metadata->add_package(package, error));
    for (unsigned n = 0; n < 3; ++n) VJ_TEST_REQUIRE(metadata->add_body({package,n}, error));
    metadata->set_primary_package(package, 3);
    auto packages = std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
        std::vector<CheckedSourceProgram::StorageSource>{fixture_storage(package,generation,owner)});
    auto source = CheckedSourceProgram::publish_linked_storage(fixture_storage_inputs(*packages),*metadata,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,packages);
    if (!source) std::cerr << error << '\n'; VJ_TEST_REQUIRE(source);
    auto program = CheckedComponentProgram::freeze(source, 4096, error);
    if (!program) std::cerr << error << '\n'; VJ_TEST_REQUIRE(program);
    VJ_TEST_REQUIRE(program->ensure_function_plan(2, error));
    VJ_TEST_REQUIRE(!program->functions()[2].executable->closure_code);
    CheckedFunctionTables body; body.descriptor.value_count = 4; body.descriptor.local_count = 1;
    body.descriptor.result_type = VJ_CPP_SCALAR_INT;
    body.value_type_roots = {*graph->identity(1), *graph->identity(0), *graph->identity(1), *graph->identity(0)}; body.local_type_roots = {*graph->identity(0)};
    body.instructions = {{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=0},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.left=0,.target_function=0},
        {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=2,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=2},
        {.opcode=VJ_CPP_OPCODE_CALL_INDIRECT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.left=2}};
    body.blocks = {{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_INT}}};
    // This fixture isolates component projection of an already-published
    // checked body. It does not certify AST lowering or package admission parity.
    VJ_TEST_REQUIRE(source->publish_materialized_body(1, body, {}, error));
    static_assert(std::is_same_v<decltype(source->admitted_storage_types()),
        const std::vector<std::vector<ScalarType>>&>);
    VJ_TEST_REQUIRE(source->admitted_storage_types()[1] == std::vector<ScalarType>(
        {ScalarType::Function, ScalarType::Int, ScalarType::Function, ScalarType::Int}));
    VJ_TEST_REQUIRE(!std::atomic_load(&program->functions()[1].certificate->body));
    return program;
}
static void component_body_activation_is_transactional() {
    unsigned failures = 0; bool completed = false;
    for (int budget = 0; budget < 256; ++budget) {
        auto program = projected_lazy_component();
        auto canonical = program->source()->published_materialized_body(1);
        std::string error; bool oom = false; bool first = false;
        fail_after = budget;
        try { first = program->ensure_function_plan(1, error); }
        catch (const std::bad_alloc&) { oom = true; }
        fail_after = -1;
        const auto activated = std::atomic_load(&program->functions()[1].certificate->body);
        if (!activated) {
            VJ_TEST_REQUIRE(program->functions()[1].local_base == 0 && program->functions()[1].direct_indices.empty());
            VJ_TEST_REQUIRE(program->direct_sites().size() == 0 && program->closure_sites().size() == 0 && program->indirect_sites().size() == 0 && !program->functions()[1].executable);
            VJ_TEST_REQUIRE(!program->functions()[2].executable->closure_code);
        } else {
            VJ_TEST_REQUIRE(activated == canonical && program->functions()[1].local_base == 4);
            VJ_TEST_REQUIRE(program->functions()[1].direct_indices.size() == 4 && program->direct_sites().size() == 1 && program->closure_sites().size() == 1 && program->indirect_sites().size() == 1);
        }
        if (oom) { ++failures; VJ_TEST_REQUIRE(program->ensure_function_plan(1, error)); }
        else { VJ_TEST_REQUIRE(first && error.empty()); completed = true; }
        VJ_TEST_REQUIRE(std::atomic_load(&program->functions()[1].certificate->body) == canonical);
        // Re-publishing the same checked body must retain a plan whose frame
        // includes both SSA values and local slots.
        const auto held_plan=program->function_plan(1,error);VJ_TEST_REQUIRE(held_plan);
        CheckedExecutableBodyJobRegistry::Result duplicate;
        duplicate.body=canonical;duplicate.resources=program->executable_body_resources(1);
        VJ_TEST_REQUIRE(program->publish_deferred_body(1,std::move(duplicate),error));
        VJ_TEST_REQUIRE(program->function_plan(1,error)==held_plan);
        VJ_TEST_REQUIRE(program->functions()[1].executable->direct_indices[1] == 0);
        VJ_TEST_REQUIRE(program->direct_sites().size() == 1 && program->closure_sites().size() == 1 && program->indirect_sites().size() == 1);
        VJ_TEST_REQUIRE(program->functions()[1].executable->closure_indices[2] == 0 && program->functions()[1].executable->indirect_indices[3] == 0);
        VJ_TEST_REQUIRE(program->functions()[2].executable->closure_code && program->functions()[2].certificate->closure_code);
        auto session = ComponentProductSession::create(program, 32, 4096, error); VJ_TEST_REQUIRE(session && session->execute(error));
        auto result = session->submit(1, error); if (!result) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(result && scalar(*result) == 42 && session->close(error));
        if (completed) break;
    }
    VJ_TEST_REQUIRE(completed && failures > 1);
    ComponentClosureCodeFlag flag; auto plan_flag = flag; const auto certificate_flag = flag;
    flag = true; VJ_TEST_REQUIRE(plan_flag && certificate_flag);
    std::cout << "component body activation sweep: " << failures << " failing points recovered\n";
}
static void provisional_shared_locals_do_not_poison_complete_body() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_FUNCTION, {0})}, {1}, error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables; tables.checked_types_ = *graph;
    tables.function_signatures_ = {*graph->identity(1), *graph->identity(1)};
    tables.function_results_ = {*graph->identity(0), *graph->identity(0)};
    tables.function_names_ = {"sharedEntry", "sharedDeferred"}; tables.functions_.resize(2);
    auto& entry = tables.functions_[0]; entry.descriptor.value_count = 1; entry.descriptor.result_type = VJ_CPP_SCALAR_INT;
    entry.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=42}};
    entry.blocks = {{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    tables.functions_[1].descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
    tables.functions_[1].descriptor.result_type = VJ_CPP_SCALAR_INT;
    auto owner = CheckedSourceProgram::publish_tables(tables, error); VJ_TEST_REQUIRE(owner);
    CheckedPackageId package{}; package.digest[0] = 121;
    std::array<std::uint8_t,32> generation{}; generation[0] = 122;
    auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
    VJ_TEST_REQUIRE(metadata->add_package(package, error));
    for (unsigned n = 0; n < 2; ++n) VJ_TEST_REQUIRE(metadata->add_body({package,n}, error));
    metadata->set_primary_package(package, 2);
    auto packages = std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
        std::vector<CheckedSourceProgram::StorageSource>{fixture_storage(package,generation,owner)});
    auto source = CheckedSourceProgram::publish_linked_storage(fixture_storage_inputs(*packages),*metadata,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,packages);
    VJ_TEST_REQUIRE(source);
    auto program = CheckedComponentProgram::freeze(source, 4096, error); VJ_TEST_REQUIRE(program);
    // A checked declaration is not an executable body. Lookup must allocate
    // nothing and leave lowering to the existing demand boundary.
    VJ_TEST_REQUIRE(program->body_certificate(1) && !program->body_certificate(1)->body);
    fail_after = 0;
    const auto missing_body = program->executable_body(1);
    fail_after = -1;
    VJ_TEST_REQUIRE(!missing_body && source->function_is_lazy(1));
    std::vector<std::uint8_t> flags{7};
    VJ_TEST_REQUIRE(!program->ensure_shared_locals(1, flags, error));
    VJ_TEST_REQUIRE(flags == std::vector<std::uint8_t>{7} && !error.empty());
    CheckedFunctionTables body; body.descriptor.value_count = 2; body.descriptor.local_count = 1;
    body.descriptor.result_type = VJ_CPP_SCALAR_INT;
    body.value_type_roots = {*graph->identity(0), *graph->identity(1)}; body.local_type_roots = {*graph->identity(0)};
    body.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=42},
        {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_INT,.left=0},
        {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=1,.reserved2=1}};
    body.blocks = {{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    auto captures = std::make_shared<const std::vector<VjCppScalarCfgCapture>>(
        std::vector<VjCppScalarCfgCapture>{{.scalar_type=VJ_CPP_SCALAR_INT,.mode=VJ_CPP_CAPTURE_SHARED_CELL}});
    auto types = std::make_shared<const std::vector<std::uint32_t>>(std::vector<std::uint32_t>{*graph->identity(0)});
    {
        std::lock_guard lock(background_allocation_pause.mutex);
        background_allocation_pause.entered = false; background_allocation_pause.released = false;
    }
    background_allocation_pause.armed.store(true);
    auto publishing = std::async(std::launch::async, [&] {
        std::string detail; return source->publish_materialized_body(1, body, {{}, captures, types}, detail);
    });
    {
        std::unique_lock lock(background_allocation_pause.mutex);
        VJ_TEST_REQUIRE(background_allocation_pause.changed.wait_for(lock, std::chrono::seconds(5),
            [&] { return background_allocation_pause.entered; }));
    }
    std::promise<void> reading; auto started = reading.get_future();
    auto reader = std::async(std::launch::async, [&] {
        std::string detail; std::vector<std::uint8_t> result;
        reading.set_value();
        return program->ensure_shared_locals(1, result, detail) && detail.empty() && result.size() == 1 && result[0] == 1;
    });
    started.wait();
    const bool blocked = reader.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout;
    {
        std::lock_guard lock(background_allocation_pause.mutex);
        background_allocation_pause.released = true; background_allocation_pause.changed.notify_all();
    }
    VJ_TEST_REQUIRE(publishing.wait_for(std::chrono::seconds(5)) == std::future_status::ready && publishing.get());
    VJ_TEST_REQUIRE(reader.wait_for(std::chrono::seconds(5)) == std::future_status::ready && reader.get() && blocked);
    VJ_TEST_REQUIRE(program->ensure_shared_locals(1, flags, error));
    VJ_TEST_REQUIRE(flags.size() == 1 && flags[0] == 1 && error.empty());
    const auto published = source->published_materialized_body(1);
    VJ_TEST_REQUIRE(published && published->descriptor.entry_block != VJ_CPP_LAZY_FUNCTION_ENTRY);
    fail_after = 0;
    const auto complete_body = program->executable_body(1);
    const auto eager_body = program->executable_body(0);
    const auto invalid_body = program->executable_body(UINT32_MAX);
    fail_after = -1;
    VJ_TEST_REQUIRE(complete_body.get() == published.get() && eager_body && !invalid_body);
}
static void shared_local_owner_has_strong_output_and_distinct_directions() {
    auto program = test::component_environment_program();
    std::string error;
    auto source = program->source();
    unsigned failures = 0; bool completed = false;
    for (int budget = 0; budget < 16; ++budget) {
        std::vector<std::uint8_t> flags{7}; bool oom = false; bool first = false;
        fail_after = budget;
        try { first = source->shared_local_bitmap(0, {}, flags, error); }
        catch (const std::bad_alloc&) { oom = true; }
        fail_after = -1;
        if (oom) {
            ++failures; VJ_TEST_REQUIRE(flags == std::vector<std::uint8_t>{7});
            VJ_TEST_REQUIRE(source->shared_local_bitmap(0, {}, flags, error));
        } else { VJ_TEST_REQUIRE(first && error.empty()); completed = true; }
        VJ_TEST_REQUIRE(flags.size() == 2 && flags[0] && flags[1]);
        if (completed) break;
    }
    VJ_TEST_REQUIRE(completed && failures > 0);
    std::vector<std::uint8_t> incoming;
    VJ_TEST_REQUIRE(source->shared_local_bitmap(1, {}, incoming, error) && incoming.size() == 1 && incoming[0]);
    VJ_TEST_REQUIRE(source->shared_local_bitmap(3, {}, incoming, error) && incoming.size() == 1 && !incoming[0]);
    const std::array<std::uint32_t,1> invalid{UINT32_MAX}; incoming = {7};
    VJ_TEST_REQUIRE(!source->shared_local_bitmap(1, invalid, incoming, error));
    VJ_TEST_REQUIRE(!error.empty() && incoming == std::vector<std::uint8_t>{7});
    std::cout << "source shared-local bitmap sweep: " << failures << " failing points recovered\n";
}
static void deferred_lowering_allocation_failure_is_retryable() {
    using Registry = CheckedExecutableBodyJobRegistry;
    std::string error;
    CheckedPackageId package{}; package.digest[0] = 81;
    std::array<std::uint8_t, 32> generation{}; generation[0] = 82;
    CheckedBodyRequest request{}; request.package = package; request.package_generation = generation;
    request.function.package = package; request.function.symbol = 4;
    auto body = std::make_shared<const CheckedFunctionTables>();
    auto literals = std::make_shared<CheckedProgramLiterals>();
    VJ_TEST_REQUIRE(literals->append("job resource", error));
    Registry::Result valid{body, {}, false, {literals, {}, {}}};
    Registry registry;
    VJ_TEST_REQUIRE(registry.register_generation(package, generation, error));
    unsigned calls = 0;
    const Registry::Lowerer lower = [&](const CheckedBodyRequest&) {
        if (++calls == 1) throw std::bad_alloc();
        return valid;
    };
    bool oom = false;
    try { (void)registry.get_or_lower(request, lower); }
    catch (const std::bad_alloc&) { oom = true; }
    VJ_TEST_REQUIRE(oom && calls == 1 && !registry.published_body(request.function));
    auto recovered = registry.get_or_lower(request, lower);
    VJ_TEST_REQUIRE(recovered.succeeded() && recovered.body == body && recovered.resources.literals == literals);
    VJ_TEST_REQUIRE(registry.get_or_lower(request, lower).body == body && calls == 2);
    auto source = counter_program()->source();
    calls = 0;
    const std::function<Registry::Result()> source_lower = [&] {
        if (++calls == 1) throw std::bad_alloc();
        return valid;
    };
    oom = false;
    try { (void)source->request_deferred_body_result(4, source_lower); }
    catch (const std::bad_alloc&) { oom = true; }
    VJ_TEST_REQUIRE(oom && calls == 1);
    VJ_TEST_REQUIRE(source->request_deferred_body_result(4, source_lower).body == body);
    VJ_TEST_REQUIRE(source->request_deferred_body_result(4, source_lower).body == body && calls == 2);
    request.function.symbol = 5;
    unsigned rejected_calls = 0;
    const Registry::Lowerer reject = [&](const CheckedBodyRequest&) {
        ++rejected_calls; return Registry::Result{nullptr, "invalid checked body", false, {}};
    };
    for (unsigned n = 0; n < 4; ++n)
        VJ_TEST_REQUIRE(registry.get_or_lower(request, reject).error == "invalid checked body");
    VJ_TEST_REQUIRE(rejected_calls == 1);
    rejected_calls = 0;
    const std::function<Registry::Result()> source_reject = [&] {
        ++rejected_calls; return Registry::Result{nullptr, "invalid checked body", false, {}};
    };
    for (unsigned n = 0; n < 4; ++n)
        VJ_TEST_REQUIRE(source->request_deferred_body_result(3, source_reject).error == "invalid checked body");
    VJ_TEST_REQUIRE(rejected_calls == 1);
    unsigned failures = 0;
    bool completed = false;
    for (int budget = 0; budget < 32; ++budget) {
        Registry candidate;
        VJ_TEST_REQUIRE(candidate.register_generation(package, generation, error));
        unsigned lower_calls = 0;
        bool inject = true;
        const Registry::Lowerer publish = [&](const CheckedBodyRequest&) {
            ++lower_calls;
            if (inject) fail_after = budget;
            return valid;
        };
        oom = false;
        Registry::Result first;
        try { first = candidate.get_or_lower(request, publish); }
        catch (const std::bad_alloc&) { oom = true; }
        fail_after = -1;
        if (!oom) { VJ_TEST_REQUIRE(first.succeeded()); completed = true; break; }
        ++failures;
        VJ_TEST_REQUIRE(!candidate.published_body(request.function));
        VJ_TEST_REQUIRE(!candidate.published_resources(request.function).literals);
        inject = false;
        auto retry = candidate.get_or_lower(request, publish);
        VJ_TEST_REQUIRE(retry.succeeded() && retry.body == body && retry.resources.literals == literals);
        VJ_TEST_REQUIRE(candidate.published_body(request.function) == body);
        VJ_TEST_REQUIRE(candidate.published_resources(request.function).literals == literals && lower_calls == 2);
    }
    VJ_TEST_REQUIRE(completed && failures > 0);
    std::cout << "deferred registry publication sweep: " << failures << " failing points recovered\n";
}
static void deferred_job_admission_and_diagnostic_failures_recover() {
    using Registry = CheckedExecutableBodyJobRegistry;
    unsigned admission_failures = 0;
    for (bool direct_source : {false, true}) {
        bool completed = false;
        for (int budget = 0; budget < 64; ++budget) {
            Registry registry;
            std::string error;
            CheckedPackageId package{}; package.digest[0] = 101;
            std::array<std::uint8_t, 32> generation{}; generation[0] = 102;
            VJ_TEST_REQUIRE(registry.register_generation(package, generation, error));
            CheckedBodyRequest request{}; request.package = package; request.package_generation = generation;
            request.function.package = package; request.function.symbol = 4;
            auto source = counter_program()->source();
            auto body = std::make_shared<const CheckedFunctionTables>();
            unsigned calls = 0;
            const Registry::Lowerer lower = [&](const CheckedBodyRequest&) {
                ++calls; return Registry::Result{body, {}, false, {}};
            };
            const std::function<Registry::Result()> source_lower = [&] {
                ++calls; return Registry::Result{body, {}, false, {}};
            };
            const auto demand = [&] {
                return direct_source ? source->request_deferred_body_result(4, source_lower)
                    : registry.get_or_lower(request, lower);
            };
            fail_after = budget;
            bool oom = false;
            Registry::Result first;
            try { first = demand(); }
            catch (const std::bad_alloc&) { oom = true; }
            fail_after = -1;
            if (!oom) { VJ_TEST_REQUIRE(first.body == body); completed = true; break; }
            ++admission_failures;
            if (!direct_source) VJ_TEST_REQUIRE(!registry.published_body(request.function));
            VJ_TEST_REQUIRE(demand().body == body);
            const auto completed_calls = calls;
            fail_after = 0;
            Registry::Result cached;
            bool cache_oom = false;
            try { cached = demand(); }
            catch (const std::bad_alloc&) { cache_oom = true; }
            fail_after = -1;
            VJ_TEST_REQUIRE(!cache_oom && cached.body == body && calls == completed_calls);
        }
        VJ_TEST_REQUIRE(completed);
        Registry registry;
        std::string error;
        CheckedPackageId package{}; package.digest[0] = 103;
        std::array<std::uint8_t, 32> generation{}; generation[0] = 104;
        VJ_TEST_REQUIRE(registry.register_generation(package, generation, error));
        CheckedBodyRequest request{}; request.package = package; request.package_generation = generation;
        request.function.package = package; request.function.symbol = 4;
        auto source = counter_program()->source();
        auto body = std::make_shared<const CheckedFunctionTables>();
        const std::runtime_error failure(std::string(80, 'e'));
        unsigned calls = 0;
        const auto diagnostic = [&]() -> Registry::Result {
            if (++calls == 1) { fail_after = 0; throw failure; }
            return {body, {}, false, {}};
        };
        const Registry::Lowerer lower = [&](const CheckedBodyRequest&) { return diagnostic(); };
        const std::function<Registry::Result()> source_lower = diagnostic;
        const auto demand = [&] {
            return direct_source ? source->request_deferred_body_result(4, source_lower)
                : registry.get_or_lower(request, lower);
        };
        bool oom = false;
        try { (void)demand(); }
        catch (const std::bad_alloc&) { oom = true; }
        fail_after = -1;
        VJ_TEST_REQUIRE(oom && demand().body == body && calls == 2);
    }
    VJ_TEST_REQUIRE(admission_failures > 2);
    std::cout << "deferred job admission sweep: " << admission_failures << " failing points recovered\n";
}
static void deferred_lowering_concurrent_recovery() {
    using Registry = CheckedExecutableBodyJobRegistry;
    for (bool direct_source : {false, true}) {
        for (unsigned round = 0; round < 8; ++round) {
            Registry registry;
            std::string error;
            CheckedPackageId package{}; package.digest[0] = 91;
            std::array<std::uint8_t, 32> generation{}; generation[0] = 92;
            VJ_TEST_REQUIRE(registry.register_generation(package, generation, error));
            CheckedBodyRequest request{}; request.package = package; request.package_generation = generation;
            request.function.package = package; request.function.symbol = 4;
            auto source = counter_program()->source();
            auto body = std::make_shared<const CheckedFunctionTables>();
            std::atomic<unsigned> calls{0};
            std::mutex mutex; std::condition_variable changed; bool entered = false, released = false;
            const auto lower = [&]() -> Registry::Result {
                if (calls.fetch_add(1) == 0) {
                    std::unique_lock lock(mutex); entered = true; changed.notify_all();
                    changed.wait(lock, [&] { return released; });
                    throw std::bad_alloc();
                }
                return {body, {}, false, {}};
            };
            const Registry::Lowerer package_lower = [&](const CheckedBodyRequest&) { return lower(); };
            const std::function<Registry::Result()> source_lower = lower;
            const auto demand = [&] {
                return direct_source ? source->request_deferred_body_result(4, source_lower)
                    : registry.get_or_lower(request, package_lower);
            };
            const auto observe = [&] {
                try { VJ_TEST_REQUIRE(demand().body == body); return false; }
                catch (const std::bad_alloc&) { return true; }
            };
            std::array<std::future<bool>, 4> readers;
            readers[0] = std::async(std::launch::async, observe);
            {
                std::unique_lock lock(mutex);
                VJ_TEST_REQUIRE(changed.wait_for(lock, std::chrono::seconds(5), [&] { return entered; }));
            }
            for (unsigned n = 1; n < readers.size(); ++n) readers[n] = std::async(std::launch::async, observe);
            { std::lock_guard lock(mutex); released = true; changed.notify_all(); }
            unsigned failed_readers = 0;
            for (auto& reader : readers) {
                VJ_TEST_REQUIRE(reader.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
                failed_readers += reader.get();
            }
            // A late reader may start the one successful retry. Every caller
            // either observes the original failed job or that canonical retry.
            VJ_TEST_REQUIRE(failed_readers > 0 && demand().body == body && calls.load() == 2);
        }
    }
    Registry registry;
    std::string error;
    CheckedPackageId package{}; package.digest[0] = 93;
    std::array<std::uint8_t, 32> generation{}; generation[0] = 94;
    VJ_TEST_REQUIRE(registry.register_generation(package, generation, error));
    CheckedBodyRequest request{}; request.package = package; request.package_generation = generation;
    request.function.package = package; request.function.symbol = 4;
    std::mutex mutex; std::condition_variable changed; bool entered = false, released = false;
    const Registry::Lowerer old_lower = [&](const CheckedBodyRequest&) -> Registry::Result {
        std::unique_lock lock(mutex); entered = true; changed.notify_all();
        changed.wait(lock, [&] { return released; }); throw std::bad_alloc();
    };
    auto old = std::async(std::launch::async, [&] {
        try { (void)registry.get_or_lower(request, old_lower); return false; }
        catch (const std::bad_alloc&) { return true; }
    });
    {
        std::unique_lock lock(mutex);
        VJ_TEST_REQUIRE(changed.wait_for(lock, std::chrono::seconds(5), [&] { return entered; }));
    }
    auto other_generation = generation; ++other_generation[0];
    VJ_TEST_REQUIRE(registry.register_generation(package, other_generation, error));
    VJ_TEST_REQUIRE(registry.register_generation(package, generation, error));
    unsigned new_calls = 0;
    const Registry::Lowerer new_lower = [&](const CheckedBodyRequest&) {
        ++new_calls; return Registry::Result{nullptr, "replacement structural rejection", false, {}};
    };
    VJ_TEST_REQUIRE(!registry.get_or_lower(request, new_lower).succeeded());
    { std::lock_guard lock(mutex); released = true; changed.notify_all(); }
    VJ_TEST_REQUIRE(old.wait_for(std::chrono::seconds(5)) == std::future_status::ready && old.get());
    VJ_TEST_REQUIRE(registry.get_or_lower(request, new_lower).error == "replacement structural rejection" && new_calls == 1);
}
static void deferred_registry_uses_canonical_resources() {
    using Registry = CheckedExecutableBodyJobRegistry;
    Registry registry;
    std::string error;
    CheckedPackageId package{}; package.digest[0] = 95;
    std::array<std::uint8_t, 32> generation{}; generation[0] = 96;
    VJ_TEST_REQUIRE(registry.register_generation(package, generation, error));
    CheckedBodyRequest request{}; request.package = package; request.package_generation = generation;
    request.function.package = package; request.function.symbol = 4; request.body_fingerprint[0] = 1;
    auto body = std::make_shared<const CheckedFunctionTables>();
    auto losing_literals = std::make_shared<CheckedProgramLiterals>();
    auto winning_literals = std::make_shared<CheckedProgramLiterals>();
    VJ_TEST_REQUIRE(losing_literals->append("losing pool", error) && winning_literals->append("canonical pool", error));
    std::mutex mutex; std::condition_variable changed; bool entered = false, released = false;
    const Registry::Lowerer pending = [&](const CheckedBodyRequest&) {
        std::unique_lock lock(mutex); entered = true; changed.notify_all();
        changed.wait(lock, [&] { return released; });
        return Registry::Result{body, {}, false, {losing_literals, {}, {}}};
    };
    auto first = std::async(std::launch::async, [&] { return registry.get_or_lower(request, pending); });
    {
        std::unique_lock lock(mutex);
        VJ_TEST_REQUIRE(changed.wait_for(lock, std::chrono::seconds(5), [&] { return entered; }));
    }
    auto competing = request; competing.body_fingerprint[0] = 2;
    const Registry::Lowerer winner = [&](const CheckedBodyRequest&) {
        return Registry::Result{body, {}, false, {winning_literals, {}, {}}};
    };
    auto canonical = registry.get_or_lower(competing, winner);
    { std::lock_guard lock(mutex); released = true; changed.notify_all(); }
    VJ_TEST_REQUIRE(first.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    auto finished = first.get();
    VJ_TEST_REQUIRE(canonical.succeeded() && finished.succeeded() && canonical.body == finished.body);
    VJ_TEST_REQUIRE(finished.resources.literals == canonical.resources.literals);
    VJ_TEST_REQUIRE(registry.published_resources(request.function).literals == canonical.resources.literals);
}
static void generation_leases_linearize_with_publication() {
    constexpr unsigned rounds = 256;
    constexpr unsigned readers = 4;
    constexpr unsigned acquisitions = 128;
    auto program = counter_program();
    std::vector<std::shared_ptr<ComponentJobRuntime>> runtimes;
    std::string error;
    for (unsigned i = 0; i <= rounds; ++i) {
        auto runtime = ComponentJobRuntime::create(program, 8, 256, error);
        VJ_TEST_REQUIRE(runtime); runtimes.push_back(std::move(runtime));
    }
    ComponentRuntimeGenerationOwner owner;
    VJ_TEST_REQUIRE(!owner.acquire(error) && error == "no runtime generation has been published");
    ComponentRuntimeGenerationOwner::Retired retired;
    VJ_TEST_REQUIRE(owner.publish(runtimes[0], retired, error));
    std::barrier phase(readers + 1);
    std::atomic<unsigned> failures{0};
    std::vector<std::thread> workers;
    for (unsigned reader = 0; reader < readers; ++reader) {
        workers.emplace_back([&] {
            for (unsigned round = 0; round < rounds; ++round) {
                phase.arrive_and_wait();
                for (unsigned i = 0; i < acquisitions; ++i) {
                    std::string local_error;
                    auto lease = owner.acquire(local_error);
                    if (!lease || !local_error.empty() || lease.epoch() < round + 1 ||
                        lease.epoch() > round + 2 || lease.runtime() != runtimes[lease.epoch() - 1])
                        failures.fetch_add(1, std::memory_order_relaxed);
                }
                phase.arrive_and_wait();
            }
        });
    }
    for (unsigned round = 0; round < rounds; ++round) {
        phase.arrive_and_wait();
        VJ_TEST_REQUIRE(owner.publish(runtimes[round + 1], retired, error));
        phase.arrive_and_wait();
        VJ_TEST_REQUIRE(retired.epoch == round + 1 &&
            owner.wait_drained(retired, std::chrono::milliseconds(0), error));
    }
    for (auto& worker : workers) worker.join();
    if (failures.load()) std::cerr << "generation lease transient failures: " << failures.load() << '\n';
    VJ_TEST_REQUIRE(failures.load() == 0);
    auto old_lease = owner.acquire(error);
    auto replacement = ComponentJobRuntime::create(program, 8, 256, error);
    VJ_TEST_REQUIRE(old_lease && replacement && owner.publish(replacement, retired, error));
    VJ_TEST_REQUIRE(!owner.wait_drained(retired, std::chrono::milliseconds(0), error));
    old_lease.reset();
    VJ_TEST_REQUIRE(owner.wait_drained(retired, std::chrono::milliseconds(0), error));
    std::cout << "generation lease publication: 131072 concurrent acquisitions, 256 replacements, exact owner/epoch and held-lease drain passed\n";
}
static void inflight_generation_invalidation(){
    CheckedExecutableBodyJobRegistry registry;
    CheckedPackageId package{}; package.digest[0]=31;
    std::array<std::uint8_t,32> generation{}; generation[0]=41;
    std::string error; VJ_TEST_REQUIRE(registry.register_generation(package,generation,error));
    CheckedBodyRequest request{}; request.package=package; request.package_generation=generation;
    request.function.package=package; request.function.symbol=9; request.body_fingerprint[0]=51;
    std::mutex gate; std::condition_variable entered_cv; bool entered=false; bool release=false;
    const auto old_lower=[&](const CheckedBodyRequest&){
        { std::lock_guard lock(gate); entered=true; }
        entered_cv.notify_one();
        std::unique_lock lock(gate);
        entered_cv.wait(lock,[&]{ return release; });
        return CheckedExecutableBodyJobRegistry::Result{
            std::make_shared<const CheckedFunctionTables>(),{},false,{}};
    };
    VJ_TEST_REQUIRE(registry.register_lowerer(request.function,generation,old_lower,error));
    CheckedExecutableBodyJobRegistry::Result old_result;
    std::thread worker([&]{ old_result=registry.request(request); });
    {
        std::unique_lock lock(gate);
        VJ_TEST_REQUIRE(entered_cv.wait_for(lock, std::chrono::seconds(5), [&]{ return entered; }));
    }
    auto next_generation=generation; next_generation[0]=42;
    VJ_TEST_REQUIRE(registry.register_generation(package,next_generation,error));
    { std::lock_guard lock(gate); release=true; }
    entered_cv.notify_one(); worker.join();
    VJ_TEST_REQUIRE(old_result.stale_generation && !old_result.succeeded());
    VJ_TEST_REQUIRE(!registry.published_body(request.function));

    request.package_generation=next_generation;
    const auto new_lower=[](const CheckedBodyRequest&){
        return CheckedExecutableBodyJobRegistry::Result{
            std::make_shared<const CheckedFunctionTables>(),{},false,{}};
    };
    VJ_TEST_REQUIRE(registry.register_lowerer(request.function,next_generation,new_lower,error));
    const auto fresh=registry.request(request);
    VJ_TEST_REQUIRE(fresh.succeeded() && !fresh.stale_generation);
    VJ_TEST_REQUIRE(registry.published_body(request.function));
}
static void source_body_publication_is_transactional() {
    std::string alias_error;
    CheckedProgramLiterals alias_pool;
    VJ_TEST_REQUIRE(alias_pool.append(std::string(80, 'x'), alias_error));
    VJ_TEST_REQUIRE(alias_pool.append_from(alias_pool.strings(), alias_error));
    VJ_TEST_REQUIRE(alias_pool.strings().size() == 2 && alias_pool.strings()[0] == alias_pool.strings()[1]);
    unsigned failures = 0;
    bool completed = false;
    for (int budget = 0; budget < 256; ++budget) {
        std::string error;
        auto graph = CheckedTypeGraph::admit_owned(
            {fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_STRING), fixture::node(IR_TYPE_FUNCTION, {1})}, {2}, error);
        VJ_TEST_REQUIRE(graph);
        CheckedProgramTables tables;
        tables.checked_types_ = *graph;
        tables.function_signatures_ = {*graph->identity(2)};
        tables.function_results_ = {*graph->identity(1)};
        tables.function_names_ = {"atomicBody"};
        tables.functions_.resize(1);
        tables.functions_[0].descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
        tables.functions_[0].descriptor.result_type = VJ_CPP_SCALAR_STRING;
        VJ_TEST_REQUIRE(tables.literals_.append(std::string(80, 'a'), error));
        auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
        VJ_TEST_REQUIRE(source);
        auto literals = std::make_shared<CheckedProgramLiterals>();
        VJ_TEST_REQUIRE(literals->append(std::string(80, 'b'), error));
        VJ_TEST_REQUIRE(literals->append(std::string(80, 'c'), error));
        auto captures = std::make_shared<const std::vector<VjCppScalarCfgCapture>>(
            std::vector<VjCppScalarCfgCapture>{{.scalar_type=VJ_CPP_SCALAR_INT,.mode=VJ_CPP_CAPTURE_VALUE}});
        auto types = std::make_shared<const std::vector<std::uint32_t>>(std::vector<std::uint32_t>{*graph->identity(0)});
        CheckedExecutableBodyResources resources{literals, captures, types};
        CheckedFunctionTables body;
        body.descriptor.value_count = 1;
        body.descriptor.local_count = 1;
        body.descriptor.result_type = VJ_CPP_SCALAR_STRING;
        body.instructions = {{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING}};
        body.value_type_roots = {*graph->identity(1)};
        body.local_type_roots = {*graph->identity(0)};
        body.blocks = {{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_STRING}}};
        if (budget == 0) {
            const std::array roots{*graph->identity(1)};
            for (int root_budget : {0, 1}) {
                fail_after = root_budget;
                bool root_oom = false;
                try { (void)source->publish_deferred_type_roots(0, roots, roots); }
                catch (const std::bad_alloc&) { root_oom = true; }
                fail_after = -1;
                VJ_TEST_REQUIRE(root_oom && source->admitted_value_roots_view(0).empty() && source->admitted_local_roots_view(0).empty());
            }
            auto invalid = body;
            invalid.instructions[0].immediate = -1;
            VJ_TEST_REQUIRE(!source->publish_materialized_body(0, invalid, resources, error));
            VJ_TEST_REQUIRE(!error.empty() && source->literal_count() == 1 && source->capture_count() == 0);
            VJ_TEST_REQUIRE(source->function_is_lazy(0) && !source->published_materialized_body(0));
            error.clear();
        }
        fail_after = budget;
        bool oom = false;
        bool first = false;
        try { first = source->publish_materialized_body(0, body, resources, error); }
        catch (const std::bad_alloc&) { oom = true; }
        fail_after = -1;
        if (oom) {
            ++failures;
            VJ_TEST_REQUIRE(source->function_is_lazy(0) && !source->published_materialized_body(0));
            VJ_TEST_REQUIRE(source->literal_count() == 1 && source->capture_count() == 0);
            VJ_TEST_REQUIRE(source->admitted_value_roots_view(0).empty() && source->admitted_local_roots_view(0).empty());
            VJ_TEST_REQUIRE(source->publish_materialized_body(0, body, resources, error));
        } else { VJ_TEST_REQUIRE(first && error.empty()); completed = true; }
        const auto published = source->published_materialized_body(0);
        VJ_TEST_REQUIRE(published && !source->function_is_lazy(0));
        VJ_TEST_REQUIRE(source->literal_count() == 3 && source->capture_count() == 1);
        VJ_TEST_REQUIRE(published->instructions[0].immediate == 1);
        VJ_TEST_REQUIRE(source->admitted_value_roots_view(0).size() == 1 && source->admitted_value_roots_view(0)[0] == *graph->identity(1));
        VJ_TEST_REQUIRE(source->admitted_local_roots_view(0).size() == 1 && source->admitted_local_roots_view(0)[0] == *graph->identity(0));
        VJ_TEST_REQUIRE(source->publish_materialized_body(0, body, resources, error));
        VJ_TEST_REQUIRE(source->published_materialized_body(0) == published && source->literal_count() == 3);
        if (completed) break;
    }
    VJ_TEST_REQUIRE(completed && failures > 1);
    std::cout << "source body publication allocation sweep: " << failures << " failing points recovered\n";
}
static void reject_orphan_deferred_body() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned(
        {fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_FUNCTION, {0})}, {1}, error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;
    tables.checked_types_ = *graph;
    tables.function_signatures_ = {*graph->identity(1)};
    tables.function_results_ = {*graph->identity(0)};
    tables.function_names_ = {"orphanDeferred"};
    tables.functions_.resize(1);
    tables.functions_[0].descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
    tables.functions_[0].descriptor.value_count = 1;
    tables.functions_[0].descriptor.result_type = VJ_CPP_SCALAR_INT;
    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
    VJ_TEST_REQUIRE(source && error.empty());
    error.clear();
    auto component = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(!component);
    VJ_TEST_REQUIRE(error == "component deferred body has no authenticated source or package owner");
}
static void http_content_coding_rejects_before_admission() {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    unsigned admitted = 0, aborted = 0;
    std::string error;
    HttpTransport transport(loop, [&](auto id, auto request) {
        VJ_TEST_REQUIRE(request.path == "/identity" || request.path == "/stop");
        VJ_TEST_REQUIRE(id == ++admitted);
        VJ_TEST_REQUIRE(owner->respond(id, {200, {}, "accepted"}, error));
        if (request.path == "/stop") owner->close();
    }, [&](auto) { ++aborted; });
    owner = &transport;
    VJ_TEST_REQUIRE(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    std::thread client([&] {
        const auto request = [&](const std::string& method, const std::string& path,
                                 const std::string& headers, const std::string& body, bool framed = true,
                                 bool persistent = false) {
            const int fd = ::socket(AF_INET, SOCK_STREAM, 0); VJ_TEST_REQUIRE(fd >= 0);
            timeval timeout{5, 0};
            VJ_TEST_REQUIRE(::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0);
            sockaddr_in address{}; address.sin_family = AF_INET; address.sin_port = htons(port);
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            VJ_TEST_REQUIRE(::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
            const auto bytes = method + " " + path + " HTTP/1.1\r\nHost: localhost\r\n" + headers +
                (framed ? "Content-Length: " + std::to_string(body.size()) + "\r\n" : "") +
                (persistent ? "Connection: keep-alive\r\n\r\n" : "Connection: close\r\n\r\n") + body;
            std::size_t offset = 0;
            while (offset < bytes.size()) {
                const auto sent = ::send(fd, bytes.data() + offset, bytes.size() - offset, 0);
                VJ_TEST_REQUIRE(sent > 0); offset += static_cast<std::size_t>(sent);
            }
            std::string response; char buffer[1024];
            for (;;) {
                const auto count = ::recv(fd, buffer, sizeof(buffer), 0);
                VJ_TEST_REQUIRE(count >= 0);
                if (count == 0) break;
                response.append(buffer, static_cast<std::size_t>(count));
            }
            ::close(fd);
            return response;
        };
        const auto rejected = [](const std::string& response, bool head = false) {
            VJ_TEST_REQUIRE(response.starts_with("HTTP/1.1 415 "));
            std::string lowered = response.substr(0, response.find("\r\n\r\n") + 4);
            for (char& ch : lowered) if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
            VJ_TEST_REQUIRE(lowered.find("\r\ncontent-type:") == std::string::npos);
            VJ_TEST_REQUIRE(lowered.find("\r\ncontent-length: 28\r\n") != std::string::npos);
            VJ_TEST_REQUIRE(lowered.find("\r\naccept-encoding: identity\r\n") != std::string::npos);
            VJ_TEST_REQUIRE(response.ends_with(head ? "\r\n\r\n" : "\r\n\r\nunsupported content encoding"));
        };
        for (const auto& coding : {"gzip", "br", "", "identity, identity"}) {
            const auto response = request("POST", "/rejected", "Content-Encoding: " + std::string(coding) + "\r\n", "{}");
            rejected(response);
        }
        const auto repeated = request("POST", "/rejected", "Content-Encoding: identity\r\nContent-Encoding: identity\r\n", "{}");
        rejected(repeated);
        const auto head = request("HEAD", "/rejected", "Content-Encoding: gzip\r\n", "");
        rejected(head, true);
        const auto empty = request("GET", "/rejected", "Content-Encoding: gzip\r\n", "");
        rejected(empty);
        rejected(request("GET", "/rejected", "Content-Encoding: gzip\r\n", "", false, true));
        for (const auto& headers : {"", "Content-Encoding: identity\r\n", "Content-Encoding: \tIdEnTiTy \t\r\n"})
            VJ_TEST_REQUIRE(request("POST", "/identity", headers, "{}").ends_with("accepted"));
        VJ_TEST_REQUIRE(request("GET", "/stop", "", "", false).ends_with("accepted"));
    });
    transport.run();
    client.join();
    VJ_TEST_REQUIRE(admitted == 4 && aborted == 0);
    std::cout << "HTTP content coding: eight rejected before admission, four accepted, zero abort callbacks\n";
}
static void http_bodyless_response_reuses_connection() {
    for (const unsigned status : {200u, 204u, 304u}) {
        HostLoop loop;
        HttpTransport* owner = nullptr;
        unsigned admitted = 0;
        std::string error;
        HttpTransport transport(loop, [&](auto id, auto request) {
            VJ_TEST_REQUIRE(id == ++admitted);
            const bool stop = request.path == "/stop";
            VJ_TEST_REQUIRE(owner->respond(id, {stop ? 200u : status, {}, stop ? "done" : "content"}, error));
            if (stop) owner->close();
        }, [](auto) { VJ_TEST_REQUIRE(false); });
        owner = &transport;
        VJ_TEST_REQUIRE(transport.listen("127.0.0.1", 0, 1024, error));
        const auto port = transport.port();
        std::thread client([&] {
            const int fd = ::socket(AF_INET, SOCK_STREAM, 0); VJ_TEST_REQUIRE(fd >= 0);
            timeval timeout{5, 0};
            VJ_TEST_REQUIRE(::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0);
            sockaddr_in address{}; address.sin_family = AF_INET; address.sin_port = htons(port);
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            VJ_TEST_REQUIRE(::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
            const auto send = [&](const std::string& bytes) {
                std::size_t offset = 0;
                while (offset < bytes.size()) {
                    const auto sent = ::send(fd, bytes.data() + offset, bytes.size() - offset, 0);
                    VJ_TEST_REQUIRE(sent > 0); offset += static_cast<std::size_t>(sent);
                }
            };
            const std::string method = status == 200 ? "HEAD" : "GET";
            send(method + " /first HTTP/1.1\r\nHost: localhost\r\n\r\n");
            std::string headers; char buffer[1024];
            while (headers.find("\r\n\r\n") == std::string::npos) {
                const auto count = ::recv(fd, buffer, sizeof(buffer), 0); VJ_TEST_REQUIRE(count > 0);
                headers.append(buffer, static_cast<std::size_t>(count));
            }
            VJ_TEST_REQUIRE(headers.starts_with("HTTP/1.1 " + std::to_string(status)) && headers.ends_with("\r\n\r\n"));
            VJ_TEST_REQUIRE((headers.find("Content-Length: 7\r\n") != std::string::npos) == (status != 204));
            send("GET /stop HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");
            std::string response;
            for (;;) {
                const auto count = ::recv(fd, buffer, sizeof(buffer), 0); VJ_TEST_REQUIRE(count >= 0);
                if (count == 0) break;
                response.append(buffer, static_cast<std::size_t>(count));
            }
            ::close(fd);
            VJ_TEST_REQUIRE(response.starts_with("HTTP/1.1 200") && response.ends_with("\r\n\r\ndone"));
        });
        transport.run(); client.join();
        VJ_TEST_REQUIRE(admitted == 2);
    }
    std::cout << "HTTP bodyless completion: HEAD/204/304 each admit a subsequent request on the same connection\n";
}
static void http_generation_handoff() {
    constexpr unsigned port = 39587;
    std::string error;
    auto old_session = ComponentProductSession::create(
        test::component_http_program({}, 200, true, false, false, port), 256, 4096, error);
    auto new_session = ComponentProductSession::create(
        test::component_http_program({}, 201, true, false, false, port), 256, 4096, error);
    VJ_TEST_REQUIRE(old_session && new_session);
    ComponentRuntimeGenerationOwner generations;
    ComponentRuntimeGenerationOwner::Retired retired;
    VJ_TEST_REQUIRE(generations.publish(old_session->runtime(), retired, error));
    HostLoop loop;
    auto old_coordinator = ComponentHttpJobCoordinator::create(generations, loop, error);
    VJ_TEST_REQUIRE(old_coordinator);
    std::string hook_error;
    old_coordinator->set_request_admitted_hook([&] {
        if (!old_coordinator->begin_drain(hook_error)) std::abort();
    });
    VJ_TEST_REQUIRE(old_coordinator->start(0, error));
    VJ_TEST_REQUIRE(old_coordinator->state() == ComponentHttpJobCoordinator::State::Open);
    VJ_TEST_REQUIRE(old_coordinator->port() == port);
    std::unique_ptr<ComponentHttpJobCoordinator> new_coordinator;
    std::atomic<bool> new_ready{false};
    loop.retain_work(); // keep the owner loop alive across the handoff callback
    std::thread client([&] {
        auto request = [&](const char* expected_status) {
            const int fd = ::socket(AF_INET, SOCK_STREAM, 0); VJ_TEST_REQUIRE(fd >= 0);
            timeval timeout{5, 0};
            VJ_TEST_REQUIRE(::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0);
            sockaddr_in address{}; address.sin_family = AF_INET;
            address.sin_port = htons(port); address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            VJ_TEST_REQUIRE(::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
            const char message[] = "GET / HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n";
            const auto sent = ::send(fd, message, sizeof(message) - 1, 0);
            VJ_TEST_REQUIRE(sent == static_cast<ssize_t>(sizeof(message) - 1));
            std::string response; char buffer[1024];
            for (;;) {
                const auto count = ::recv(fd, buffer, sizeof(buffer), 0);
                if (count <= 0) break;
                response.append(buffer, static_cast<std::size_t>(count));
                if (response.find(expected_status) != std::string::npos) break;
            }
            ::close(fd);
            VJ_TEST_REQUIRE(response.find(expected_status) != std::string::npos);
        };
        request("HTTP/1.1 200");
        loop.post([&] {
            // Client receipt precedes transport/source drain completion. Observe
            // the actual close boundary while keeping the same host loop alive.
            loop.watch(&new_ready, [&, deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5)] {
                VJ_TEST_REQUIRE(std::chrono::steady_clock::now() < deadline);
                VJ_TEST_REQUIRE(old_coordinator->state() != ComponentHttpJobCoordinator::State::Failed);
                if (old_coordinator->state() != ComponentHttpJobCoordinator::State::Closed) {
                    loop.arm_wakeup(&new_ready, std::chrono::milliseconds(1));
                    return;
                }
                loop.unwatch(&new_ready);
                VJ_TEST_REQUIRE(old_coordinator->state() == ComponentHttpJobCoordinator::State::Closed);
                VJ_TEST_REQUIRE(generations.publish(new_session->runtime(), retired, error));
                new_coordinator = ComponentHttpJobCoordinator::create(generations, loop, error);
                VJ_TEST_REQUIRE(new_coordinator && new_coordinator->start(0, error));
                VJ_TEST_REQUIRE(new_coordinator->port() == port);
                new_ready.store(true, std::memory_order_release);
            });
        });
        const auto ready_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (!new_ready.load(std::memory_order_acquire)) {
            VJ_TEST_REQUIRE(std::chrono::steady_clock::now() < ready_deadline);
            std::this_thread::yield();
        }
        request("HTTP/1.1 201");
        loop.post([&] {
            VJ_TEST_REQUIRE(new_coordinator->begin_drain(error));
            loop.release_work();
        });
    });
    VJ_TEST_REQUIRE(old_coordinator->run(error));
    client.join();
    VJ_TEST_REQUIRE(old_coordinator->state() == ComponentHttpJobCoordinator::State::Closed);
    VJ_TEST_REQUIRE(new_coordinator && new_coordinator->state() == ComponentHttpJobCoordinator::State::Closed);
}
static void expression_structure_index_is_authenticated() {
    ASTFuncDecl owner{};
    ASTStmt root{}; root.type = ASTStmtType::STMT_BLOCK;
    Type signature{}; signature.kind = TypeKind::TYPE_FUNCTION;
    ASTExpr expression{};
    expression.type = ASTExprType::EXPR_INTEGER;
    Type integer{};
    integer.kind = TypeKind::TYPE_INT;
    CheckedBodySummary summary;
    summary.function_entry.owner = &owner;
    summary.function_entry.signature = &signature;
    summary.function_entry.root = &root;
    summary.function_entry.published = true;
    signature.as.function.return_type = &integer;
    summary.statements = {&root}; summary.statement_ids.emplace(&root, 0);
    summary.control_flow.push_back({&root, nullptr, ASTStmtType::STMT_BLOCK, 0});
    CheckedStatementStructure root_structure{};
    root_structure.statement = &root; root_structure.kind = ASTStmtType::STMT_BLOCK;
    summary.statement_structures.push_back(root_structure);
    summary.statement_structure_keys.insert(&root);
    summary.execution_structure_validated = true;
    summary.expression_order = {&expression};
    summary.expression_order_keys.insert(&expression);
    CheckedExpressionStructure structure;
    structure.expression = &expression;
    structure.kind = expression.type;
    structure.has_literal_value = true;
    structure.integer_value = 7;
    structure.borrowable_access_chain_complete = true;
    summary.expression_structures.push_back(structure);
    summary.expression_structure_index.emplace(&expression, 0);
    CheckedBodyFact fact;
    fact.owner = &owner;
    fact.expression = &expression;
    fact.expression_kind = expression.type;
    fact.checked_type = &integer;
    const auto facts = std::span<const CheckedBodyFact>(&fact, 1);
    std::string error;
    VJ_TEST_REQUIRE(CheckedTypedBody::seal(&owner, summary, facts, error));

    auto invalid_statement_ids = summary;
    invalid_statement_ids.statement_ids[&root] = 1;
    VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&owner, invalid_statement_ids, facts, error));
    VJ_TEST_REQUIRE(error == "typed body seal requires a unique checked statement index");

    auto invalid = summary;
    invalid.expression_structure_index[&expression] = 1;
    VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&owner, invalid, facts, error));
    VJ_TEST_REQUIRE(error == "typed body seal found an invalid expression structure index");
    invalid = summary;
    invalid.expression_structure_index.clear();
    VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&owner, invalid, facts, error));
    VJ_TEST_REQUIRE(error == "typed body seal requires a complete expression structure index");
    ASTExpr foreign{};
    invalid = summary;
    invalid.expression_structure_index.clear();
    invalid.expression_structure_index.emplace(&foreign, 0);
    VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&owner, invalid, facts, error));
    VJ_TEST_REQUIRE(error == "typed body seal found an invalid expression structure index");

    ASTExpr second{};
    second.type = expression.type;
    summary.expression_order.push_back(&second);
    summary.expression_order_keys.insert(&second);
    structure.expression = &second;
    summary.expression_structures.push_back(structure);
    summary.expression_structure_index.emplace(&second, 1);
    auto second_fact = fact;
    second_fact.expression = &second;
    const CheckedBodyFact two_facts[]{fact, second_fact};
    VJ_TEST_REQUIRE(CheckedTypedBody::seal(&owner, summary, two_facts, error));
    auto permuted = summary;
    std::swap(permuted.expression_structures[0], permuted.expression_structures[1]);
    permuted.expression_structure_index[&expression] = 1;
    permuted.expression_structure_index[&second] = 0;
    VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&owner, permuted, two_facts, error));
    VJ_TEST_REQUIRE(error == "typed body seal found an invalid expression structure index");
    summary.expression_structure_index[&second] = 0;
    VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&owner, summary, two_facts, error));
    VJ_TEST_REQUIRE(error == "typed body seal found an invalid expression structure index");
}
static void defer_cleanup_topology_is_authenticated() {
    ASTFuncDecl owner{};
    ASTStmt root{}; root.type = ASTStmtType::STMT_BLOCK;
    ASTStmt defer{}; defer.type = ASTStmtType::STMT_DEFER;
    ASTStmt cleanup{}; cleanup.type = ASTStmtType::STMT_EMPTY;
    Type signature{}; signature.kind = TypeKind::TYPE_FUNCTION;
    Type integer{}; integer.kind = TypeKind::TYPE_INT;
    signature.as.function.return_type = &integer;
    CheckedBodySummary summary;
    summary.function_entry.signature = &signature;
    summary.function_entry.owner = &owner;
    summary.function_entry.root = &root;
    summary.function_entry.root_statement_index = UINT32_MAX;
    summary.function_entry.formals.clear();
    summary.function_entry.is_async = false;
    summary.function_entry.is_variadic = false;
    summary.function_entry.is_activity = false;
    summary.function_entry.published = true;
    summary.statements = {&root, &defer, &cleanup};
    summary.statement_ids.emplace(&root, 0); summary.statement_ids.emplace(&defer, 1);
    summary.statement_ids.emplace(&cleanup, 2);
    summary.control_flow.push_back({&root, nullptr, ASTStmtType::STMT_BLOCK, 0});
    summary.control_flow.push_back({&defer, &root, ASTStmtType::STMT_DEFER, 1});
    summary.control_flow.push_back({&cleanup, &defer, ASTStmtType::STMT_EMPTY, 2});
    CheckedStatementStructure root_structure{};
    root_structure.statement = &root; root_structure.kind = ASTStmtType::STMT_BLOCK;
    root_structure.children = {&defer};
    CheckedStatementStructure defer_structure{};
    defer_structure.statement = &defer; defer_structure.kind = ASTStmtType::STMT_DEFER;
    defer_structure.children = {&cleanup};
    CheckedStatementStructure cleanup_structure{};
    cleanup_structure.statement = &cleanup; cleanup_structure.kind = ASTStmtType::STMT_EMPTY;
    summary.statement_structures = {root_structure, defer_structure, cleanup_structure};
    summary.statement_structure_keys.insert(&root);
    summary.statement_structure_keys.insert(&defer);
    summary.statement_structure_keys.insert(&cleanup);
    summary.execution_structure_validated = true;
    std::string error;
    const auto sealed = CheckedTypedBody::seal(&owner, summary, {}, error);
    VJ_TEST_REQUIRE(sealed);
    VJ_TEST_REQUIRE(sealed->cleanup_regions.size() == 1);
    VJ_TEST_REQUIRE(sealed->cleanup_regions[0].statement_index == 1);
    VJ_TEST_REQUIRE(sealed->cleanup_regions[0].body_statement_index == 2);
    VJ_TEST_REQUIRE(sealed->cleanup_regions[0].parent_statement_index == 0);

    auto invalid = summary;
    invalid.statement_structures[1].children.clear();
    VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&owner, invalid, {}, error));
    VJ_TEST_REQUIRE(error == "typed body seal requires a defer statement with exactly one checked cleanup body");
    invalid = summary;
    invalid.statement_structures[1].children = {&root};
    VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&owner, invalid, {}, error));
    VJ_TEST_REQUIRE(error == "typed body seal requires a defer cleanup body owned by its defer statement");
}
static void semantic_fact_storage_is_body_owned() {
    ASTFuncDecl first_owner{}, second_owner{};
    ASTExpr first_expression{}, second_expression{};
    CheckedBodySummary first, second;
    CheckedBodyFact first_fact, second_fact;
    first_fact.owner = &first_owner; first_fact.expression = &first_expression;
    second_fact.owner = &second_owner; second_fact.expression = &second_expression;
    first.mutable_facts().records.push_back(first_fact);
    first.mutable_facts().index.emplace(CheckedBodyFactKey{
        first_fact.kind, first_fact.owner, first_fact.expression, nullptr, nullptr}, 0);
    second.mutable_facts().records.push_back(second_fact);
    second.mutable_facts().index.emplace(CheckedBodyFactKey{
        second_fact.kind, second_fact.owner, second_fact.expression, nullptr, nullptr}, 0);
    first.execution_structure_validated = true;
    auto snapshot = first;
    const auto* second_records = second.facts().data();
    VJ_TEST_REQUIRE(snapshot.facts().data() == first.facts().data());
    first = CheckedBodySummary{};
    VJ_TEST_REQUIRE(first.facts().empty() && !first.execution_structure_validated);
    first.mutable_facts().records.push_back(first_fact);
    VJ_TEST_REQUIRE(first.facts().data() != snapshot.facts().data());
    VJ_TEST_REQUIRE(snapshot.facts().size() == 1 && snapshot.facts()[0].owner == &first_owner);
    VJ_TEST_REQUIRE(snapshot.execution_structure_validated);
    VJ_TEST_REQUIRE(second.facts().data() == second_records);
    VJ_TEST_REQUIRE(second.facts().size() == 1 && second.facts()[0].owner == &second_owner);
    VJ_TEST_REQUIRE(second.fact_storage->index.size() == 1);
}
static void expression_registration_preserves_preorder_without_publishing() {
    ASTExpr parent{},child{};
    parent.type=ASTExprType::EXPR_GROUPING;
    child.type=ASTExprType::EXPR_INTEGER;
    CheckedBodySummary summary;
    VJ_TEST_REQUIRE(summary.register_expression(&parent)==0);
    VJ_TEST_REQUIRE(summary.register_expression(&child)==1);
    VJ_TEST_REQUIRE(summary.register_expression(&parent)==0);
    VJ_TEST_REQUIRE(summary.expression_order.size()==2 && summary.expression_structures.size()==2);
    VJ_TEST_REQUIRE(summary.expression_order[0]==&parent && summary.expression_order[1]==&child);
    VJ_TEST_REQUIRE(summary.expression_structures[0].expression==&parent);
    VJ_TEST_REQUIRE(summary.expression_structures[1].expression==&child);
    VJ_TEST_REQUIRE(!summary.fact_storage && summary.facts().empty() && summary.roots.empty());
    VJ_TEST_REQUIRE(!summary.expression_structures[0].borrowable_access_chain_complete);
    ASTFuncDecl owner{};
    std::string error;
    VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&owner,summary,summary.facts(),error) && !error.empty());
}
static void runtime_literals_share_program_identity_and_remain_rooted() {
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),
        fixture::node(IR_TYPE_FUNCTION,{0}),fixture::node(IR_TYPE_I64),
        fixture::node(IR_TYPE_I1),fixture::node(IR_TYPE_VOID),fixture::node(IR_TYPE_F64)},
        {1,2,3,4,5},error);VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_signatures_={*graph->identity(1),*graph->identity(1)};
    tables.function_results_={*graph->identity(0),*graph->identity(0)};
    tables.function_names_={"firstLiteral","secondLiteral"};tables.functions_.resize(2);
    VJ_TEST_REQUIRE(tables.literals_.append("shared",error)==0);
    VJ_TEST_REQUIRE(tables.literals_.append("unused",error)==1);
    for(auto& body:tables.functions_){
        body.descriptor.value_count=1;body.descriptor.result_type=VJ_CPP_SCALAR_STRING;
        body.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING}};
        body.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_STRING}}};
    }
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
    auto runtime=ComponentJobRuntime::create(program,1,4096,error);
    if(!runtime)std::cerr<<error<<'\n';
    VJ_TEST_REQUIRE(runtime);
    VJ_TEST_REQUIRE(runtime->heap()->available_entries(error)==1);
    auto pool=ComponentLiteralPool::create(program,runtime->heap(),runtime->references(),runtime->roots(),error);VJ_TEST_REQUIRE(pool);
    VJ_TEST_REQUIRE(runtime->heap()->available_entries(error)==1);
    const auto shape=*graph->identity(0)-1;
    auto first=pool->load(0,shape,0,error);VJ_TEST_REQUIRE(first);
    auto second=pool->load(1,shape,0,error);VJ_TEST_REQUIRE(second && second==first);
    VJ_TEST_REQUIRE(runtime->heap()->available_entries(error)==0);
    VJ_TEST_REQUIRE(!pool->load(2,shape,0,error));
    VJ_TEST_REQUIRE(!pool->load(0,1,0,error));
    VJ_TEST_REQUIRE(!pool->load(0,shape,-1,error));
    VJ_TEST_REQUIRE(!pool->load(0,shape,1,error));
    VJ_TEST_REQUIRE(pool->allocation_entries(0,shape,1,error)==1);
    VJ_TEST_REQUIRE(!pool->load(0,shape,1,error));
    const auto roots=runtime->roots()->root_source();
    VJ_TEST_REQUIRE(runtime->heap()->collect(&roots,error));
    VJ_TEST_REQUIRE(runtime->heap()->string({VJ_VALUE_HEAP_HANDLE,runtime->heap()->arena_id(),*first},error)=="shared");
    VJ_TEST_REQUIRE(pool->load(1,shape,0,error)==first);
    for(int budget=0;budget<12;++budget){
        auto fresh=ComponentJobRuntime::create(program,1,4096,error);VJ_TEST_REQUIRE(fresh);
        auto pending=ComponentLiteralPool::create(program,fresh->heap(),fresh->references(),fresh->roots(),error);VJ_TEST_REQUIRE(pending);
        fail_after=budget;
        try{(void)pending->load(0,shape,0,error);}catch(const std::bad_alloc&){}
        fail_after=-1;
        auto recovered=pending->load(1,shape,0,error);VJ_TEST_REQUIRE(recovered);
        VJ_TEST_REQUIRE(pending->allocation_entries(0,shape,0,error)==0);
        const auto live=fresh->roots()->root_source();VJ_TEST_REQUIRE(fresh->heap()->collect(&live,error));
        VJ_TEST_REQUIRE(fresh->heap()->string({VJ_VALUE_HEAP_HANDLE,fresh->heap()->arena_id(),*recovered},error)=="shared");
    }
    VJ_TEST_REQUIRE(program->ensure_function_plan(0,error));
    VJ_TEST_REQUIRE(program->functions()[0].executable->operations[0].requires_allocation());
    auto small=ComponentProductSession::create(fixture::program("null",0,true),1,4096,error);VJ_TEST_REQUIRE(small);
    const auto native=small->runtime()->tiers();
    VJ_TEST_REQUIRE(await_test_baseline(native,error));
    native->enable_native_promotion();
    for(std::uint32_t invocation=0;invocation<=ComponentExecutionTiers::native_promotion_threshold;++invocation)
        (void)native->promote_native_for_invocation(0);
    VJ_TEST_REQUIRE(native->has(ComponentExecutionTiers::Kind::NativeBaseline));
    VJ_TEST_REQUIRE(small->runtime()->heap()->available_entries(error)==1);
    std::uint32_t string_word=0;
    const auto& types=small->runtime()->program()->shapes()->graph();
    for(std::uint32_t index=0;index<types.nodes().size();++index)
        if(types.nodes()[index].kind==IR_TYPE_STRING)string_word=*types.identity(index);
    VJ_TEST_REQUIRE(string_word);
    auto garbage=small->runtime()->heap()->make_string(string_word,"unrooted",error);VJ_TEST_REQUIRE(garbage);
    VJ_TEST_REQUIRE(small->runtime()->heap()->available_entries(error)==0);
    auto result=small->execute(error);
    VJ_TEST_REQUIRE(result && scalar(*result)==1);
    VJ_TEST_REQUIRE(!small->runtime()->heap()->string(*garbage,error));
    for(unsigned i=0;i<32;++i){auto next=small->submit(0,error);VJ_TEST_REQUIRE(next && scalar(*next)==1);}
    VJ_TEST_REQUIRE(small->close(error));
    CheckedProgramLiterals malformed;
    VJ_TEST_REQUIRE(!malformed.append(std::string_view("\x80",1),error) && malformed.strings().empty());
    const std::vector<std::string> incoming{"valid",std::string("\x80",1)};
    VJ_TEST_REQUIRE(!malformed.append_from(incoming,error) && malformed.strings().empty());
}
static void inline_child_literal_collection_returns_to_ready_queue() {
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_I1),
        fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_VOID),fixture::node(IR_TYPE_F64),
        fixture::node(IR_TYPE_TASK,{1}),fixture::node(IR_TYPE_FUNCTION,{5})},{6,2,3,4},error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;tables.checked_types_=*graph;
    tables.function_signatures_={*graph->identity(6),*graph->identity(6)};
    tables.function_results_={*graph->identity(1),*graph->identity(1)};
    tables.function_names_={"awaitLiteralChild","literalChild"};tables.functions_.resize(2);
    VJ_TEST_REQUIRE(tables.literals_.append("child",error)==0);
    auto& parent=tables.functions_[0];parent.descriptor.value_count=4;
    parent.descriptor.asynchronous=1;parent.descriptor.result_type=VJ_CPP_SCALAR_BOOL;
    parent.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=1,.target_function=1},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=1,.result_type=VJ_CPP_SCALAR_TASK,.left=0,.target_function=1},
        {.opcode=VJ_CPP_OPCODE_BOOL_CONSTANT,.result=3,.result_type=VJ_CPP_SCALAR_BOOL,.immediate=1},
        {.opcode=VJ_CPP_OPCODE_RESUME_VALUE,.result=2,.result_type=VJ_CPP_SCALAR_BOOL}};
    // Work after the call excludes continuation fusion, forcing a queued child.
    parent.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_SUSPEND,.value=1,.first_block=1,
        .result_type=VJ_CPP_SCALAR_BOOL,.result_type_index=*graph->identity(1)}},
        {.id=1,.first_instruction=3,.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_BOOL}}};
    auto& child=tables.functions_[1];child.descriptor.value_count=2;
    child.descriptor.asynchronous=1;child.descriptor.result_type=VJ_CPP_SCALAR_BOOL;
    child.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_BOOL_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_BOOL,.immediate=1}};
    child.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_BOOL}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);
    if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
    auto runtime=ComponentJobRuntime::create(program,2,4096,error);VJ_TEST_REQUIRE(runtime);
    // Identical bytes do not authorize sharing another cache owner. Exercise
    // both identity dimensions independently, with a matching pair as control.
    auto eligibility=std::make_shared<std::vector<std::uint8_t>>(program->functions().size(),0);
    auto foreign_eligibility=std::make_shared<std::vector<std::uint8_t>>(*eligibility);
    auto handoffs=std::make_shared<std::vector<std::vector<std::uint8_t>>>(program->functions().size());
    auto foreign_handoffs=std::make_shared<std::vector<std::vector<std::uint8_t>>>(*handoffs);
    ComponentJobFrames cache_owner(program->shapes(),runtime->references(),4096,128,64,nullptr,eligibility,handoffs);
    ComponentJobFrames same_cache(program->shapes(),runtime->references(),4096,128,64,nullptr,eligibility,handoffs);
    ComponentJobFrames wrong_eligibility(program->shapes(),runtime->references(),4096,128,64,nullptr,foreign_eligibility,handoffs);
    ComponentJobFrames wrong_handoffs(program->shapes(),runtime->references(),4096,128,64,nullptr,eligibility,foreign_handoffs);
    VJ_TEST_REQUIRE(cache_owner.shares_native_cache_owners(same_cache));
    VJ_TEST_REQUIRE(!cache_owner.shares_native_cache_owners(wrong_eligibility));
    VJ_TEST_REQUIRE(!cache_owner.shares_native_cache_owners(wrong_handoffs));
    const auto string_word=*graph->identity(0);
    auto garbage=runtime->heap()->make_string(string_word,"unrooted",error);VJ_TEST_REQUIRE(garbage);
    VJ_TEST_REQUIRE(runtime->heap()->make_string(string_word,"also unrooted",error));
    VJ_TEST_REQUIRE(runtime->heap()->available_entries(error)==0);
    const std::array<std::span<const std::uint64_t>,0> arguments{};
    auto submission=runtime->scheduler().submit_root(0,arguments,error,runtime->tiers(),runtime->operations());VJ_TEST_REQUIRE(submission);
    ComponentJobPump pump(*runtime);
    for(unsigned turn=0;turn<16 && runtime->tasks()->state(submission->task,error)==ComponentTaskStore::State::Pending;++turn){
        const auto advanced=pump.pump(ComponentJobRuntime::product_quantum,error);
        if(!advanced)std::cerr<<error<<'\n';
        VJ_TEST_REQUIRE(advanced);
    }
    VJ_TEST_REQUIRE(runtime->tasks()->state(submission->task,error)==ComponentTaskStore::State::Fulfilled);
    VJ_TEST_REQUIRE(runtime->tasks()->borrow_result(submission->task,[](auto words,std::string&){return words.size()==1 && words[0]==1;},error));
    VJ_TEST_REQUIRE(!runtime->heap()->string(*garbage,error));
    // Exercise actual CALL_DIRECT child admission without inline coalescing.
    // The queued child must inherit the parent's execution scope, while an
    // independently admitted root must survive cancellation of that group.
    auto probe=ComponentJobRuntime::create(program,32,8192,error);VJ_TEST_REQUIRE(probe);
    ComponentJobScheduler scheduler(program,probe->references(),probe->roots(),probe->tasks(),8,8192,128,
        probe->environments(),probe->roots(),probe->module(),&probe->host(),probe->cost_profile());
    auto parent_root=scheduler.submit_root(0,arguments,error,probe->tiers(),probe->operations());
    auto independent=scheduler.submit_root(1,arguments,error,probe->tiers(),probe->operations());
    VJ_TEST_REQUIRE(parent_root && independent);
    auto running=scheduler.pop(error);VJ_TEST_REQUIRE(running && *running==parent_root->id);
    auto suspended=scheduler.advance(*running,16,error);VJ_TEST_REQUIRE(suspended);
    fail_after=0;
    const bool cancelled=scheduler.cancel(parent_root->id,error);
    fail_after=-1;
    VJ_TEST_REQUIRE(cancelled);
    VJ_TEST_REQUIRE(probe->tasks()->state(parent_root->task,error)==ComponentTaskStore::State::Cancelled);
    VJ_TEST_REQUIRE(probe->tasks()->state(independent->task,error)==ComponentTaskStore::State::Pending);
    auto survivor=scheduler.pop(error);VJ_TEST_REQUIRE(survivor && *survivor==independent->id);
    VJ_TEST_REQUIRE(scheduler.cancel(*survivor,error) && !scheduler.pop(error));
    {
        auto units=CheckedStorageUnitCapture::capture(*program,{},error);VJ_TEST_REQUIRE(units);
        auto linked=CheckedStorageUnit::link(*units,error);VJ_TEST_REQUIRE(linked);
        auto original=CheckedComponentProgram::freeze(linked,4096,error);VJ_TEST_REQUIRE(original);
        auto shared_runtime=ComponentJobRuntime::create(original,32,8192,error);VJ_TEST_REQUIRE(shared_runtime);
        auto candidate=CheckedOptimizedGeneration::derive_for_shared_runtime(original,4096,error);
        if(!candidate)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(candidate);
        auto mapping=CheckedOptimizedGeneration::prepare_closure_map(original,candidate,error);
        if(!mapping)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(mapping);
        auto parent_plan=mapping->function_plan(*candidate,0);auto child_plan=mapping->function_plan(*candidate,1);
        VJ_TEST_REQUIRE(parent_plan && child_plan && child_plan->target);
        ComponentJobFrames frames(candidate->shapes(),shared_runtime->references(),8192,128,64);
        auto frame=frames.push(parent_plan->frame,error);VJ_TEST_REQUIRE(frame);
        VJ_TEST_REQUIRE(frames.bind_execution(*frame,candidate,0,error));
        VJ_TEST_REQUIRE(frames.bind_tasks(shared_runtime->tasks(),error));
        VJ_TEST_REQUIRE(frames.bind_roots(shared_runtime->roots(),error));
        VJ_TEST_REQUIRE(frames.bind_environments(shared_runtime->environments(),shared_runtime->roots(),error,mapping));
        VJ_TEST_REQUIRE(candidate->invalidate_function_plan_if_body_shape_mismatch(1,0) && !mapping->current());
        auto pending=frames.advance(*frame,64,error);if(!pending)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(pending);
        VJ_TEST_REQUIRE(pending->action==ComponentJobFrames::Action::Effect && pending->instruction<parent_plan->direct_indices.size());
        const auto site=parent_plan->direct_indices[pending->instruction];VJ_TEST_REQUIRE(site<candidate->direct_sites().size());
        const auto task_value=parent_plan->body_owner->instructions[pending->instruction].result;
        auto fused=frames.enter_admitted_fused_async_call(*frame,candidate->direct_sites()[site].site,
            child_plan->target,shared_runtime->roots(),error);
        if(!fused)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(fused);
        std::uint64_t task_payload=0;
        VJ_TEST_REQUIRE(frames.with_value(*frame,task_value,[&](auto words){if(words.size()!=1)return false;task_payload=words[0];return true;},error));
        VJ_TEST_REQUIRE(frames.cancel_producer_child(*fused,error));
        VJ_TEST_REQUIRE(shared_runtime->tasks()->state(
            VjValue{VJ_VALUE_TASK_HANDLE,shared_runtime->references()->task_arena,task_payload},error)==ComponentTaskStore::State::Cancelled);
        VJ_TEST_REQUIRE(frames.pop(*frame,error));
    }
    std::cout << "execution scopes: actual queued async child inherits cancellation; independent root survives\n";
}
static void numeric_leaf_inlining_preserves_conversion_operands() {
    std::string error;
    auto compiler = vj::semantic::CheckedSourceOwner::check(
        "func calculate(value: int) -> float { return (value + 2); } "
        "func main() -> int { if calculate(3) == 5.0 { return 7; } return 1; }",
        std::filesystem::absolute("tests/numericInlineControl.vj").string(), error);
    VJ_TEST_REQUIRE(compiler);
    const auto* entry = symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table, "main");
    VJ_TEST_REQUIRE(entry);
    auto lowered = CheckedSourceProgram::lower_admitted_graph(compiler->graph(), *entry, error);
    VJ_TEST_REQUIRE(lowered);
    lowered->attach_source_generation(compiler);
    auto baseline = std::move(*lowered).publish(error);
    VJ_TEST_REQUIRE(baseline);
    auto component = CheckedComponentProgram::freeze(baseline, 4096, error);
    VJ_TEST_REQUIRE(component);
    // Private capture may lower lazy bodies, but must not publish them into
    // the component that a running scheduler can already observe.
    std::vector<std::shared_ptr<const CheckedFunctionTables>> original_bodies;
    bool has_lazy_body = false;
    for (std::uint32_t i = 0; i < component->functions().size(); ++i) {
        original_bodies.push_back(component->executable_body(i));
        has_lazy_body |= !original_bodies.back();
    }
    VJ_TEST_REQUIRE(has_lazy_body);
    std::stop_source cancelled_capture;
    VJ_TEST_REQUIRE(cancelled_capture.request_stop());
    VJ_TEST_REQUIRE(!CheckedStorageUnitCapture::capture(
        *component, {}, error, true, cancelled_capture.get_token()));
    VJ_TEST_REQUIRE(error == "private capture cancelled");
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::derive_for_shared_runtime(
        component, 4096, error, cancelled_capture.get_token()));
    VJ_TEST_REQUIRE(error == "private capture cancelled");
    for (std::uint32_t i = 0; i < component->functions().size(); ++i)
        VJ_TEST_REQUIRE(component->executable_body(i) == original_bodies[i]);
    CheckedProgramTablesCodec::Limits capture_limit;
    capture_limit.bytes = 1;
    VJ_TEST_REQUIRE(!CheckedStorageUnitCapture::capture(*component, capture_limit, error, true));
    VJ_TEST_REQUIRE(!error.empty());
    for (std::uint32_t i = 0; i < component->functions().size(); ++i)
        VJ_TEST_REQUIRE(component->executable_body(i) == original_bodies[i]);
    // A capture started on a compiler worker must lower inline on that
    // worker's compiler stack instead of waiting on its own pool.
    auto* compiler_pool = component->compiler_pool();
    VJ_TEST_REQUIRE(compiler_pool);
    bool nested_capture_ok = false;
    std::string nested_capture_error;
    auto nested_capture = compiler_pool->submit([&] {
        nested_capture_ok = static_cast<bool>(
            CheckedStorageUnitCapture::capture(*component, {}, nested_capture_error, true));
        return CheckedExecutableBodyJobRegistry::Result{};
    });
    (void)nested_capture;
    if (!nested_capture_ok) std::cerr << nested_capture_error << '\n';
    VJ_TEST_REQUIRE(nested_capture_ok);
    for (std::uint32_t i = 0; i < component->functions().size(); ++i)
        VJ_TEST_REQUIRE(component->executable_body(i) == original_bodies[i]);
    // Saturate the pool before all workers enter capture. A nested submit
    // followed by a wait would leave no worker available to run the jobs.
    std::atomic<std::size_t> compiler_workers_ready{0};
    std::atomic<bool> start_compiler_captures{false};
    std::atomic<std::size_t> compiler_captures_succeeded{0};
    std::vector<CheckedComponentProgram::CompilerPool::AsyncResult> saturated_captures;
    for (std::size_t i = 0; i < compiler_pool->worker_count(); ++i) {
        saturated_captures.push_back(compiler_pool->submit_async([&] {
            compiler_workers_ready.fetch_add(1, std::memory_order_release);
            while (!start_compiler_captures.load(std::memory_order_acquire)) std::this_thread::yield();
            std::string detail;
            if (CheckedStorageUnitCapture::capture(*component, {}, detail, true))
                compiler_captures_succeeded.fetch_add(1, std::memory_order_relaxed);
            return CheckedExecutableBodyJobRegistry::Result{};
        }));
    }
    const auto saturation_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (compiler_workers_ready.load(std::memory_order_acquire) != compiler_pool->worker_count() &&
        std::chrono::steady_clock::now() < saturation_deadline)
        std::this_thread::yield();
    VJ_TEST_REQUIRE(compiler_workers_ready.load(std::memory_order_acquire) == compiler_pool->worker_count());
    start_compiler_captures.store(true, std::memory_order_release);
    for (auto& task : saturated_captures) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (!task.ready() && std::chrono::steady_clock::now() < deadline)
            std::this_thread::yield();
        VJ_TEST_REQUIRE(task.ready());
        (void)task.get();
    }
    VJ_TEST_REQUIRE(compiler_captures_succeeded.load() == compiler_pool->worker_count());
    // Keep every compiler worker occupied, observe the capture's queued job,
    // then cancel before letting any worker dequeue it.
    compiler_workers_ready.store(0);
    start_compiler_captures.store(false);
    saturated_captures.clear();
    for (std::size_t i = 0; i < compiler_pool->worker_count(); ++i) {
        saturated_captures.push_back(compiler_pool->submit_async([&] {
            compiler_workers_ready.fetch_add(1, std::memory_order_release);
            while (!start_compiler_captures.load(std::memory_order_acquire)) std::this_thread::yield();
            return CheckedExecutableBodyJobRegistry::Result{};
        }));
    }
    const auto queue_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (compiler_workers_ready.load(std::memory_order_acquire) != compiler_pool->worker_count() &&
        std::chrono::steady_clock::now() < queue_deadline) std::this_thread::yield();
    const bool all_workers_occupied = compiler_workers_ready.load(std::memory_order_acquire) == compiler_pool->worker_count();
    std::stop_source queued_stop;
    std::string queued_error;
    bool queued_capture_succeeded = false;
    std::thread queued_capture([&] {
        queued_capture_succeeded = static_cast<bool>(CheckedStorageUnitCapture::capture(
            *component, {}, queued_error, true, queued_stop.get_token()));
    });
    const auto enqueue_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (compiler_pool->pending_jobs() == 0 && std::chrono::steady_clock::now() < enqueue_deadline)
        std::this_thread::yield();
    const bool observed_queued_job = compiler_pool->pending_jobs() != 0;
    (void)queued_stop.request_stop();
    start_compiler_captures.store(true, std::memory_order_release);
    queued_capture.join();
    for (auto& task : saturated_captures) (void)task.get();
    VJ_TEST_REQUIRE(all_workers_occupied && observed_queued_job);
    VJ_TEST_REQUIRE(!queued_capture_succeeded && queued_error == "private capture cancelled");
    for (std::uint32_t i = 0; i < component->functions().size(); ++i)
        VJ_TEST_REQUIRE(component->executable_body(i) == original_bodies[i]);
    const auto private_units = CheckedStorageUnitCapture::capture(*component, {}, error, true);
    if (!private_units) std::cerr << error << '\n';
    VJ_TEST_REQUIRE(private_units);
    for(const auto& captured:*private_units){
        VJ_TEST_REQUIRE(!captured->has_explicit_global_authority());
        auto borrowed=CheckedStorageUnit::create(captured->identity(),captured->tables(),
            captured->identities(),captured->references(),{},error,
            std::vector<CheckedFunctionExport>(captured->exports().begin(),captured->exports().end()),
            captured->module_owner());
        VJ_TEST_REQUIRE(borrowed && captured->same_generation(*borrowed));
    }
    VJ_TEST_REQUIRE(!CheckedStorageUnitCapture::capture(*component,{},error,true,{},1));
    VJ_TEST_REQUIRE(error=="canonical unit capture exceeds aggregate wire budget");
    ComponentCandidateMemory denied_capture(0);
    bool capture_limited=false;
    try {(void)CheckedStorageUnitCapture::capture(*component,{},error,true,{},64U*1024U*1024U,&denied_capture);}
    catch(const ComponentCandidateMemory::LimitExceeded&){capture_limited=true;}
    VJ_TEST_REQUIRE(capture_limited && denied_capture.reserved_bytes()==0);
    auto denied_generation=std::make_shared<ComponentCandidateMemory>(0);
    bool generation_limited=false;
    try {
        (void)CheckedStorageUnitCapture::capture(*component,{},error,true,{},64U*1024U*1024U,
            denied_generation.get(),denied_generation);
    } catch(const ComponentCandidateMemory::LimitExceeded&) { generation_limited=true; }
    VJ_TEST_REQUIRE(generation_limited && denied_generation->reserved_bytes()==0);
    for(std::uint32_t i=0;i<component->functions().size();++i)
        VJ_TEST_REQUIRE(component->executable_body(i)==original_bodies[i]);
    ComponentCandidateMemory allowed_capture(1024U*1024U);
    auto accounted_units=CheckedStorageUnitCapture::capture(*component,{},error,true,{},64U*1024U*1024U,&allowed_capture);
    VJ_TEST_REQUIRE(accounted_units && accounted_units->size()==private_units->size() &&
        allowed_capture.peak_reserved_bytes()>0 && allowed_capture.reserved_bytes()==0);
    for(std::size_t i=0;i<private_units->size();++i)
        VJ_TEST_REQUIRE((*accounted_units)[i]->same_generation(*(*private_units)[i]));
    auto retained_capture=std::make_shared<ComponentCandidateMemory>(1024U*1024U);
    std::weak_ptr<ComponentCandidateMemory> capture_lifetime=retained_capture;
    auto retained_units=CheckedStorageUnitCapture::capture(*component,{},error,true,{},64U*1024U*1024U,
        retained_capture.get(),retained_capture);
    VJ_TEST_REQUIRE(retained_units && retained_units->size()==private_units->size() &&
        retained_capture->reserved_bytes()>0 &&
        retained_units->get_allocator().memory()==retained_capture);
    for(std::size_t i=0;i<private_units->size();++i) {
        VJ_TEST_REQUIRE((*retained_units)[i]->same_generation(*(*private_units)[i]));
        VJ_TEST_REQUIRE((*retained_units)[i]->candidate_metadata_uses_resource(retained_capture.get()));
        for(const auto& function:(*retained_units)[i]->tables().functions_) {
            VJ_TEST_REQUIRE(function.instructions.get_allocator().memory()==retained_capture);
            VJ_TEST_REQUIRE(function.parameters.get_allocator().memory()==retained_capture &&
                function.blocks.get_allocator().memory()==retained_capture &&
                function.phi_inputs.get_allocator().memory()==retained_capture &&
                function.call_arguments.get_allocator().memory()==retained_capture &&
                function.value_type_roots.get_allocator().memory()==retained_capture &&
                function.local_type_roots.get_allocator().memory()==retained_capture);
        }
    }
    VJ_TEST_REQUIRE(!retained_units->empty() && !retained_units->front()->tables().functions_.empty());
    auto pinned_body=std::make_shared<const CheckedFunctionTables>(retained_units->front()->tables().functions_.front());
    VJ_TEST_REQUIRE(pinned_body->instructions.get_allocator().memory()==retained_capture);
    retained_capture.reset();
    VJ_TEST_REQUIRE(!capture_lifetime.expired());
    retained_units.reset();
    VJ_TEST_REQUIRE(!capture_lifetime.expired());
    pinned_body.reset();
    VJ_TEST_REQUIRE(capture_lifetime.expired());
    for (std::uint32_t i = 0; i < component->functions().size(); ++i)
        VJ_TEST_REQUIRE(component->executable_body(i) == original_bodies[i]);
    // Capture and ordinary execution may demand the same lazy body at once.
    // The captured package must remain identical to the ordinary capture.
    std::optional<std::vector<CheckedStorageUnit::Owner>> concurrent_units;
    std::string concurrent_error;
    std::atomic<bool> begin_capture{false};
    std::thread capture_thread([&] {
        while (!begin_capture.load(std::memory_order_acquire)) std::this_thread::yield();
        auto captured = CheckedStorageUnitCapture::capture(*component, {}, concurrent_error, true);
        if (captured) concurrent_units.emplace(captured->begin(),captured->end());
    });
    auto baseline_session = ComponentProductSession::create(component, 32, 65536, error);
    VJ_TEST_REQUIRE(baseline_session);
    begin_capture.store(true, std::memory_order_release);
    auto baseline_result = baseline_session->execute(error);
    capture_thread.join();
    VJ_TEST_REQUIRE(baseline_result && scalar(*baseline_result) == 7 && baseline_session->close(error));
    std::size_t authenticated_origins=0;
    for(std::uint32_t i=0;i<component->functions().size();++i){
        const auto published=baseline->published_materialization(i);
        if(!published.origin)continue;
        const auto job=baseline->published_private_body_result(i);
        VJ_TEST_REQUIRE(job && job->succeeded());
        VJ_TEST_REQUIRE(published.origin->matches(*job));
        auto foreign=*job;
        foreign.body=std::make_shared<const CheckedFunctionTables>(*job->body);
        VJ_TEST_REQUIRE(!published.origin->matches(foreign));
        VJ_TEST_REQUIRE(published.origin->body().get()==job->body.get());
        VJ_TEST_REQUIRE(published.origin->resources().literals.get()==job->resources.literals.get());
        VJ_TEST_REQUIRE(published.origin->resources().captures.get()==job->resources.captures.get());
        VJ_TEST_REQUIRE(published.origin->resources().capture_types.get()==job->resources.capture_types.get());
        ++authenticated_origins;
    }
    VJ_TEST_REQUIRE(authenticated_origins>0);
    // This low-level source fixture bypasses product package identity
    // construction. Origin identity alone cannot authorize its promotion.
    auto source_derivation=CheckedOptimizedGeneration::prepare_derived_candidate(component,4096,error);
    VJ_TEST_REQUIRE(!source_derivation && error=="optimized generation has different or unauthenticated function bindings");
    auto rejected_runtime=ComponentJobRuntime::create(component,16,4096,error);VJ_TEST_REQUIRE(rejected_runtime);
    rejected_runtime->tiers()->enable_native_promotion();
    for(std::uint32_t i=0;i<ComponentExecutionTiers::optimized_promotion_threshold;++i)
        (void)rejected_runtime->tiers()->promote_native_for_invocation(baseline->entry_function());
    VJ_TEST_REQUIRE(rejected_runtime->start_candidate_work(error));
    const auto rejected_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(60);
    while(error.empty() && std::chrono::steady_clock::now()<rejected_deadline){
        VJ_TEST_REQUIRE(!rejected_runtime->poll_candidate_work(error));
        if(error.empty())std::this_thread::yield();
    }
    VJ_TEST_REQUIRE(error=="optimized generation has different or unauthenticated function bindings");
    VJ_TEST_REQUIRE(!rejected_runtime->start_candidate_work(error));
    auto rejected_root=rejected_runtime->scheduler().submit_synchronous_root(
        baseline->entry_function(),{},error,rejected_runtime->tiers(),rejected_runtime->operations());
    VJ_TEST_REQUIRE(rejected_root);
    auto rejected_id=rejected_runtime->scheduler().pop(error);VJ_TEST_REQUIRE(rejected_id);
    auto rejected_step=rejected_runtime->scheduler().advance(*rejected_id,128,error);
    VJ_TEST_REQUIRE(rejected_step && rejected_step->failure==ComponentTaskStore::FailureKind::None);
    if(rejected_step->boundary)
        VJ_TEST_REQUIRE(rejected_step->boundary->action==ComponentJobFrames::Action::Return && rejected_runtime->scheduler().finish(*rejected_id,error));
    else VJ_TEST_REQUIRE(rejected_step->finished);
    VJ_TEST_REQUIRE(rejected_root->synchronous_result && rejected_root->synchronous_result->at(0)==7);
    if (!concurrent_units) std::cerr << concurrent_error << '\n';
    VJ_TEST_REQUIRE(concurrent_units && concurrent_units->size() == private_units->size());
    for (std::size_t i = 0; i < private_units->size(); ++i) {
        const auto expected = CheckedStorageUnitCodec::encode(*(*private_units)[i], {}, error);
        const auto concurrent = CheckedStorageUnitCodec::encode(*(*concurrent_units)[i], {}, error);
        VJ_TEST_REQUIRE(expected && concurrent && *expected == *concurrent);
    }
    bool borrowed_scalar_leaf = false;
    VJ_TEST_REQUIRE(component->ensure_function_plan(baseline->entry_function(), error));
    const auto entry_body = component->executable_body(baseline->entry_function());
    VJ_TEST_REQUIRE(entry_body);
    for (std::uint32_t instruction = 0; instruction < entry_body->instructions.size(); ++instruction) {
        if (entry_body->instructions[instruction].opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
        const auto plan = component->native_call_plan(baseline->entry_function(), instruction, error);
        VJ_TEST_REQUIRE(plan && plan->scalar_leaf_candidate);
        borrowed_scalar_leaf = plan->scalar_leaf_borrow_candidate;
        break;
    }
    VJ_TEST_REQUIRE(borrowed_scalar_leaf);
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_value_layouts(*component, *component, error));
    auto foreign_layouts = counter_program(true);
    VJ_TEST_REQUIRE(foreign_layouts &&
        !CheckedOptimizedGeneration::identical_value_layouts(*component, *foreign_layouts, error) && !error.empty());
    // Derivation must retain the admitted source owner and produce a
    // separately checked component. It is not installed in the live runtime.
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::derive({}, 4096, error));
    auto derived = CheckedOptimizedGeneration::derive(component, 4096, error);
    if (!derived) std::cerr << error << '\n';
    VJ_TEST_REQUIRE(derived && derived.get() != component.get());
    const auto& derived_body = derived->source()->owned_tables().functions_[derived->source()->entry_function()];
    for (const auto& instruction : derived_body.instructions)
        VJ_TEST_REQUIRE(instruction.opcode != VJ_CPP_OPCODE_CALL_DIRECT);
    auto derived_session = ComponentProductSession::create(derived, 32, 65536, error);
    VJ_TEST_REQUIRE(derived_session);
    auto derived_result = derived_session->execute(error);
    VJ_TEST_REQUIRE(derived_result && scalar(*derived_result) == 7 && derived_session->close(error));
    // Saturate the exact compiler pool with plan requests. Each worker must
    // lower on its existing compiler stack instead of submitting back to the
    // same full pool and waiting for an unavailable worker.
    auto fresh_lowered=CheckedSourceProgram::lower_admitted_graph(compiler->graph(),*entry,error);VJ_TEST_REQUIRE(fresh_lowered);
    fresh_lowered->attach_source_generation(compiler);
    auto fresh_source=std::move(*fresh_lowered).publish(error);VJ_TEST_REQUIRE(fresh_source);
    auto fresh_component=CheckedComponentProgram::freeze(fresh_source,4096,error);VJ_TEST_REQUIRE(fresh_component);
    auto* fresh_pool=fresh_component->compiler_pool();VJ_TEST_REQUIRE(fresh_pool && fresh_pool->worker_count());
    std::barrier all_workers(static_cast<std::ptrdiff_t>(fresh_pool->worker_count()));
    std::vector<CheckedComponentProgram::CompilerPool::AsyncResult> fresh_jobs;
    for(std::size_t i=0;i<fresh_pool->worker_count();++i){
        fresh_jobs.push_back(fresh_pool->submit_async([&]{
            all_workers.arrive_and_wait();
            std::string detail;
            if(!fresh_component->ensure_all_function_plans(detail))return CheckedExecutableBodyJobRegistry::Result{nullptr,detail,false,{}};
            return CheckedExecutableBodyJobRegistry::Result{fresh_component->executable_body(fresh_source->entry_function()),{},false,{}};
        }));
    }
    for(auto& job:fresh_jobs){
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(30);
        while(!job.ready()&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
        VJ_TEST_REQUIRE(job.ready());
        VJ_TEST_REQUIRE(job.get().succeeded());
    }
    auto units = CheckedStorageUnitCapture::capture(*component, {}, error);
    VJ_TEST_REQUIRE(units);
    VJ_TEST_REQUIRE(units->size() == private_units->size());
    for (std::size_t i = 0; i < units->size(); ++i) {
        const auto expected = CheckedStorageUnitCodec::encode(*(*units)[i], {}, error);
        const auto actual = CheckedStorageUnitCodec::encode(*(*private_units)[i], {}, error);
        VJ_TEST_REQUIRE(expected && actual && *expected == *actual);
    }
    const auto primary = component->primary_package_unit()
        ? std::optional{component->primary_package_unit()->identity()} : std::nullopt;
    std::optional<CheckedSourceProgram::ExecutionOrder> order;
    if (const auto& closure = component->linked_program()) {
        const auto identity = closure->function_identity(baseline->entry_function());
        VJ_TEST_REQUIRE(identity);
        order = CheckedSourceProgram::ExecutionOrder{*identity, {}};
        for (const auto row : baseline->initializers_snapshot()) {
            const auto initializer = closure->function_identity(row);
            VJ_TEST_REQUIRE(initializer);
            order->initializers.push_back(*initializer);
        }
    }
    const auto& initialization = baseline->module_initialization();
    baseline = CheckedStorageUnit::link(*units, error, primary, order ? &*order : nullptr,
        initialization ? &initialization->graph() : nullptr,
        initialization ? &initialization->root() : nullptr);
    VJ_TEST_REQUIRE(baseline);
    component = CheckedComponentProgram::freeze(baseline, 4096, error);
    VJ_TEST_REQUIRE(component && component->materialize_all_bodies_for_artifact(error));
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_function_bindings(*component, *component, error));
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::identical_function_bindings(*component, *foreign_layouts, error));
    VJ_TEST_REQUIRE(!error.empty());
    VJ_TEST_REQUIRE(!CheckedOptimizedGeneration::derive_for_shared_runtime(component, 0, error));
    auto shared_component = CheckedOptimizedGeneration::derive_for_shared_runtime(component, 4096, error);
    if (!shared_component) std::cerr << error << '\n';
    VJ_TEST_REQUIRE(shared_component && shared_component.get() != component.get());
    VJ_TEST_REQUIRE(shared_component->shapes().get() == component->shapes().get());
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_function_bindings(*component, *shared_component, error));
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_global_bindings(*component, *shared_component, error));
    auto original_runtime = ComponentJobRuntime::create(component, 32, 65536, error);
    VJ_TEST_REQUIRE(original_runtime);
    // A candidate frame can use the original value domain only with its own
    // checked operation owner. This is a direct frame test, not publication
    // through the scheduler or authorization to migrate a running job.
    {
        const auto entry = shared_component->source()->entry_function();
        auto plan = shared_component->function_plan(entry, error);
        VJ_TEST_REQUIRE(plan && plan->frame && plan->target);
        ComponentJobFrames frames(shared_component->shapes(), original_runtime->references(), 65536, 128, 64);
        const auto frame = frames.push(plan->frame, error); VJ_TEST_REQUIRE(frame);
        VJ_TEST_REQUIRE(frames.bind_execution(*frame, shared_component, entry, error));
        VJ_TEST_REQUIRE(!frames.bind_operations(original_runtime->operations(), error));
        auto candidate_operations = std::make_shared<ComponentJobOperations>(shared_component,
            original_runtime->heap(), original_runtime->references(), original_runtime->roots());
        VJ_TEST_REQUIRE(frames.bind_operations(candidate_operations, error));
        bool returned = false;
        for (unsigned turn = 0; turn < 16 && !returned; ++turn) {
            auto boundary = frames.advance(*frame, 64, error);
            if (!boundary) std::cerr << error << '\n';
            VJ_TEST_REQUIRE(boundary);
            returned = boundary->action == ComponentJobFrames::Action::Return;
            VJ_TEST_REQUIRE(returned || boundary->action == ComponentJobFrames::Action::Continue ||
                boundary->action == ComponentJobFrames::Action::Yield);
        }
        std::vector<std::uint64_t> result;
        const auto result_shape = shared_component->shapes()->graph().identity(plan->target->result_shape());
        VJ_TEST_REQUIRE(returned && result_shape && frames.read_returned(*frame, *result_shape, result, error));
        VJ_TEST_REQUIRE(result == std::vector<std::uint64_t>{7} && frames.pop(*frame, error));
    }
    auto shared_host_proof=ComponentHostExecutor::prepare_candidate_host_bindings(shared_component,error);VJ_TEST_REQUIRE(shared_host_proof);
    VJ_TEST_REQUIRE(original_runtime->host().verify_candidate_host_bindings(shared_host_proof, error));
    auto foreign_host_proof=ComponentHostExecutor::prepare_candidate_host_bindings(foreign_layouts,error);VJ_TEST_REQUIRE(foreign_host_proof);
    VJ_TEST_REQUIRE(!original_runtime->host().verify_candidate_host_bindings(foreign_host_proof, error));
    std::stop_source stopped_host_proof;(void)stopped_host_proof.request_stop();
    VJ_TEST_REQUIRE(!ComponentHostExecutor::prepare_candidate_host_bindings(shared_component,error,stopped_host_proof.get_token()));
    VJ_TEST_REQUIRE(error=="candidate host proof cancelled");
    VJ_TEST_REQUIRE(shared_component->invalidate_function_plan_if_body_shape_mismatch(shared_component->source()->entry_function(),0));
    VJ_TEST_REQUIRE(!original_runtime->host().verify_candidate_host_bindings(shared_host_proof,error));
    VJ_TEST_REQUIRE(error=="candidate host proof has a stale function plan");
    auto shared_session = ComponentProductSession::create(shared_component, 32, 65536, error);
    VJ_TEST_REQUIRE(shared_session);
    auto shared_result = shared_session->execute(error);
    VJ_TEST_REQUIRE(shared_result && scalar(*shared_result) == 7 && shared_session->close(error));
    auto optimized = baseline->republish_optimized(error);
    if (!optimized) std::cerr << error << '\n';
    VJ_TEST_REQUIRE(optimized);
    auto optimized_component = CheckedComponentProgram::freeze(optimized, 4096, error);
    VJ_TEST_REQUIRE(optimized_component);
    VJ_TEST_REQUIRE(CheckedOptimizedGeneration::identical_function_bindings(
        *component, *optimized_component, error));
    bool converted = false;
    const auto& body = optimized->owned_tables().functions_[optimized->entry_function()];
    for (const auto& instruction : body.instructions) {
        VJ_TEST_REQUIRE(instruction.opcode != VJ_CPP_OPCODE_CALL_DIRECT);
        if (instruction.opcode == VJ_CPP_OPCODE_INT_TO_FLOAT) {
            converted = true;
            VJ_TEST_REQUIRE(instruction.left < body.descriptor.value_count);
        }
    }
    VJ_TEST_REQUIRE(converted);
    for (const auto& source : {baseline, optimized}) {
        auto component = CheckedComponentProgram::freeze(source, 4096, error);
        VJ_TEST_REQUIRE(component);
        auto session = ComponentProductSession::create(component, 32, 65536, error);
        VJ_TEST_REQUIRE(session);
        auto result = session->execute(error);
        VJ_TEST_REQUIRE(result && scalar(*result) == 7 && session->close(error));
    }
    std::cout << "numeric leaf inlining: source-derived baseline/optimized conversion5.0 returns7 without direct leaf call passed\n";
}
static void native_instruction_image_tags_preserve_conversions() {
    using Native = ComponentNativeInstruction;
    static_assert(static_cast<std::uint8_t>(Native::Kind::ScalarUnary) == 13);
    static_assert(static_cast<std::uint8_t>(Native::Binary::EqualFloat) == 12);
    for (unsigned byte = 0; byte < 256; ++byte) {
        Native kind; kind.kind = static_cast<Native::Kind>(byte);
        VJ_TEST_REQUIRE(kind.valid_tags() == (byte < 14));
        Native binary; binary.binary = static_cast<Native::Binary>(byte);
        VJ_TEST_REQUIRE(binary.valid_tags() == (byte < 13));
    }
    std::string error;
    auto program = counter_program(true);
    CheckedProgramArtifact::Digest producer{};
    for (bool aot : {false, true}) {
        std::optional<ComponentNativeImage> native;
        if (aot) {
            native = ComponentBaselineCode::emit_image(program, error);
            VJ_TEST_REQUIRE(native);
        }
        auto wire = CheckedProgramArtifact::encode(*program, "numericTagControl.vj", producer,
            {}, error, aot, native ? &*native : nullptr);
        VJ_TEST_REQUIRE(wire);
        auto restored = CheckedProgramArtifact::decode(*wire, producer, {}, error);
        if (!restored) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(restored && restored->aot_package == aot);
        auto session = ComponentProductSession::create(restored->component, 128, 4096,
            error, {}, stdout, {}, nullptr, nullptr, aot, restored->native_image);
        VJ_TEST_REQUIRE(session);
        auto result = session->execute(error);
        VJ_TEST_REQUIRE(result && std::bit_cast<double>(scalar(*result)) == 101.0);
        VJ_TEST_REQUIRE(session->close(error));
    }
    const auto image = program->build_execution_image(true);
    VJ_TEST_REQUIRE(image);
    for (unsigned mutation = 0; mutation < 5; ++mutation) {
        auto candidate = std::make_shared<CheckedSourceProgram::ExecutionImage>(*image);
        auto& instruction = candidate->native_instructions[program->source()->entry_function()][0];
        if (mutation == 1) instruction.kind = Native::Kind::Count;
        if (mutation == 2) instruction.kind = static_cast<Native::Kind>(255);
        if (mutation == 3) instruction.binary = Native::Binary::Count;
        if (mutation == 4) instruction.binary = static_cast<Native::Binary>(255);
        const auto layouts = program->shapes()->layouts();
        auto source = CheckedSourceProgram::publish_tables(program->source()->owned_tables(), error,
            nullptr, CheckedSourceProgram::PublicationTier::Baseline, nullptr,
            std::make_shared<const std::vector<ValueLayout>>(layouts.begin(), layouts.end()), {}, candidate,
            program->source()->linked_metadata());
        VJ_TEST_REQUIRE(source);
        auto restored = CheckedComponentProgram::restore(source, 4096, error);
        // Component plans are lazy; demand their admission without execution.
        const bool admitted = restored && restored->ensure_all_function_plans(error);
        if (!mutation) { VJ_TEST_REQUIRE(admitted && error.empty()); continue; }
        if (admitted || error != "execution image native instruction kind is invalid")
            std::cerr << "malformed native image: admitted=" << admitted << " error=" << error << '\n';
        VJ_TEST_REQUIRE(!admitted && error == "execution image native instruction kind is invalid");
    }
    std::cout << "native instruction tags: 512 byte-domain checks, program/AOT conversion101 and four malformed images passed\n";
}
static void numeric_conversion_admission_keeps_operand_checks() {
    VjCppScalarCfgInstruction instructions[]{
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=1},
        {.opcode=VJ_CPP_OPCODE_INT_TO_FLOAT,.result=1,.result_type=VJ_CPP_SCALAR_FLOAT,.left=0}
    };
    VjCppScalarCfgBlock block{.instruction_count=2,
        .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_FLOAT}};
    VjCppScalarCfgFunctionView view{};
    view.value_count=2;view.result_type=VJ_CPP_SCALAR_FLOAT;
    view.block_count=1;view.blocks=&block;view.instruction_count=2;view.instructions=instructions;
    std::string error;
    std::vector<ScalarType> types;
    for (bool product : {false,true}) {
        error.clear();VJ_TEST_REQUIRE(admit_cfg_function(&view,error,types,product));
        instructions[0].opcode=VJ_CPP_OPCODE_BOOL_CONSTANT;
        instructions[0].result_type=VJ_CPP_SCALAR_BOOL;
        error.clear();VJ_TEST_REQUIRE(!admit_cfg_function(&view,error,types,product));
        instructions[0].opcode=VJ_CPP_OPCODE_INT_CONSTANT;
        instructions[0].result_type=VJ_CPP_SCALAR_INT;
        instructions[1].result_type=VJ_CPP_SCALAR_INT;
        error.clear();VJ_TEST_REQUIRE(!admit_cfg_function(&view,error,types,product));
        instructions[1].result_type=VJ_CPP_SCALAR_FLOAT;
        instructions[1].left=2;
        error.clear();VJ_TEST_REQUIRE(!admit_cfg_function(&view,error,types,product));
        instructions[1].left=0;
        instructions[1].opcode=UINT32_MAX;
        error.clear();VJ_TEST_REQUIRE(!admit_cfg_function(&view,error,types,product));
        instructions[1].opcode=VJ_CPP_OPCODE_INT_TO_FLOAT;
    }
}
static void pump_returns_scheduler_yield_to_its_host() {
    std::string error;
    auto compiler = vj::semantic::CheckedSourceOwner::check(
        "func spin() -> int { mut value = 0; while value < 1000 { value = value + 1; } return value; } "
        "func main() -> int { if false { return spin(); } return 7; }",
        std::filesystem::absolute("tests/pumpHostYield.vj").string(), error);
    VJ_TEST_REQUIRE(compiler);
    const auto* entry = symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table, "main");
    VJ_TEST_REQUIRE(entry);
    auto lowered = CheckedSourceProgram::lower_admitted_graph(compiler->graph(), *entry, error);
    VJ_TEST_REQUIRE(lowered);
    lowered->attach_source_generation(compiler);
    auto source = std::move(*lowered).publish(error);
    auto code = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(code);
    auto session = ComponentProductSession::create(code, 16, 65536, error);
    VJ_TEST_REQUIRE(session);
    auto first_result = session->execute(error);
    VJ_TEST_REQUIRE(first_result && first_result->scalar(error)->bits == 7);
    auto& runtime = *session->runtime();
    std::uint32_t spin = UINT32_MAX;
    for (std::uint32_t n = 0; n < source->function_names().size(); ++n)
        if (source->function_names()[n] == "spin") spin = n;
    VJ_TEST_REQUIRE(spin != UINT32_MAX);
    const std::array<std::span<const std::uint64_t>, 0> arguments{};
    auto busy = runtime.scheduler().submit_synchronous_root(spin, arguments, error, runtime.tiers(), runtime.operations());
    auto peer = runtime.scheduler().submit_synchronous_root(source->entry_function(), arguments, error, runtime.tiers(), runtime.operations());
    VJ_TEST_REQUIRE(busy && peer);
    std::vector<ComponentJobScheduler::Id> terminals;
    ComponentJobPump pump(runtime, {}, [&](auto id, auto failure) {
        VJ_TEST_REQUIRE(failure == ComponentTaskStore::FailureKind::None);
        terminals.push_back(id);
    });
    const auto first = pump.pump(1, error);
    VJ_TEST_REQUIRE(first && *first == ComponentJobPump::Turn::Yielded && terminals.empty());
    for (unsigned turn = 0; turn < 16 && terminals.empty(); ++turn)
        VJ_TEST_REQUIRE(pump.pump(1, error));
    VJ_TEST_REQUIRE(terminals.size() == 1 && terminals[0] == peer->id);
    VJ_TEST_REQUIRE(peer->synchronous_result && peer->synchronous_result->at(0) == 7);
    VJ_TEST_REQUIRE(runtime.scheduler().cancel(busy->id, error));
    VJ_TEST_REQUIRE(pump.pump(1, error) && terminals.size() == 1);
    auto completed = session->submit(spin, error);
    VJ_TEST_REQUIRE(completed && completed->scalar(error)->bits == 1000 && session->close(error));
    std::cout << "pump host yield: bounded turn, independent peer, cancellation and finite resume passed\n";
}

static void generated_lowering_types_survive_source_publication() {
    using Context = CheckedSourceProgram::LoweringContext;
    static_assert(!std::is_copy_constructible_v<Context::GeneratedTypes>);
    static_assert(!std::is_move_constructible_v<Context::GeneratedTypes>);
    std::string error;
    auto compiler = vj::semantic::CheckedSourceOwner::check(
        "let enabled: bool = true; func main() -> int { mut total = 0; "
        "for value in [1, 2, 3] { if enabled && value > 0 { total = total + value; } } return total; }",
        std::filesystem::absolute("tests/generatedTypeLifetime.vj").string(), error);
    VJ_TEST_REQUIRE(compiler);
    const auto* entry = symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table, "main");
    VJ_TEST_REQUIRE(entry);
    auto lowered = CheckedSourceProgram::lower_admitted_graph(compiler->graph(), *entry, error);
    VJ_TEST_REQUIRE(lowered);
    lowered->attach_source_generation(compiler);
    auto source = std::move(*lowered).publish(error);
    VJ_TEST_REQUIRE(source);
    auto context = source->lowering_context();
    VJ_TEST_REQUIRE(context);
    const auto& generated = context->generated_types;
    const auto check_root = [&](const Type* type, std::uint32_t storage) {
        const auto found = context->type_identities.find(type);
        VJ_TEST_REQUIRE(found != context->type_identities.end() && found->second);
        VJ_TEST_REQUIRE(checked_type_storage(source->checked_types(), found->second - 1) == storage);
    };
    check_root(&generated.integer, VJ_CPP_SCALAR_INT);
    check_root(&generated.boolean, VJ_CPP_SCALAR_BOOL);
    check_root(&generated.initializer_completion, VJ_CPP_SCALAR_VOID);
    check_root(&generated.initializer_signature, VJ_CPP_SCALAR_FUNCTION);
    VJ_TEST_REQUIRE(generated.initializer_signature.as.function.return_type == &generated.initializer_completion);
    VJ_TEST_REQUIRE(source->function_is_lazy(source->entry_function()));
    // lower_impl has returned. Lower all bodies, admit their canonical anchors,
    // and execute the generated loop/comparison types from the retained owner.
    {
        auto code = CheckedComponentProgram::freeze(source, 4096, error);
        VJ_TEST_REQUIRE(code && code->materialize_all_bodies_for_artifact(error));
        auto run = ComponentProductSession::create(code, 32, 65536, error);
        VJ_TEST_REQUIRE(run);
        auto result = run->execute(error);
        VJ_TEST_REQUIRE(result && result->scalar(error)->bits == 6 && run->close(error));
    }
    std::weak_ptr<const Context> lifetime = context;
    context.reset();
    VJ_TEST_REQUIRE(!lifetime.expired());
    source.reset();
    VJ_TEST_REQUIRE(lifetime.expired());
    std::cout << "generated lowering types: canonical keys, delayed loop execution and generation lifetime passed\n";
}

static void lazy_lambda_publishes_its_environment_prefix() {
    std::string error;
    auto compiler=vj::semantic::CheckedSourceOwner::check(
        "let base: int = 1; func main() -> int { mut value = 40; "
        "let read = (delta: int) => { value = value + delta; return base + value; }; return read(1); }",
        std::filesystem::absolute("tests/lazyEnvironmentPrefix.vj").string(),error);
    VJ_TEST_REQUIRE(compiler);
    const auto* entry=symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table,"main");
    VJ_TEST_REQUIRE(entry);
    auto lowered=CheckedSourceProgram::lower_admitted_graph(compiler->graph(),*entry,error);
    VJ_TEST_REQUIRE(lowered); lowered->attach_source_generation(compiler);
    auto source=std::move(*lowered).publish(error); VJ_TEST_REQUIRE(source);
    auto component=CheckedComponentProgram::freeze(source,4096,error); VJ_TEST_REQUIRE(component);
    VJ_TEST_REQUIRE(component->materialize_deferred_body(source->entry_function(),error));
    std::uint32_t target=UINT32_MAX, capture_at=UINT32_MAX;
    for (const auto& op : source->owned_tables().functions_[source->entry_function()].instructions)
        if (op.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE) { target=op.target_function; capture_at=op.reserved; }
    VJ_TEST_REQUIRE(target!=UINT32_MAX && capture_at<source->owned_tables().captures_.size() && source->function_is_lazy(target));
    const auto valid=validate_capture_type_relationships(source->owned_tables(),error);
    if (!valid) std::cerr << "parent complete, lambda lazy: " << error << '\n';
    VJ_TEST_REQUIRE(valid);
    const auto& target_body=source->owned_tables().functions_[target];
    const auto capture_slot=source->owned_tables().captures_[capture_at].target_local_slot;
    VJ_TEST_REQUIRE(capture_slot<target_body.descriptor.local_count &&
        target_body.local_type_roots[capture_slot]!=0);
    VJ_TEST_REQUIRE(target_body.descriptor.local_count == 3 &&
        target_body.local_type_roots[2] == 0); // Ordered global capture hole.
    auto malformed=source->owned_tables();
    malformed.captures_[capture_at].target_local_slot=target_body.descriptor.local_count;
    VJ_TEST_REQUIRE(!validate_capture_type_relationships(malformed,error));
    malformed=source->owned_tables();
    malformed.captures_[capture_at].source_local_slot=malformed.functions_[source->entry_function()].descriptor.local_count;
    VJ_TEST_REQUIRE(!validate_capture_type_relationships(malformed,error));
    CheckedPackageId package{}; package.digest[0]=239;
    auto storage=fixture_storage(package,{},source);
    const CheckedProgramTablesLinker::StorageInput input{&source->owned_tables(),storage.layout->body_order()};
    auto linked=CheckedSourceProgram::publish_linked_storage(std::span(&input,1),*storage.layout,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,
        std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
            std::vector<CheckedSourceProgram::StorageSource>{storage}));
    if (!linked) std::cerr << "lazy environment partial link: " << error << '\n';
    VJ_TEST_REQUIRE(linked);
    auto code=CheckedComponentProgram::freeze(linked,4096,error);VJ_TEST_REQUIRE(code);
    auto run=ComponentProductSession::create(code,32,4096,error);VJ_TEST_REQUIRE(run);
    auto result=run->execute(error);VJ_TEST_REQUIRE(result && result->scalar(error)->bits==42 && run->close(error));
    std::cout << "lazy lambda environment prefix: parent-only publication, strict forged slots, linked result42 passed\n";
}

static void authenticated_external_nominals_normalize_before_construction() {
    std::string error;
    auto compiler=vj::semantic::CheckedSourceOwner::check(
        "func leaf() -> int { return 42; } func main() -> int { return leaf(); }",
        std::filesystem::absolute("tests/externalNominalConstruction.vj").string(),error);VJ_TEST_REQUIRE(compiler);
    auto* analyzer=compiler->graph().nodes()[0].analyzer;
    auto* leaf=symbol_table_lookup(analyzer->symbol_table,"leaf");VJ_TEST_REQUIRE(leaf);
    ASTDecl declaration{};declaration.type=ASTDeclType::DECL_STRUCT;declaration.location.offset=7;
    declaration.as.struct_decl.name="Remote";declaration.as.struct_decl.name_length=6;
    ASTDecl* declarations[]{&declaration};ASTProgram program{};program.declarations=declarations;program.decl_count=1;
    VJModule provider{};provider.status=MODULE_STATUS_LOADED;provider.semantic_interface_only=true;
    provider.semantic_pack_owner_path="/checked/provider.program";
    provider.semantic_pack_ownership=VJSemanticPackOwnership::INSTALLED_AGGREGATE;
    provider.resolved_path="/checked/provider.vj";provider.semantic_symbol_table=analyzer->symbol_table;provider.ast=&program;
    vj::semantic::SemanticBodyStore provider_store;
    provider_store.bindings=std::make_shared<vj::semantic::SemanticBodyBindings>();
    provider.checked_body_store=&provider_store;
    leaf->definition_owner=&provider;
    auto proof=vj::semantic::CheckedCompilationGraph::admit(*analyzer,error);VJ_TEST_REQUIRE(proof);
    VJ_TEST_REQUIRE(proof->has_external_nominal_declaration(provider.resolved_path,"Remote",7));
    Type integer{};integer.kind=TypeKind::TYPE_INT;Type text{};text.kind=TypeKind::TYPE_STRING;
    TypeField field{};field.name="value";field.name_length=5;field.type=&integer;
    Type first{};first.kind=TypeKind::TYPE_STRUCT;auto& nominal=first.as.structure;
    nominal.name="Remote";nominal.name_length=6;nominal.defining_module_path=provider.resolved_path;
    nominal.declaration_offset=7;nominal.has_declaration_offset=true;nominal.fields=&field;nominal.field_count=1;
    Type second=first;const Type* roots[]{&first,&second};
    std::unordered_map<const Type*,std::uint32_t> ids;
    std::vector<SourceNominalOrigin> origins;
    auto unowned=CheckedTypeGraph::capture_source(roots,error,&ids,&origins);VJ_TEST_REQUIRE(unowned);
    VJ_TEST_REQUIRE(!unowned->equivalent(ids.at(&first),ids.at(&second)));
    CheckedFunctionConstruction rejected(*unowned);VJ_TEST_REQUIRE(!rejected.type_key(*unowned->identity(ids.at(&first)),error));
    auto graph=CheckedTypeGraph::capture_source(roots,error,&ids,&origins,&*proof);VJ_TEST_REQUIRE(graph);
    VJ_TEST_REQUIRE(authenticate_source_nominals(*proof,*graph,origins,error));
    VJ_TEST_REQUIRE(graph->equivalent(ids.at(&first),ids.at(&second)) && !origins[ids.at(&first)].declaration);
    CheckedFunctionConstruction construction(*graph);
    const auto key=construction.type_key(*graph->identity(ids.at(&first)),error);VJ_TEST_REQUIRE(key);
    const Type* shared_roots[]{&first,&first};
    auto shared=CheckedTypeGraph::capture_source(shared_roots,error,&ids,nullptr,&*proof);VJ_TEST_REQUIRE(shared);
    CheckedFunctionConstruction shared_construction(*shared);
    VJ_TEST_REQUIRE(shared_construction.type_key(*shared->identity(ids.at(&first)),error)==key);
    second.as.structure.defining_module_path="/forged/provider.vj";
    auto foreign=CheckedTypeGraph::capture_source(roots,error,&ids,nullptr,&*proof);VJ_TEST_REQUIRE(foreign);
    CheckedFunctionConstruction foreign_construction(*foreign);
    VJ_TEST_REQUIRE(!foreign_construction.type_key(*foreign->identity(ids.at(&second)),error));
    second=first;TypeField conflict=field;conflict.type=&text;second.as.structure.fields=&conflict;
    VJ_TEST_REQUIRE(!CheckedTypeGraph::capture_source(roots,error,nullptr,nullptr,&*proof));
    second=first;
    unsigned failures=0;bool recovered=false;
    for(int budget=0;budget<=8192;budget=budget?budget*2:1) {
        bool oom=false;std::optional<CheckedTypeGraph> attempt;fail_after=budget;
        try {attempt=CheckedTypeGraph::capture_source(roots,error,nullptr,nullptr,&*proof);}
        catch(const std::bad_alloc&) {oom=true;}
        fail_after=-1;
        if(!oom) {VJ_TEST_REQUIRE(attempt);recovered=true;break;}
        ++failures;VJ_TEST_REQUIRE(CheckedTypeGraph::capture_source(roots,error,nullptr,nullptr,&*proof));
    }
    VJ_TEST_REQUIRE(recovered && failures>0);
    leaf->definition_owner=nullptr;
    std::cout<<"external nominal construction: admitted pointerless owners, duplicate sharing, forged paths, schema conflict and sampled allocation retry passed\n";
}

static void concrete_function_construction_is_order_independent() {
    std::string error;
    const auto node=[](IRTypeKind kind,std::vector<std::uint32_t> children={}) {
        CheckedTypeNode value;value.kind=kind;value.children.assign(children.begin(), children.end());return value;
    };
    auto record=node(IR_TYPE_STRUCT,{1,0});record.name="Node";record.defining_module="/canonical/types.vj";
    record.has_declaration_offset=true;record.declaration_offset=12;record.nominal_declaration_id=1;
    record.field_names={"next","value"};
    auto a=CheckedTypeGraph::admit_owned({node(IR_TYPE_I64),node(IR_TYPE_PTR,{2}),record},{2},error);VJ_TEST_REQUIRE(a);
    record.children={2,3};record.nominal_declaration_id=2;
    auto b=CheckedTypeGraph::admit_owned({node(IR_TYPE_I1),record,node(IR_TYPE_PTR,{1}),node(IR_TYPE_I64)},{1,0},error);VJ_TEST_REQUIRE(b);
    CheckedFunctionConstruction ka(*a),kb(*b);
    const auto first=ka.type_key(*a->identity(2),error),second=kb.type_key(*b->identity(1),error);
    VJ_TEST_REQUIRE(first && second && first==second);
    record.defining_module="/other/types.vj";
    auto c=CheckedTypeGraph::admit_owned({node(IR_TYPE_I1),record,node(IR_TYPE_PTR,{1}),node(IR_TYPE_I64)},{1},error);VJ_TEST_REQUIRE(c);
    CheckedFunctionConstruction kc(*c);VJ_TEST_REQUIRE(kc.type_key(*c->identity(1),error)!=first);
    const auto relocated_key=[&](std::string module) {
        auto owned_record=node(IR_TYPE_STRUCT);
        owned_record.name="Database";owned_record.defining_module=std::move(module);
        owned_record.has_declaration_offset=true;owned_record.declaration_offset=68;
        owned_record.nominal_declaration_id=1;
        auto graph=CheckedTypeGraph::admit_owned({owned_record},{0},error);VJ_TEST_REQUIRE(graph);
        CheckedFunctionConstruction identity(*graph);
        return identity.type_key(*graph->identity(0),error);
    };
    const auto build_tree_stdlib=relocated_key("/candidate/cpp-runtime/stdlib/std/dbTypes.vj");
    const auto installed_stdlib=relocated_key(
        "/work/zig-out/targets/aarch64-linux/cpp-runtime/stdlib/std/dbTypes.vj");
    VJ_TEST_REQUIRE(build_tree_stdlib && installed_stdlib && build_tree_stdlib==installed_stdlib);
    const auto source_package=relocated_key("/repo/vj_packages/auth/src/session.vj");
    const auto installed_package=relocated_key("/opt/vj_packages/auth/src/session.vj");
    VJ_TEST_REQUIRE(source_package && installed_package && source_package==installed_package);
    VJ_TEST_REQUIRE(!ka.type_key(0,error) && !ka.type_key(UINT32_MAX,error));
    record.nominal_declaration_id=0;
    auto anonymous=CheckedTypeGraph::admit_owned({node(IR_TYPE_I1),record,node(IR_TYPE_PTR,{1}),node(IR_TYPE_I64)},{1},error);VJ_TEST_REQUIRE(anonymous);
    CheckedFunctionConstruction unowned(*anonymous);VJ_TEST_REQUIRE(!unowned.type_key(*anonymous->identity(1),error));
    CheckedFunctionConstruction::Digest declaration{};declaration[0]=91;
    CheckedSourceProgram::SourceFunctionOrigin sample;
    sample.parameterized=true;sample.argument_types={*a->identity(2),*a->identity(0)};
    const auto expected=ka.function_key(sample,declaration,nullptr,error);VJ_TEST_REQUIRE(expected);
    auto bad=sample;bad.parameterized=false;VJ_TEST_REQUIRE(!ka.function_key(bad,declaration,nullptr,error));
    bad={};bad.kind=CheckedSourceProgram::SourceFunctionOrigin::Kind::Lambda;
    VJ_TEST_REQUIRE(!ka.function_key(bad,declaration,nullptr,error));
    unsigned failures=0;bool recovered=false;
    for(int budget=0;budget<=2048;budget=budget?budget*2:1) {
        CheckedFunctionConstruction retry(*a);std::optional<CheckedFunctionConstruction::Digest> key;bool oom=false;
        fail_after=budget;
        try {key=retry.function_key(sample,declaration,nullptr,error);} catch(const std::bad_alloc&) {oom=true;}
        fail_after=-1;
        if(!oom) {VJ_TEST_REQUIRE(key==expected);recovered=true;break;}
        ++failures;VJ_TEST_REQUIRE(retry.function_key(sample,declaration,nullptr,error)==expected);
    }
    VJ_TEST_REQUIRE(recovered && failures>0);
    const std::string text="func phantom<T>() -> int { return 7; } "
        "func make<T>() -> func() -> int { return () => 7; } "
        "let first: func() -> int = () => 1; let second: func() -> int = () => 2; "
        "export func left() -> int { let work = make<int>(); return phantom<int>() + work(); } "
        "export func right() -> int { let work = make<string>(); return phantom<string>() + work(); } "
        "func main() -> int { return left() + right(); }";
    const auto path=std::filesystem::absolute("tests/functionConstruction.vj").string();
    std::vector<CheckedFunctionConstruction::Digest> reference;CheckedFunctionConstruction::Digest previous_entry{};
    for(unsigned arena=0;arena<2;++arena) {
        auto owner=vj::semantic::CheckedSourceOwner::check(text,path,error);
        if(!owner)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(owner);
        const auto* analyzer=owner->graph().nodes()[0].analyzer;
        VJModule module{};module.status=MODULE_STATUS_LOADED;module.compile_phase=MODULE_COMPILE_PHASE_FINALIZED;
        module.ast=const_cast<ASTProgram*>(analyzer->checked_module_program);
        module.semantic_analyzer=const_cast<SemanticAnalyzer*>(analyzer);module.semantic_symbol_table=analyzer->symbol_table;
        module.source=text.c_str();module.source_length=text.size();module.resolved_path=path.c_str();
        vj::PackageTypedProduct product;VJ_TEST_REQUIRE(product.publish_module(path,&module) && product.seal(static_cast<VJModuleLoader*>(analyzer->module_loader),path));
        for(unsigned order=0;order<2;++order) {
            const auto* entry=symbol_table_lookup(analyzer->symbol_table,order?"right":"left");VJ_TEST_REQUIRE(entry);
            auto lowered=CheckedSourceProgram::lower_admitted_graph(owner->graph(),*entry,error);
            if(!lowered)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(lowered);
            CheckedFunctionConstruction construction(lowered->checked_types());
            std::vector<CheckedFunctionConstruction::Digest> keys,phantoms,local_lambdas,global_lambdas;
            std::vector<std::uint32_t> phantom_signatures;
            const auto origins=lowered->source_function_origins();
            for(std::size_t i=0;i<origins.size();++i) {
                const auto& origin=origins[i];const auto* item=product.declaration(origin.declaration);VJ_TEST_REQUIRE(item);
                const auto* parent=origin.parent_instance==UINT32_MAX?nullptr:&keys.at(origin.parent_instance);
                const auto key=construction.function_key(origin,item->identity,parent,error);VJ_TEST_REQUIRE(key);keys.push_back(*key);
                if(origin.kind==CheckedSourceProgram::SourceFunctionOrigin::Kind::Instance && origin.definition &&
                    std::string_view(origin.definition->name)=="phantom") {
                    VJ_TEST_REQUIRE(origin.argument_types.size()==1);phantoms.push_back(*key);
                    phantom_signatures.push_back(lowered->function_signature_indices()[i]);
                }
                if(origin.kind==CheckedSourceProgram::SourceFunctionOrigin::Kind::Lambda)
                    (parent?local_lambdas:global_lambdas).push_back(*key);
            }
            VJ_TEST_REQUIRE(phantoms.size()==2 && phantoms[0]!=phantoms[1] && phantom_signatures[0]==phantom_signatures[1]);
            VJ_TEST_REQUIRE(local_lambdas.size()==2 && local_lambdas[0]!=local_lambdas[1]);
            VJ_TEST_REQUIRE(global_lambdas.size()==2 && global_lambdas[0]!=global_lambdas[1]);
            if(!arena && !order) previous_entry=keys.front();
            if(order) VJ_TEST_REQUIRE(keys.front()!=previous_entry);
            std::sort(keys.begin(),keys.end());
            if(reference.empty())reference=keys;else VJ_TEST_REQUIRE(reference==keys);
            lowered->attach_source_generation(owner);auto source=std::move(*lowered).publish(error);VJ_TEST_REQUIRE(source);
            auto code=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(code);
            auto run=ComponentProductSession::create(code,64,65536,error);VJ_TEST_REQUIRE(run);
            const auto result=run->execute(error);VJ_TEST_REQUIRE(result && result->scalar(error)->bits==14 && run->close(error));
        }
    }
    std::cout<<"concrete function construction: reverse entry, fresh arenas, phantom arguments, lambda parents, cyclic nominal roots, wide symbols and sampled allocation retry passed\n";
}

static void declaration_owned_initializers_keep_generic_closures() {
    std::string error;
    auto compiler=vj::semantic::CheckedSourceOwner::check(
        "func echo<T>(value: T) -> T { return value; } "
        "mut order: int = 0; "
        "func mark(value: int) -> int { order = order * 10 + value; return order; } "
        "let first: int = mark(1); let second: int = mark(2); "
        "let number: func() -> int = () => echo<int>(30); "
        "let word: func() -> string = () => echo<string>(\"owned\"); "
        "func main() -> int { if first != 1 || second != 12 || order != 12 { return -1; } "
        "if word() != \"owned\" { return -2; } return number() + order; }",
        std::filesystem::absolute("tests/initializerConstruction.vj").string(),error);
    if(!compiler)std::cerr << error << '\n';VJ_TEST_REQUIRE(compiler);
    const auto* entry=symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table,"main");VJ_TEST_REQUIRE(entry);
    auto lowered=CheckedSourceProgram::lower_admitted_graph(compiler->graph(),*entry,error);VJ_TEST_REQUIRE(lowered);
    auto context=lowered->lowering_context();VJ_TEST_REQUIRE(context && context->instances);
    const auto& records=context->instances->global_initializers;
    VJ_TEST_REQUIRE(records.size()==5);
    const auto origins=lowered->source_global_origins();VJ_TEST_REQUIRE(origins.size()==records.size());
    std::unordered_set<const CheckedInstanceTypeView*> views;
    for(std::size_t i=0;i<records.size();++i)
        VJ_TEST_REQUIRE(records[i] && records[i]->definition==origins[i] && views.insert(&records[i]->types).second);
    std::size_t global_lambdas=0;
    for(const auto& lambda:context->lambdas) if(lambda.global) {
        ++global_lambdas;VJ_TEST_REQUIRE(lambda.owner<records.size());
        const auto& record=*records[lambda.owner];
        VJ_TEST_REQUIRE(lambda.types==&record.types &&
            std::any_of(record.discovery.lambda_bodies.begin(),record.discovery.lambda_bodies.end(),[&](const auto& item) {return item.body==lambda.body;}) &&
            lowered->source_function_origins()[lambda.identity].declaration==record.definition->declaration &&
            lowered->function_is_lazy(lambda.identity));
    }
    VJ_TEST_REQUIRE(global_lambdas==2);
    std::vector<const Symbol*> definitions;
    for(const auto& record:compiler->graph().nodes()[0].analyzer->declarations.entries())
        if(record.symbol && record.symbol->kind==SYMBOL_FUNCTION && record.symbol->declaration &&
            record.symbol->declaration->type==ASTDeclType::DECL_FUNCTION) definitions.push_back(record.symbol);
    {
        CheckedExecutionInstances rejected(&compiler->graph(),error);
        const std::array duplicate{origins[0],origins[0]};
        VJ_TEST_REQUIRE(!rejected.collect(definitions,*entry,duplicate) &&
            error=="global initializer requires a unique canonical checked declaration");
    }
    unsigned failures=0;bool recovered=false;
    for(int budget=0;budget<=32768;budget=budget?budget*2:1) {
        std::optional<CheckedSourceProgram> attempt;bool oom=false;fail_after=budget;
        try {attempt=CheckedSourceProgram::lower_admitted_graph(compiler->graph(),*entry,error);}
        catch(const std::bad_alloc&) {oom=true;}
        const bool injected=fail_after<0;
        fail_after=-1;
        if(!oom && !attempt) {
            VJ_TEST_REQUIRE(injected && error=="out of memory while capturing checked aggregate layouts");
            oom=true;
        }
        if(!oom) {VJ_TEST_REQUIRE(attempt);recovered=true;break;}
        ++failures;
        auto retry=CheckedSourceProgram::lower_admitted_graph(compiler->graph(),*entry,error);
        VJ_TEST_REQUIRE(retry && retry->lowering_context()->instances->global_initializers.size()==5);
    }
    VJ_TEST_REQUIRE(recovered && failures>0);
    lowered->attach_source_generation(compiler);
    auto source=std::move(*lowered).publish(error);VJ_TEST_REQUIRE(source);
    auto code=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(code);
    std::weak_ptr<const vj::semantic::CheckedSourceOwner> weak=compiler;compiler.reset();lowered.reset();
    VJ_TEST_REQUIRE(!weak.expired());
    auto run=ComponentProductSession::create(code,64,65536,error);VJ_TEST_REQUIRE(run);
    auto result=run->execute(error);VJ_TEST_REQUIRE(result && result->scalar(error)->bits==42);
    result=run->submit(source->entry_function(),error);
    VJ_TEST_REQUIRE(result && result->scalar(error)->bits==42 && run->close(error));run.reset();result.reset();
    CheckedProgramArtifact::Digest producer{};
    auto bytes=CheckedProgramArtifact::encode(*code,"initializerConstruction.vj",producer,{},error);VJ_TEST_REQUIRE(bytes);
    auto loaded=CheckedProgramArtifact::decode(*bytes,producer,{},error);
    VJ_TEST_REQUIRE(loaded && !loaded->program->lowering_context());
    source.reset();code.reset();context.reset();VJ_TEST_REQUIRE(weak.expired());
    run=ComponentProductSession::create(loaded->component,64,65536,error);VJ_TEST_REQUIRE(run);
    result=run->execute(error);VJ_TEST_REQUIRE(result && result->scalar(error)->bits==42 && run->close(error));run.reset();result.reset();
    auto image=ComponentBaselineCode::emit_image(loaded->component,error);VJ_TEST_REQUIRE(image);
    auto aot=CheckedProgramArtifact::encode(*loaded->component,"initializerConstruction.vj",producer,{},error,true,&*image);
    VJ_TEST_REQUIRE(aot);
    auto restored=CheckedProgramArtifact::decode(*aot,producer,{},error);VJ_TEST_REQUIRE(restored && restored->aot_package && restored->native_image);
    run=ComponentProductSession::create(restored->component,64,65536,error,{},stdout,{},nullptr,nullptr,true,restored->native_image);
    VJ_TEST_REQUIRE(run);result=run->execute(error);
    VJ_TEST_REQUIRE(result && result->scalar(error)->bits==42 && run->close(error));
    std::cout << "initializer construction: five declaration views, two generic global lambdas, order/once result42, source lifetime, program/AOT and sampled allocation recovery passed\n";
}
static void generic_lazy_lambda_environment_prefix() {
    std::string error;
    auto compiler = vj::semantic::CheckedSourceOwner::check(
        "let marker: int = 0; "
        "func capture<T>(value: T) -> func() -> T { return () => value; } "
        "func main() -> int { let number = capture<int>(42); "
        "let word = capture<string>(\"captured\"); "
        "if word() != \"captured\" { return 0; } return number() + marker; }",
        std::filesystem::absolute("tests/genericLazyEnvironment.vj").string(), error);
    VJ_TEST_REQUIRE(compiler);
    const auto* entry = symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table, "main");
    VJ_TEST_REQUIRE(entry);
    auto lowered = CheckedSourceProgram::lower_admitted_graph(compiler->graph(), *entry, error);
    VJ_TEST_REQUIRE(lowered);
    lowered->attach_source_generation(compiler);
    auto source = std::move(*lowered).publish(error);
    VJ_TEST_REQUIRE(source);
    unsigned integer_captures = 0, string_captures = 0;
    const auto context = source->lowering_context();
    VJ_TEST_REQUIRE(context);
    for (const auto& lambda : context->lambdas) {
        VJ_TEST_REQUIRE(source->function_is_lazy(lambda.identity));
        const auto& body = source->owned_tables().functions_[lambda.identity];
        VJ_TEST_REQUIRE(body.descriptor.value_count == 0 && body.descriptor.local_count == 1 &&
            body.local_type_roots.size() == 1 && body.local_type_roots[0]);
        const auto storage = checked_type_storage(source->checked_types(), body.local_type_roots[0] - 1);
        integer_captures += storage == VJ_CPP_SCALAR_INT;
        string_captures += storage == VJ_CPP_SCALAR_STRING;
    }
    VJ_TEST_REQUIRE(integer_captures == 1 && string_captures == 1);
    const auto& tables = source->owned_tables();
    const auto lambda_slot = context->lambdas.front().identity;
    const auto rejects_prefix = [&](CheckedProgramTables malformed) {
        error.clear();
        VJ_TEST_REQUIRE(!CheckedSourceProgram::publish_tables(std::move(malformed), error) && !error.empty());
    };
    auto malformed = tables;
    malformed.functions_[lambda_slot].local_type_roots.clear();
    rejects_prefix(std::move(malformed));
    malformed = tables;
    malformed.functions_[lambda_slot].local_type_roots[0] = UINT32_MAX;
    rejects_prefix(std::move(malformed));
    std::uint32_t void_root = 0, string_root = 0;
    for (std::uint32_t node = 0; node < source->checked_types().nodes().size(); ++node) {
        const auto storage = checked_type_storage(source->checked_types(), node);
        if (storage == VJ_CPP_SCALAR_VOID) void_root = node + 1;
        if (storage == VJ_CPP_SCALAR_STRING) string_root = node + 1;
    }
    VJ_TEST_REQUIRE(void_root && string_root);
    malformed = tables;
    malformed.functions_[lambda_slot].local_type_roots[0] = void_root;
    rejects_prefix(std::move(malformed));
    bool parameter_conflict_checked = false;
    for (std::size_t function = 0; function < tables.functions_.size(); ++function) {
        const auto& body = tables.functions_[function];
        if (body.parameters.empty() || body.parameters[0].scalar_type != VJ_CPP_SCALAR_INT) continue;
        malformed = tables;
        malformed.functions_[function].local_type_roots[body.parameters[0].local_slot] = string_root;
        rejects_prefix(std::move(malformed));
        parameter_conflict_checked = true;
        break;
    }
    VJ_TEST_REQUIRE(parameter_conflict_checked);
    auto component = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(component && component->materialize_all_bodies_for_artifact(error));
    auto run = ComponentProductSession::create(component, 32, 4096, error);
    VJ_TEST_REQUIRE(run);
    auto result = run->execute(error);
    VJ_TEST_REQUIRE(result && result->scalar(error)->bits == 42 && run->close(error));
    std::cout << "generic lazy capture prefix: concrete int/string roots and result42 passed\n";
}

static void canonical_capture_is_independent_of_publication_order() {
    std::string error;
    const auto make = [&](bool reverse) {
        auto compiler = vj::semantic::CheckedSourceOwner::check(
            "let seed: int = 40; func first() -> string { return \"first-owned\"; } "
            "func second() -> string { return \"second-owned\"; } "
            "func main() -> string { mut value = seed; let next = (delta: int) => { "
            "value = value + delta; return value; }; if next(2) != 42 { return \"bad\"; } "
            "if first() != \"first-owned\" { return \"bad-first\"; } return second(); }",
            std::filesystem::absolute("tests/canonicalCaptureOrder.vj").string(), error);
        VJ_TEST_REQUIRE(compiler);
        const auto* entry = symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table, "main");
        VJ_TEST_REQUIRE(entry);
        auto lowered = CheckedSourceProgram::lower_admitted_graph(compiler->graph(), *entry, error);
        VJ_TEST_REQUIRE(lowered); lowered->attach_source_generation(compiler);
        auto source = std::move(*lowered).publish(error); VJ_TEST_REQUIRE(source);
        auto code = CheckedComponentProgram::freeze(source, 4096, error); VJ_TEST_REQUIRE(code);
        const auto count = static_cast<std::uint32_t>(source->functions().size());
        for (std::uint32_t i = 0; i < count; ++i) {
            const auto slot = reverse ? count - 1 - i : i;
            if (!source->function_is_lazy(slot)) continue;
            const auto published = code->materialize_deferred_body(slot, error);
            if (!published) std::cerr << "ordered publication: " << error << '\n';
            VJ_TEST_REQUIRE(published);
        }
        auto units = CheckedStorageUnitCapture::capture(*code, {}, error);
        if (!units) std::cerr << "ordered capture: " << error << '\n';
        VJ_TEST_REQUIRE(units && units->size() == 1);
        return *units;
    };
    // Both compiler generations and all caller-owned source graphs have ended.
    const auto forward = make(false), reverse = make(true);
    VJ_TEST_REQUIRE(forward[0]->same_generation(*reverse[0]));
    auto source = CheckedStorageUnit::link(forward, error); VJ_TEST_REQUIRE(source);
    auto code = CheckedComponentProgram::freeze(source, 4096, error); VJ_TEST_REQUIRE(code);
    auto run = ComponentProductSession::create(code, 32, 65536, error); VJ_TEST_REQUIRE(run);
    auto result = run->execute(error);
    VJ_TEST_REQUIRE(result && result->string(error) == "second-owned" && run->close(error));
    CheckedProgramTablesCodec::Limits tight;
    tight.functions = 1;
    VJ_TEST_REQUIRE(!CheckedStorageUnitCapture::capture(*code, tight, error) && !error.empty());
    std::cout << "canonical capture order: opposite publication, source lifetime, state/closure execution and narrowed limits passed\n";
}

static void nested_checked_source_reaches_compiler_owner() {
    std::string error;
    auto compiler=vj::semantic::CheckedSourceOwner::check(
        "let base: int = 40; struct Box { items: [int]; } enum Choice { Empty, Number(int) } "
        "func box() -> Box { return Box { items: values() }; } "
        "func choice() -> Choice { return Choice::Number(42); } "
        "func selected(value: Choice) -> int { match value { Choice::Number(n) => { return n; } _ => { return 0; } } return 0; } "
        "func values() -> [int] { return [1, 2]; } "
        "func payload() -> string { return \"nested-owned\"; } "
        "func main() -> string { let items = values(); if items[1] != 2 { return \"array-bad\"; } "
        " let record = box(); if record.items[1] != 2 { return \"record-bad\"; } "
        " if selected(choice()) != 42 { return \"variant-bad\"; } mut value = base; "
        " let next = (delta: int) => { value = value + delta; return value; }; "
        " if next(1) != 41 { return \"first-bad\"; } "
        " if next(1) != 42 { return \"second-bad\"; } return payload(); }",
        std::filesystem::absolute("tests/nestedStorage.vj").string(),error);
    if (!compiler) std::cerr << "nested checking: " << error << '\n';
    VJ_TEST_REQUIRE(compiler);
    const auto* entry=symbol_table_lookup(compiler->graph().nodes()[0].analyzer->symbol_table,"main");
    VJ_TEST_REQUIRE(entry);
    auto lowered=CheckedSourceProgram::lower_admitted_graph(compiler->graph(),*entry,error);
    if (!lowered) std::cerr << "nested lowering: " << error << '\n';
    VJ_TEST_REQUIRE(lowered);
    CheckedPackageId package{};package.digest[0]=231;
    std::vector<CheckedGlobalBinding> leaf_globals;
    for(std::size_t index=0;index<lowered->source_global_origins().size();++index)
        leaf_globals.push_back({{package,index},CheckedGlobalRole::Definition});
    VJ_TEST_REQUIRE(lowered->bind_semantic_global_identities(std::move(leaf_globals),error));
    lowered->attach_source_generation(compiler);
    auto leaf=std::move(*lowered).publish(error);
    VJ_TEST_REQUIRE(leaf && leaf->lowering_context());
    bool has_lazy=false;
    for (std::uint32_t slot=0;slot<leaf->functions().size();++slot) has_lazy=has_lazy || leaf->function_is_lazy(slot);
    VJ_TEST_REQUIRE(has_lazy);
    auto child_storage=fixture_storage(package,{},leaf);
    auto layout=child_storage.layout;
    const auto nest=[&](const CheckedSourceProgram::StorageSource& storage) {
        const CheckedProgramTablesLinker::StorageInput input{&storage.program->owned_tables(),storage.layout->body_order()};
        return CheckedSourceProgram::publish_linked_storage(std::span(&input,1),*storage.layout,error,nullptr,
            CheckedSourceProgram::PublicationTier::Baseline,
            std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
                std::vector<CheckedSourceProgram::StorageSource>{storage}));
    };
    auto child=nest(child_storage);VJ_TEST_REQUIRE(child);
    std::weak_ptr<const CheckedSourceProgram> old_child=child;
    const auto child_layout=child->linked_metadata();
    const CheckedProgramTablesLinker::StorageInput sole_input{&child->owned_tables(),child_layout->body_order()};
    auto sole_sources=std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
        std::vector<CheckedSourceProgram::StorageSource>{{{},std::move(child),child_layout}});
    auto parent=CheckedSourceProgram::publish_linked_storage(std::span(&sole_input,1),*child_layout,error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,std::move(sole_sources));
    if (!parent) std::cerr << "nested publication: " << error << '\n';
    VJ_TEST_REQUIRE(parent);
    VJ_TEST_REQUIRE(parent->storage_sources().size()==1 && parent->storage_sources()[0].program==leaf);
    VJ_TEST_REQUIRE(parent->storage_sources()[0].program->storage_sources().empty());
    compiler.reset();lowered.reset();leaf.reset();child.reset();child_storage={};layout.reset();
    VJ_TEST_REQUIRE(old_child.expired());
    auto component=CheckedComponentProgram::freeze(parent,4096,error);
    if (!component) std::cerr << "nested freeze: " << error << '\n';
    VJ_TEST_REQUIRE(component);
    auto session=ComponentProductSession::create(component,32,65536,error);
    VJ_TEST_REQUIRE(session);
    auto result=session->execute(error);
    if (!result) std::cerr << "nested execution: " << error << '\n';
    VJ_TEST_REQUIRE(result && result->string(error)=="nested-owned" && session->close(error));
    const auto make_prefix=[&](std::uint8_t identity) {
        auto graph=CheckedTypeGraph::admit_owned(
            {fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_FUNCTION,{0}),
             fixture::node(IR_TYPE_I1),fixture::node(IR_TYPE_ARRAY,{2})},{1,3},error);
        VJ_TEST_REQUIRE(graph);
        CheckedProgramTables tables; tables.checked_types_=*graph;
        tables.function_names_={"prefix"};tables.function_signatures_={*graph->identity(1)};
        tables.function_results_={*graph->identity(0)};tables.functions_.resize(1);
        auto& body=tables.functions_[0];body.descriptor.value_count=1;body.descriptor.result_type=VJ_CPP_SCALAR_INT;
        body.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
        body.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
        body.value_type_roots={*graph->identity(0)};
        tables.globals_.resize(1);tables.globals_[0].scalar_type=VJ_CPP_SCALAR_INT;
        tables.global_types_={*graph->identity(0)};
        CheckedPackageId id{};id.digest[0]=identity;
        tables.global_bindings_={{{id,0},CheckedGlobalRole::Definition}};
        tables.captures_={{.scalar_type=VJ_CPP_SCALAR_INT,.mode=VJ_CPP_CAPTURE_VALUE}};
        tables.capture_types_={*graph->identity(0)};
        VJ_TEST_REQUIRE(tables.literals_.append("prefix-literal",error));
        auto prefix=CheckedSourceProgram::publish_tables(std::move(tables),error);VJ_TEST_REQUIRE(prefix);
        return fixture_storage(id,{},prefix);
    };
    const auto with_prefix=[&](const CheckedSourceProgram::StorageSource& prefix,
                               const std::shared_ptr<const CheckedSourceProgram>& body) {
        auto metadata=std::make_shared<CheckedLinkedProgramMetadata>();
        for (const auto& id : prefix.layout->packages()) VJ_TEST_REQUIRE(metadata->add_package(id,error));
        for (const auto& id : body->linked_metadata()->packages()) VJ_TEST_REQUIRE(metadata->add_package(id,error));
        for (const auto& id : prefix.layout->body_order()) VJ_TEST_REQUIRE(metadata->add_body(id,error));
        for (const auto& id : body->linked_metadata()->body_order()) VJ_TEST_REQUIRE(metadata->add_body(id,error));
        metadata->set_primary_package(*prefix.layout->primary_package(),1);
        for (const auto& relocation : body->linked_metadata()->relocations())
            VJ_TEST_REQUIRE(metadata->add_relocation(relocation,error));
        auto sources=std::make_shared<const std::vector<CheckedSourceProgram::StorageSource>>(
            std::vector<CheckedSourceProgram::StorageSource>{prefix,{{},body,body->linked_metadata()}});
        return std::pair{std::move(metadata),std::move(sources)};
    };
    const auto link=[&](const auto& inputs) {
        return CheckedSourceProgram::publish_linked_storage(fixture_storage_inputs(*inputs.second),
            *inputs.first,error,nullptr,CheckedSourceProgram::PublicationTier::Baseline,inputs.second);
    };
    // Use the retained raw compiler leaf, which parent execution did not mutate.
    auto fresh=nest(parent->storage_sources()[0]);VJ_TEST_REQUIRE(fresh);
    bool fresh_lazy=false;
    for (std::uint32_t slot=0;slot<fresh->functions().size();++slot) fresh_lazy=fresh_lazy || fresh->function_is_lazy(slot);
    VJ_TEST_REQUIRE(fresh_lazy);
    auto middle_inputs=with_prefix(make_prefix(232),fresh);
    auto middle=link(middle_inputs);VJ_TEST_REQUIRE(middle);
    auto outer_inputs=with_prefix(make_prefix(233),middle);
    auto outer=link(outer_inputs);VJ_TEST_REQUIRE(outer && outer->storage_sources().size()==3);
    const auto leaf_slot=parent->entry_function()+2;
    const auto leaf_location=outer->locate_storage_function(leaf_slot);
    VJ_TEST_REQUIRE(leaf_location && leaf_location->local==parent->entry_function() &&
        leaf_location->bases.function==2 && leaf_location->bases.global_map &&
        leaf_location->bases.capture==2 && leaf_location->bases.literal==2);
    const auto& global_map=*leaf_location->bases.global_map;
    VJ_TEST_REQUIRE(global_map.size()==leaf_location->source->program->owned_tables().globals_.size());
    for(std::uint32_t i=0;i<global_map.size();++i) VJ_TEST_REQUIRE(global_map[i]==i+2);
    for (const auto& retained : outer->storage_sources()) VJ_TEST_REQUIRE(retained.program->storage_sources().empty());
    const auto& layouts=outer->layout_plan();
    VJ_TEST_REQUIRE(!layouts.canonical_node(0) && !layouts.canonical_node(static_cast<std::uint32_t>(layouts.descriptors().size()+1)));
    for (std::uint32_t node=0;node<layouts.identities().size();++node) {
        const auto layout=layouts.layout(node);if (!layout) continue;
        const auto canonical=layouts.canonical_node(*layout);
        VJ_TEST_REQUIRE(canonical && layouts.layout(*canonical)==layout);
    }
    const auto& leaf_graph=leaf_location->source->program->checked_types();
    const auto& map=(*outer->storage_type_remaps())[leaf_location->index];
    CheckedFunctionTables typed_probe;typed_probe.blocks.resize(1);
    typed_probe.blocks[0].terminator.result_type_index=*leaf_graph.identity(0);
    const auto original_root=typed_probe.blocks[0].terminator.result_type_index;
    VJ_TEST_REQUIRE(CheckedProgramTablesLinker::relocate_function_types(typed_probe,leaf_graph,outer->checked_types(),map,
        leaf_location->source->program->layout_plan(),outer->layout_plan(),error));
    VJ_TEST_REQUIRE(typed_probe.blocks[0].terminator.result_type_index==
        *outer->checked_types().identity(map[*leaf_graph.canonical_node(original_root)]));
    typed_probe.blocks.clear();typed_probe.instructions={{.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.local_slot=UINT32_MAX}};
    VJ_TEST_REQUIRE(!CheckedProgramTablesLinker::relocate_function_types(typed_probe,leaf_graph,outer->checked_types(),map,
        leaf_location->source->program->layout_plan(),outer->layout_plan(),error) && !error.empty());

    const auto execute_nested=[&](const std::shared_ptr<const CheckedSourceProgram>& source) {
        auto code=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(code);
        auto run=ComponentProductSession::create(code,32,65536,error);VJ_TEST_REQUIRE(run);
        auto prefix_result=run->execute(error);VJ_TEST_REQUIRE(prefix_result && prefix_result->scalar(error)->bits==7);
        auto nested=run->submit(leaf_slot,error);
        if (!nested) std::cerr << "offset nested execution: " << error << '\n';
        VJ_TEST_REQUIRE(nested && nested->string(error)=="nested-owned" && run->close(error));
        return code;
    };
    // A completed compiler job can outlive a failed/not-yet-started body publisher.
    // Reusing that job must not depend on executing its lowerer callback again.
    auto primed=outer->request_executable_body(outer->linked_metadata()->body_order()[leaf_slot],
        leaf_location->source->generation_digest,[&](const CheckedBodyRequest&) {
            return leaf_location->source->program->request_deferred_body_result(leaf_location->local,[&] {
                return leaf_location->source->program->lower_deferred_body_result(leaf_location->local,error);
            });
        });
    VJ_TEST_REQUIRE(primed.succeeded() && outer->function_is_lazy(leaf_slot));
    auto concurrent_component=CheckedComponentProgram::freeze(outer,4096,error);VJ_TEST_REQUIRE(concurrent_component);
    auto concurrent_session=ComponentProductSession::create(concurrent_component,32,65536,error);VJ_TEST_REQUIRE(concurrent_session);
    std::atomic<bool> begin_linked_capture{false};
    std::optional<std::vector<CheckedStorageUnit::Owner>> concurrent_capture;
    std::string linked_capture_error;
    std::thread linked_capture([&]{
        while(!begin_linked_capture.load(std::memory_order_acquire))std::this_thread::yield();
        auto captured=CheckedStorageUnitCapture::capture(*concurrent_component,{},linked_capture_error,true);
        if(captured)concurrent_capture.emplace(captured->begin(),captured->end());
    });
    begin_linked_capture.store(true,std::memory_order_release);
    auto concurrent_entry=concurrent_session->execute(error);
    auto concurrent_leaf=concurrent_session->submit(leaf_slot,error);
    linked_capture.join();
    VJ_TEST_REQUIRE(concurrent_entry);
    const auto concurrent_scalar=concurrent_entry->scalar(error);
    VJ_TEST_REQUIRE(concurrent_scalar && concurrent_scalar->bits==7);
    VJ_TEST_REQUIRE(concurrent_leaf && concurrent_leaf->string(error)=="nested-owned" && concurrent_session->close(error));
    if(!concurrent_capture)std::cerr<<"concurrent linked capture: "<<linked_capture_error<<'\n';
    VJ_TEST_REQUIRE(concurrent_capture && concurrent_capture->size()==3);
    auto outer_component=execute_nested(outer);
    const auto private_before=leaf_location->source->program->published_private_body_result(leaf_location->local);
    VJ_TEST_REQUIRE(private_before && private_before->succeeded());
    auto captured=CheckedStorageUnitCapture::capture(*outer_component,{},error);
    if (!captured) std::cerr << "canonical nested capture: " << error << '\n';
    VJ_TEST_REQUIRE(captured && captured->size()==3);
    std::size_t aggregate_wire=0,max_unit_wire=0;
    for(const auto& unit:*captured){
        const auto wire=CheckedStorageUnitCodec::encode(*unit,{},error);VJ_TEST_REQUIRE(wire);
        aggregate_wire+=wire->size();max_unit_wire=std::max(max_unit_wire,wire->size());
    }
    VJ_TEST_REQUIRE(aggregate_wire>max_unit_wire);
    auto exact_budget=CheckedStorageUnitCapture::capture(*outer_component,{},error,true,{},aggregate_wire);
    VJ_TEST_REQUIRE(exact_budget && exact_budget->size()==captured->size());
    VJ_TEST_REQUIRE(!CheckedStorageUnitCapture::capture(*outer_component,{},error,true,{},aggregate_wire-1));
    VJ_TEST_REQUIRE(error=="canonical unit capture exceeds aggregate wire budget" ||
        error=="complete storage unit wire exceeds limits" ||
        error=="complete storage unit exports exceed byte limits" ||
        error=="checked program tables exceed encoding limits" ||
        error=="checked type section exceeds encoding limits");
    auto parent_component=CheckedComponentProgram::freeze(parent,4096,error);VJ_TEST_REQUIRE(parent_component);
    auto parent_units=CheckedStorageUnitCapture::capture(*parent_component,{},error);
    VJ_TEST_REQUIRE(parent_units && parent_units->size()==1 &&
        (*parent_units)[0]->same_generation(*(*captured)[2]));
    const auto private_after=leaf_location->source->program->published_private_body_result(leaf_location->local);
    VJ_TEST_REQUIRE(private_after && private_after->body==private_before->body);
    const auto linked_origin=outer->published_materialization(leaf_slot).origin;
    VJ_TEST_REQUIRE(linked_origin && linked_origin->matches(*private_after));
    auto linked_derivation=CheckedOptimizedGeneration::prepare_derived_candidate(outer_component,4096,error);
    if(!linked_derivation)std::cerr<<"linked candidate provenance: "<<error<<'\n';
    VJ_TEST_REQUIRE(linked_derivation);
    auto linked_map=CheckedOptimizedGeneration::prepare_closure_map(outer_component,linked_derivation->program(),error);
    if(!linked_map)std::cerr<<"linked candidate map: "<<error<<'\n';
    VJ_TEST_REQUIRE(linked_map && linked_derivation->matches(*linked_map));
    unsigned duplicate_lowering=0;
    auto reused_private=leaf_location->source->program->request_deferred_body_result(leaf_location->local,[&] {
        ++duplicate_lowering; return CheckedExecutableBodyJobRegistry::Result{nullptr,"unexpected duplicate lowerer",false,{}};
    });
    VJ_TEST_REQUIRE(reused_private.body==private_before->body && duplicate_lowering==0);
    auto captured_program=CheckedStorageUnit::link(*captured,error);
    if (!captured_program) std::cerr << "canonical nested relink: " << error << '\n';
    VJ_TEST_REQUIRE(captured_program && !captured_program->lowering_context() &&
        captured_program->storage_sources().empty() && captured_program->storage_unit_catalog()->size()==3);
    (void)execute_nested(captured_program);
    for(const auto& unit:*captured) {
        auto wire=CheckedStorageUnitCodec::encode(*unit,{},error);VJ_TEST_REQUIRE(wire);
        auto restored_unit=CheckedStorageUnitCodec::decode(*wire,{},error);
        VJ_TEST_REQUIRE(restored_unit && restored_unit->same_generation(*unit));
    }
    std::cout << "canonical unit capture: three real source owners, stable placement-independent leaf, "
                 "private job reuse, full-unit transport and source-free nested execution passed\n";
    (void)execute_nested(outer);
    auto optimized=outer->republish_optimized(error);
    if (!optimized) std::cerr << "nested optimized publication: " << error << '\n';
    VJ_TEST_REQUIRE(optimized);
    (void)execute_nested(optimized);
    CheckedProgramArtifact::Digest producer{};producer[0]=71;
    auto bytes=CheckedProgramArtifact::encode(*outer_component,"tests/nestedStorage.vj",producer,{},error);
    VJ_TEST_REQUIRE(bytes);
    auto restored=CheckedProgramArtifact::decode(*bytes,producer,{},error);VJ_TEST_REQUIRE(restored);
    VJ_TEST_REQUIRE(restored->program->storage_sources().empty());
    (void)execute_nested(restored->program);
    auto artifact_component=CheckedComponentProgram::freeze(restored->program,4096,error);VJ_TEST_REQUIRE(artifact_component);
    auto artifact_derivation=CheckedOptimizedGeneration::prepare_derived_candidate(artifact_component,4096,error);
    if(!artifact_derivation)std::cerr<<"artifact candidate provenance: "<<error<<'\n';
    VJ_TEST_REQUIRE(artifact_derivation);
    auto artifact_map=CheckedOptimizedGeneration::prepare_closure_map(artifact_component,artifact_derivation->program(),error);
    if(!artifact_map)std::cerr<<"artifact candidate map: "<<error<<'\n';
    VJ_TEST_REQUIRE(artifact_map && artifact_derivation->matches(*artifact_map));
    unsigned allocation_failures=0;bool allocation_completed=false;
    const auto original_rows=middle->linked_metadata()->body_order();
    auto storage_inputs=fixture_storage_inputs(*outer_inputs.second);
    for (int budget=0;budget<2048;++budget) {
        std::shared_ptr<const CheckedSourceProgram> candidate;
        bool oom=false;fail_after=budget;
        try { candidate=CheckedSourceProgram::publish_linked_storage(storage_inputs,*outer_inputs.first,error,nullptr,
            CheckedSourceProgram::PublicationTier::Baseline,outer_inputs.second); }
        catch (const std::bad_alloc&) { oom=true; }
        const bool injected=fail_after<0;fail_after=-1;
        VJ_TEST_REQUIRE(middle->linked_metadata()->body_order()==original_rows);
        if (!candidate) {
            VJ_TEST_REQUIRE(injected && (oom || !error.empty()));
            ++allocation_failures;continue;
        }
        if (!candidate) std::cerr << "nested allocation retry: " << error << '\n';
        VJ_TEST_REQUIRE(candidate && candidate->storage_sources().size()==3);
        allocation_completed=true;break;
    }
    VJ_TEST_REQUIRE(allocation_completed && allocation_failures>10);
    // A link races real child materialization, which appends canonical pools.
    for (unsigned round=0;round<8;++round) {
        auto racing_child=link(middle_inputs);VJ_TEST_REQUIRE(racing_child);
        bool racing_lazy=false;
        for (std::uint32_t slot=0;slot<racing_child->functions().size();++slot)
            racing_lazy=racing_lazy || racing_child->function_is_lazy(slot);
        VJ_TEST_REQUIRE(racing_lazy);
        const auto prior_literals=racing_child->literal_count(),prior_captures=racing_child->capture_count();
        auto racing_component=CheckedComponentProgram::freeze(racing_child,4096,error);VJ_TEST_REQUIRE(racing_component);
        auto racing_inputs=with_prefix(make_prefix(234),racing_child);
        const auto racing_tables=fixture_storage_inputs(*racing_inputs.second);
        std::promise<void> start;const auto ready=start.get_future().share();
        auto writer=std::async(std::launch::async,[&] {
            ready.wait();std::string diagnostic;
            return racing_component->materialize_all_bodies_for_artifact(diagnostic);
        });
        std::string reader_diagnostic;
        auto reader=std::async(std::launch::async,[&] {
            ready.wait();
            return CheckedSourceProgram::publish_linked_storage(racing_tables,*racing_inputs.first,reader_diagnostic,nullptr,
                CheckedSourceProgram::PublicationTier::Baseline,racing_inputs.second);
        });
        start.set_value();VJ_TEST_REQUIRE(writer.get());
        VJ_TEST_REQUIRE(racing_child->literal_count()>prior_literals && racing_child->capture_count()>prior_captures);
        auto raced=reader.get();
        if (!raced) std::cerr << "nested publication round " << round << ": " << reader_diagnostic << '\n';
        VJ_TEST_REQUIRE(raced);(void)execute_nested(raced);
    }
    std::cout << "nested checked source: globals, shared captures, nonzero bases, source reuse, optimized/artifact execution; "
              << allocation_failures << " allocation failures and eight publication races passed\n";
}
static void synchronous_root_cancellation_releases_its_actual_owner() {
    std::string error;
    auto runtime=ComponentJobRuntime::create(fixture::program("null"),8,4096,error);
    VJ_TEST_REQUIRE(runtime);
    ComponentJobScheduler scheduler(runtime->program(),runtime->references(),runtime->roots(),runtime->tasks(),1,4096,128,
        runtime->environments(),runtime->roots(),runtime->module(),&runtime->host(),runtime->cost_profile());
    const std::array<std::span<const std::uint64_t>,0> arguments{};
    for(bool running : {false,true}) {
        auto submitted=scheduler.submit_synchronous_root(0,arguments,error,runtime->tiers(),runtime->operations());
        VJ_TEST_REQUIRE(submitted && submitted->synchronous_result);
        if(running)VJ_TEST_REQUIRE(scheduler.pop(error));
        fail_after=0;
        const bool cancelled=scheduler.cancel(submitted->id,error);
        fail_after=-1;
        VJ_TEST_REQUIRE(cancelled && error.empty() && submitted->synchronous_result->empty());
        VJ_TEST_REQUIRE(!scheduler.cancel(submitted->id,error));
        VJ_TEST_REQUIRE(!scheduler.pop(error));
    }
}

static void execution_scope_cancels_attached_async_roots_only() {
    std::string error;
    auto program=rooted_array_allocation_program(true);
    auto runtime=ComponentJobRuntime::create(program,32,8192,error);VJ_TEST_REQUIRE(runtime);
    auto payload=runtime->heap()->make_string(*program->shapes()->graph().identity(0),"shared",error);VJ_TEST_REQUIRE(payload);
    const std::array<std::uint64_t,1> input{payload->payload};
    const std::array<std::span<const std::uint64_t>,1> arguments{input};
    auto& scheduler=runtime->scheduler();auto& tasks=*runtime->tasks();
    for(unsigned reuse=0;reuse<4;++reuse) {
        const auto group=tasks.execution_scope(error);VJ_TEST_REQUIRE(group);
        std::optional<ComponentJobScheduler::RootSubmission> first,second;
        {
            ComponentTaskStore::ScopeLease active(tasks,group);
            first=scheduler.submit_root(1,arguments,error,runtime->tiers(),runtime->operations());
            second=scheduler.submit_root(1,arguments,error,runtime->tiers(),runtime->operations());
            VJ_TEST_REQUIRE(first && second);
        }
        auto independent=scheduler.submit_root(1,arguments,error,runtime->tiers(),runtime->operations());VJ_TEST_REQUIRE(independent);
        fail_after=0;
        const bool cancelled=scheduler.cancel(second->id,error);
        fail_after=-1;
        VJ_TEST_REQUIRE(cancelled && error.empty());
        VJ_TEST_REQUIRE(tasks.state(first->task,error)==ComponentTaskStore::State::Cancelled);
        VJ_TEST_REQUIRE(tasks.state(second->task,error)==ComponentTaskStore::State::Cancelled);
        VJ_TEST_REQUIRE(tasks.state(independent->task,error)==ComponentTaskStore::State::Pending);
        VJ_TEST_REQUIRE(!scheduler.cancel(first->id,error));
        auto remaining=scheduler.pop(error);VJ_TEST_REQUIRE(remaining && *remaining==independent->id);
        VJ_TEST_REQUIRE(scheduler.cancel(*remaining,error) && !scheduler.pop(error));
    }
    std::cout << "execution scopes: attached async group cancellation, independent root survival and slot reuse passed\n";
}

static void execution_scope_suppresses_late_native_publication() {
    std::string error;
    auto runtime=ComponentJobRuntime::create(vj::engine::cpp::test::component_http_program(),128,8192,error);
    VJ_TEST_REQUIRE(runtime);
    const auto shapes=runtime->program()->shapes();
    auto& tasks=*runtime->tasks();
    std::uint32_t task_word=0,void_word=0;
    const auto& graph=shapes->graph();
    for(std::uint32_t i=0;i<graph.nodes().size();++i) {
        const auto& node=graph.nodes()[i];
        if(node.kind==IR_TYPE_TASK && graph.nodes()[node.children[0]].kind==IR_TYPE_VOID) {
            task_word=*graph.identity(i);void_word=*graph.identity(node.children[0]);break;
        }
    }
    VJ_TEST_REQUIRE(task_word && void_word);
    auto borrowed=tasks.pending(task_word,error);VJ_TEST_REQUIRE(borrowed);
    const auto scope=tasks.execution_scope(error);VJ_TEST_REQUIRE(scope);
    std::optional<ComponentTaskStore::Publication> owned;
    try {
        ComponentTaskStore::ScopeLease active(tasks,scope);
        VJ_TEST_REQUIRE(tasks.execution_scope(error)==scope);
        owned=tasks.pending(task_word,error);VJ_TEST_REQUIRE(owned);
        ComponentReadyQueue ready;auto token=ready.token(error);
        VJ_TEST_REQUIRE(tasks.watch(borrowed->task,token,error));
        throw 42;
    } catch(int value) {VJ_TEST_REQUIRE(value==42);}
    const auto independent=tasks.execution_scope(error);VJ_TEST_REQUIRE(independent && independent!=scope);
    fail_after=0;
    const bool cancelled=tasks.cancel_execution(scope,error);
    fail_after=-1;
    VJ_TEST_REQUIRE(cancelled && tasks.cancellation_requested(owned->task,error)==true);
    VJ_TEST_REQUIRE(tasks.cancellation_requested(borrowed->task,error)==false);
    auto void_value=ValueConstruction::create(shapes,runtime->roots(),void_word,error);VJ_TEST_REQUIRE(void_value);
    VJ_TEST_REQUIRE(owned->resolver->fulfill(*void_value,error));
    VJ_TEST_REQUIRE(tasks.state(owned->task,error)==ComponentTaskStore::State::Cancelled);
    void_value=ValueConstruction::create(shapes,runtime->roots(),void_word,error);VJ_TEST_REQUIRE(void_value);
    VJ_TEST_REQUIRE(borrowed->resolver->fulfill(*void_value,error));
    VJ_TEST_REQUIRE(tasks.state(borrowed->task,error)==ComponentTaskStore::State::Fulfilled);
    auto foreign=ComponentTaskStore::create(shapes,8,error);VJ_TEST_REQUIRE(foreign);
    VJ_TEST_REQUIRE(!foreign->cancel_execution(independent,error) && !independent->requested());
    {
        ComponentTaskStore::ScopeLease active(tasks,independent);
        VJ_TEST_REQUIRE(tasks.cancel_execution(independent,error));
        VJ_TEST_REQUIRE(!tasks.pending(task_word,error));
    }
    struct Lease {
        unsigned& released;
        const std::thread::id owner=std::this_thread::get_id();
        explicit Lease(unsigned& count):released(count){}
        ~Lease(){VJ_TEST_REQUIRE(owner==std::this_thread::get_id());++released;}
    };
    using Operations=ComponentNativeOperations<std::uint64_t,Lease>;
    unsigned released=0;
    auto operations=Operations::create(shapes,runtime->references(),runtime->roots(),runtime->tasks(),4,error);
    VJ_TEST_REQUIRE(operations);
    const auto late_scope=tasks.execution_scope(error);VJ_TEST_REQUIRE(late_scope);
    std::optional<Operations::Publication> late;
    {
        ComponentTaskStore::ScopeLease active(tasks,late_scope);
        late=operations->issue(task_word,{},0,std::make_shared<Lease>(released),error);VJ_TEST_REQUIRE(late);
    }
    auto sibling=operations->issue(task_word,{},0,std::make_shared<Lease>(released),error);VJ_TEST_REQUIRE(sibling);
    VJ_TEST_REQUIRE(late->ticket.post(42) && sibling->ticket.post(99));
    unsigned built=0;
    auto builder=[&](const std::uint64_t& payload,auto*,auto*,auto completion,auto& detail) {
        ++built;
        if(payload==42)VJ_TEST_REQUIRE(tasks.cancel_execution(late_scope,detail));
        return ValueConstruction::create(shapes,runtime->roots(),completion,detail);
    };
    VJ_TEST_REQUIRE(operations->drain(builder,error)==2);
    VJ_TEST_REQUIRE(built==2 && released==2 && operations->quiescent(error)==true);
    VJ_TEST_REQUIRE(tasks.state(late->task,error)==ComponentTaskStore::State::Cancelled);
    VJ_TEST_REQUIRE(tasks.state(sibling->task,error)==ComponentTaskStore::State::Fulfilled);
    const auto pending_scope=tasks.execution_scope(error);VJ_TEST_REQUIRE(pending_scope);
    std::optional<Operations::Publication> pending;
    {
        ComponentTaskStore::ScopeLease active(tasks,pending_scope);
        pending=operations->issue(task_word,{},0,std::make_shared<Lease>(released),error);VJ_TEST_REQUIRE(pending);
    }
    VJ_TEST_REQUIRE(tasks.cancel_execution(pending_scope,error));
    VJ_TEST_REQUIRE(operations->drain(builder,error)==0);
    VJ_TEST_REQUIRE(released==2 && tasks.state(pending->task,error)==ComponentTaskStore::State::Pending);
    VJ_TEST_REQUIRE(pending->ticket.cancellation_requested()==true && pending->ticket.acknowledge_cancel());
    VJ_TEST_REQUIRE(operations->drain(builder,error)==1);
    VJ_TEST_REQUIRE(released==3 && built==2 && operations->quiescent(error)==true);
    VJ_TEST_REQUIRE(tasks.state(pending->task,error)==ComponentTaskStore::State::Cancelled);
    auto timers=ComponentTimerService::create(shapes,runtime->references(),runtime->roots(),runtime->tasks(),task_word,2,error);
    VJ_TEST_REQUIRE(timers);
    auto timer_admission=timers->admission_available(error);
    VJ_TEST_REQUIRE(timer_admission && *timer_admission);
    const auto timer_scope=tasks.execution_scope(error);VJ_TEST_REQUIRE(timer_scope);
    auto delayed=ValueConstruction::create(shapes,runtime->roots(),task_word,error);
    auto immediate=ValueConstruction::create(shapes,runtime->roots(),task_word,error);
    VJ_TEST_REQUIRE(delayed && immediate);
    {
        ComponentTaskStore::ScopeLease active(tasks,timer_scope);
        VJ_TEST_REQUIRE(timers->publish(3600000,*delayed,error));
    }
    VJ_TEST_REQUIRE(timers->publish(0,*immediate,error));
    timer_admission=timers->admission_available(error);
    VJ_TEST_REQUIRE(timer_admission && !*timer_admission);
    VjValue delayed_task{},immediate_task{};
    VJ_TEST_REQUIRE(delayed->borrow([&](auto words,auto&){delayed_task={VJ_VALUE_TASK_HANDLE,tasks.arena_id(),words[0]};return true;},error));
    VJ_TEST_REQUIRE(immediate->borrow([&](auto words,auto&){immediate_task={VJ_VALUE_TASK_HANDLE,tasks.arena_id(),words[0]};return true;},error));
    VJ_TEST_REQUIRE(tasks.cancel_execution(timer_scope,error) && timers->drain(error));
    VJ_TEST_REQUIRE(tasks.state(delayed_task,error)==ComponentTaskStore::State::Cancelled);
    VJ_TEST_REQUIRE(tasks.state(immediate_task,error)==ComponentTaskStore::State::Fulfilled);
    VJ_TEST_REQUIRE(!timers->pending());
    timer_admission=timers->admission_available(error);
    VJ_TEST_REQUIRE(timer_admission && *timer_admission && timers->close(error));
    timer_admission=timers->admission_available(error);
    VJ_TEST_REQUIRE(timer_admission && !*timer_admission);
    std::cout << "execution scopes: provenance, exception restoration, owner rejection, late publication, acknowledged retirement and timer isolation passed\n";
}

#if defined(VJ_PRODUCER_FAST_SHA256)
static void producer_sha256_concurrent_first_use() {
    static constexpr std::array<unsigned char, 32> expected = {
        0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,
        0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
    std::atomic<bool> start{false};
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    for (int index = 0; index < 16; ++index) {
        threads.emplace_back([&] {
            while (!start.load(std::memory_order_acquire)) std::this_thread::yield();
            for (int iteration = 0; iteration < 100; ++iteration) {
                ProducerImageSha256 sha;
                CheckedProgramArtifact::Digest digest{};
                if (!sha.update("a", 1) || !sha.update("bc", 2) ||
                    !sha.finish(digest) || digest != expected)
                    failures.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    start.store(true, std::memory_order_release);
    for (auto& thread : threads) thread.join();
    VJ_TEST_REQUIRE(failures.load() == 0);
}
#endif

int main(int argc,char** argv){
#if defined(VJ_PRODUCER_FAST_SHA256)
    producer_sha256_concurrent_first_use();
#endif
    if(argc==2 && std::string_view(argv[1])=="early-baseline-retirement"){
        early_baseline_retirement_drains_inflight_publication();
        return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="early-baseline-initializer"){
        initializer_failure_faults_product_before_entry();
        initializer_diagnostic_allocation_failure_cannot_retry();
        accepted_activation_allocation_failure_cannot_retry();
        return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="jit-partial-cancellation"){
        jit_partial_job_can_be_cancelled();
        return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="http-generation-handoff"){
        http_generation_handoff();
        return 0;
    }
    early_baseline_retirement_drains_inflight_publication();
    jit_partial_job_can_be_cancelled();
    candidate_generation_clone_accounts_tables_and_cleanup_rows();
    authenticated_reference_leaf_batches_preserve_validation();crypto_uuid_entropy_cache_tests();native_budget_has_one_outermost_owner();rooted_globals_keep_package_roots_and_committed_stores();indirect_host_selection_boundary_is_scoped();rooted_invocations_keep_managed_results_and_capture_roots();rooted_native_host_declines_keep_one_effect_owner();rooted_native_kernels_share_checked_publication();checked_progress_reenters_native_without_trace();rooted_managed_local_copies_share_checked_roots();canonical_package_references_use_checked_declarations();checked_body_catalogues_share_references_and_resource_limits();checked_body_images_are_bounded_and_source_free();checked_source_bodies_capture_without_syntax_payloads();vj::engine::cpp::test::require_host_linker_identity();generic_signature_parameters_survive_semantic_transport();checked_call_instances_ignore_ast_payloads();checked_callable_entries_ignore_declaration_payloads();sealed_declaration_construction_precedes_lowering();module_generations_follow_outgoing_checked_dependencies();checked_exports_define_public_execution_roots();module_initialization_graph_preserves_consumer_reachability();module_ownership_survives_transport_and_rejects_mixed_generations();storage_module_graph_selects_initializers_with_real_unit_authority();native_call_helper_shares_exact_remaining_budget();native_call_partial_cursor_conserves_scheduler_quantum();checked_entry_admits_safe_native_callee();native_borrowed_reference_parameter_survives_call();borrowed_parameter_candidate_rejects_local_mutation();checked_entry_keeps_managed_fallback_when_native_admission_runs_out_of_memory();ordinary_runtime_ignores_retired_tier_selector();pump_returns_scheduler_yield_to_its_host();generated_lowering_types_survive_source_publication();initializer_failure_faults_product_before_entry();initializer_diagnostic_allocation_failure_cannot_retry();accepted_activation_allocation_failure_cannot_retry();coalesced_publication_preserves_terminal_kind();cold_aot_uses_packaged_code_without_hot_feedback();native_baseline_lazy_entry_publication_is_thread_safe();source_feedback_publishes_optimized_catalog_through_sync_jit();source_feedback_publishes_optimized_catalog_through_async_jit();jit_version_capacity_keeps_last_published_code();stale_background_jit_retries_for_replacement_plan();execution_scope_cancels_attached_async_roots_only();defer_cleanup_topology_is_authenticated();
    execution_scope_suppresses_late_native_publication();
    synchronous_root_cancellation_releases_its_actual_owner();
    ordered_body_publication_is_transactional();
    single_package_permuted_slots_keep_signatures();
    interleaved_logical_function_layout_is_preserved();
    lazy_lambda_publishes_its_environment_prefix();
    authenticated_external_nominals_normalize_before_construction();
    packed_dependencies_retain_nominal_only_owners();
    packed_dependency_wire_rejects_malformed_tables();
    full_semantic_pack_rejection_preserves_loader_storage();
    full_semantic_pack_reloads_preserve_canonical_generations();
    concrete_function_construction_is_order_independent();
    declaration_owned_initializers_keep_generic_closures();
    generic_lazy_lambda_environment_prefix();
    canonical_capture_is_independent_of_publication_order();
    nested_checked_source_reaches_compiler_owner();
    artifact_acquisition_keeps_admitted_provider_identity();
    external_instances_require_registered_use_aliases();
    instance_type_snapshot_preserves_concrete_outputs();
    canonical_nominal_parameter_variables_are_distinct();
    canonical_type_optional_edges_are_checked();
    canonical_cfg_topology_preserves_structural_and_dominance_contracts();
    eager_registry_snapshots_survive_retry_and_retire_sources();
    optional_array_layouts_relocate_with_their_type_owner();
    construction_units_lower_private_domains_before_linking();complete_storage_units_share_data_and_reject_conflicts();
    artifact_requires_complete_owner_section_prefix();
    artifact_checks_optimized_unit_derivation();
    artifact_authenticates_export_definitions();
    artifact_primary_and_shared_data_come_from_construction();
    generation_readers_share_publication_boundary();
    function_values_link_beyond_two_packages();
    compact_storage_extraction_is_transactional();
    canonical_type_identity_uses_its_existing_owner();
    trace_local_shapes_follow_admitted_frame();
    trace_single_safe_operation_is_admitted();x86_baseline_admits_checked_string_kernels();
    unicode_trim_ascii_fast_path_preserves_unicode_semantics();
    x86_baseline_admits_checked_global_load();
    native_trace_small_quantum_recovers_through_checked_loop();
    native_code_capacity_status_is_typed();tier_attribution_records_actual_entry_and_committed_trace();published_native_execution_does_not_wait_for_other_compilation();tier_admission_does_not_wait_for_compilation();tier_destruction_drains_retired_compilation();baseline_submission_allocation_failure_is_retryable();tier_destruction_drains_retrying_baseline();pending_baseline_does_not_consume_hot_tier_attempt();background_tier_allocation_failure_is_retryable();lazy_plan_allocation_failure_is_retryable();catalog_and_native_emitter_allocation_failure_is_retryable();retired_aot_preparation_cannot_publish();conversion_body_admission_rejects_unknown_opcode();reference_phi_swaps_survive_quiescent_collection();precise_reference_roots_reclaim_predecessor_arrays();rooted_native_allocations_keep_capacity_fallback();rooted_host_reference_results_survive_collection();indirect_host_catalogue_proof_requires_separate_callable_admission(false,false);indirect_host_catalogue_proof_requires_separate_callable_admission(true,false);indirect_host_catalogue_proof_requires_separate_callable_admission(false,true);indirect_host_catalogue_proof_requires_separate_callable_admission(true,true);candidate_scheduler_publication_keeps_existing_roots();host_effect_keeps_pinned_plan_after_invalidation();borrowed_host_boundary_uses_one_owned_effect();borrowed_host_decline_failure_and_exception_keep_one_owner();borrowed_host_managed_result_survives_quiescent_collection();native_call_plans_are_lazy_and_generation_owned();shared_environment_file_parser_keeps_literal_values();native_host_handoff_progresses_with_one_step_quantum();native_scalar_handoff_preserves_global_commits();native_aarch64_float_arithmetic_preserves_checked_result();inline_child_literal_collection_returns_to_ready_queue();
    runtime_literals_share_program_identity_and_remain_rooted();
    expression_registration_preserves_preorder_without_publishing();
    numeric_leaf_inlining_preserves_conversion_operands();
    native_instruction_image_tags_preserve_conversions();
    numeric_conversion_admission_keeps_operand_checks();
    semantic_fact_storage_is_body_owned();
    expression_structure_index_is_authenticated();
    std::string error;auto code=counter_program();
    invalid_native_image_falls_back_to_checked_owner();
    site_table_allocation_preserves_visible_state();
    component_body_activation_is_transactional();
    linked_function_binding_is_atomic();
    relocation_metadata_has_one_atomic_publication();
    linked_runtime_retains_one_metadata_owner();
    export_catalog_publication_is_atomic();
    primary_package_selection_requires_authenticated_identity();
    provisional_shared_locals_do_not_poison_complete_body();
    shared_local_owner_has_strong_output_and_distinct_directions();
    deferred_lowering_allocation_failure_is_retryable();deferred_job_admission_and_diagnostic_failures_recover();
    deferred_lowering_concurrent_recovery();
    deferred_registry_uses_canonical_resources();generation_leases_linearize_with_publication();inflight_generation_invalidation();
    source_body_publication_is_transactional();reject_orphan_deferred_body();
    http_content_coding_rejects_before_admission();
    http_bodyless_response_reuses_connection();
    http_generation_handoff();
    // The five historical mechanisms are one coordinated owner now.  Prove
    // their lifecycle on the same immutable checked program before exercising
    // the product session: interpreter availability, eager package code,
    // feedback promotion, asynchronous JIT publication, and a guarded trace
    // plan must not create separate program or value owners.
    auto eager_code=ComponentBaselineCode::compile(code,error,nullptr,nullptr,true);
    VJ_TEST_REQUIRE(eager_code && eager_code->program().get()==code.get());
    auto tiers=ComponentExecutionTiers::create(code,eager_code,error,nullptr,nullptr,true);
    VJ_TEST_REQUIRE(tiers && tiers->program().get()==code.get());
    VJ_TEST_REQUIRE(tiers->has(ComponentExecutionTiers::Kind::TypedSlotInterpreter));
    VJ_TEST_REQUIRE(tiers->has(ComponentExecutionTiers::Kind::NativeBaseline));
    VJ_TEST_REQUIRE(tiers->has(ComponentExecutionTiers::Kind::AotPackage));
    VJ_TEST_REQUIRE(tiers->aot_package());
    // An authenticated AOT package publishes its immutable native image as
    // the optimized tier immediately.  This is the same checked-program
    // owner as the typed-slot and baseline tiers, so a pre-promotion absence
    // assertion would contradict the coordinated tier contract.
    VJ_TEST_REQUIRE(tiers->has(ComponentExecutionTiers::Kind::NativeOptimized));
    std::string tier_error;
    VJ_TEST_REQUIRE(!tiers->prepare_trace(3, tier_error));
    VJ_TEST_REQUIRE(!tier_error.empty());
    tier_error.clear();
    auto ordinary_tiers = ComponentExecutionTiers::create(code, eager_code, tier_error);
    VJ_TEST_REQUIRE(ordinary_tiers && tier_error.empty());
    tier_error.clear();
    VJ_TEST_REQUIRE(!ordinary_tiers->prepare_native_optimized(tier_error));
    VJ_TEST_REQUIRE(!tier_error.empty() && !ordinary_tiers->has(ComponentExecutionTiers::Kind::NativeOptimized));
    ordinary_tiers->enable_native_promotion();
    auto cold_catalog_tiers = ComponentExecutionTiers::create(code,eager_code,error);
    VJ_TEST_REQUIRE(cold_catalog_tiers && error.empty());
    cold_catalog_tiers->enable_native_promotion();
    VJ_TEST_REQUIRE(cold_catalog_tiers->promote_native_for_invocation(4,true));
    for(std::uint32_t index=0;index<ComponentExecutionTiers::native_promotion_threshold;++index)
        VJ_TEST_REQUIRE(!ordinary_tiers->promote_native_for_invocation(4));
    VJ_TEST_REQUIRE(ordinary_tiers->promote_native_for_invocation(4));
    tiers->enable_native_promotion();
    for(std::uint32_t index=0;index<=ComponentExecutionTiers::native_promotion_threshold;++index)
        VJ_TEST_REQUIRE(tiers->promote_native_for_invocation(4));
    // Feedback must continue past baseline promotion.  Otherwise the JIT and
    // trace thresholds can never be reached by a real execution stream.
    for(std::uint32_t index = ComponentExecutionTiers::native_promotion_threshold + 1;
        index < ComponentExecutionTiers::jit_promotion_threshold; ++index)
        VJ_TEST_REQUIRE(tiers->promote_native_for_invocation(4));
    VJ_TEST_REQUIRE(!tiers->jit_candidate(4));
    for(std::uint32_t index = ComponentExecutionTiers::jit_promotion_threshold;
        index < ComponentExecutionTiers::trace_promotion_threshold; ++index)
        VJ_TEST_REQUIRE(tiers->promote_native_for_invocation(4));
    // Saturation is part of the feedback contract: sustained work after the
    // trace threshold must not wrap the invocation count and lose optimized
    // eligibility.
    for (unsigned index = 0; index < 32; ++index)
        VJ_TEST_REQUIRE(tiers->promote_native_for_invocation(4));
    // The threshold must be observable through the same feedback state that
    // the frame uses; construction itself remains an explicit tier action in
    // this lifecycle fixture.
    VJ_TEST_REQUIRE(!tiers->jit_candidate(4));
    // Work feedback uses consumed budgets and bounded partial remainders;
    // repeated short turns cannot manufacture invocations or lose hot work.
    auto work_tiers=ComponentExecutionTiers::create(code,eager_code,error);
    VJ_TEST_REQUIRE(work_tiers);
    work_tiers->observe_execution(4,UINT64_MAX);
    work_tiers->enable_native_promotion();
    VJ_TEST_REQUIRE(!work_tiers->promote_native_for_invocation(4));
    const auto work_quantum=ComponentExecutionTiers::work_feedback_quantum;
    // Each short activation has already supplied its entry sample. Its work
    // still participates in a shared quantum, including across threads.
    auto partial_tiers=ComponentExecutionTiers::create(code,eager_code,error);
    VJ_TEST_REQUIRE(partial_tiers);
    partial_tiers->enable_native_promotion();
    VJ_TEST_REQUIRE(!partial_tiers->promote_native_for_invocation(4));
    for(unsigned index=0;index<16;++index)
        partial_tiers->observe_execution(4,work_quantum/2,true);
    VJ_TEST_REQUIRE(partial_tiers->native_for_progress(4));
    auto concurrent_tiers=ComponentExecutionTiers::create(code,eager_code,error);
    VJ_TEST_REQUIRE(concurrent_tiers);
    concurrent_tiers->enable_native_promotion();
    VJ_TEST_REQUIRE(!concurrent_tiers->promote_native_for_invocation(4));
    std::vector<std::thread> feedback_threads;
    for(unsigned index=0;index<4;++index)
        feedback_threads.emplace_back([&]{
            for(unsigned turn=0;turn<8;++turn)
                concurrent_tiers->observe_execution(4,work_quantum/4,true);
        });
    for(auto& thread:feedback_threads)thread.join();
    VJ_TEST_REQUIRE(concurrent_tiers->native_for_progress(4));
    work_tiers->observe_execution(4,7*work_quantum+work_quantum-1);
    VJ_TEST_REQUIRE(!work_tiers->native_for_progress(4));
    work_tiers->observe_execution(4,1);
    VJ_TEST_REQUIRE(work_tiers->native_for_progress(4));
    work_tiers->observe_execution(4,UINT64_MAX);
    VJ_TEST_REQUIRE(work_tiers->jit_candidate(4));
    work_tiers->retire();
    work_tiers->enable_native_promotion();
    work_tiers->observe_execution(4,UINT64_MAX);
    VJ_TEST_REQUIRE(!work_tiers->promotion_enabled() && !work_tiers->native_for_progress(4));
    // Retirement is final even when feedback admission starts concurrently.
    for(unsigned round=0;round<32;++round){
        auto racing_tiers=ComponentExecutionTiers::create(code,eager_code,error);
        VJ_TEST_REQUIRE(racing_tiers);
        std::promise<void> start;
        auto ready=start.get_future().share();
        std::thread enable([&]{ready.wait();racing_tiers->enable_native_promotion();});
        std::thread retire([&]{ready.wait();racing_tiers->retire();});
        start.set_value();
        enable.join();
        retire.join();
        VJ_TEST_REQUIRE(racing_tiers->retired() && !racing_tiers->promotion_enabled());
        VJ_TEST_REQUIRE(!racing_tiers->native_for_progress(4));
    }
    auto async_trace_tiers = ComponentExecutionTiers::create(code, eager_code, error);
    VJ_TEST_REQUIRE(async_trace_tiers && error.empty());
    async_trace_tiers->enable_native_promotion();
    for (unsigned index = 0; index < 20; ++index)
        async_trace_tiers->observe_backedge(4);
    for (std::uint32_t index = 0;
         index + 1 < ComponentExecutionTiers::trace_async_continuation_threshold; ++index)
        async_trace_tiers->observe_async_continuation(4);
    // Synchronous CFG edges and async resumes have distinct feedback counts;
    // crossing 32 only in their sum must not schedule a trace.
    VJ_TEST_REQUIRE(!async_trace_tiers->trace_for(4));
    async_trace_tiers->observe_async_continuation(4);
    for (unsigned attempt = 0; attempt < 100 && !async_trace_tiers->trace_for(4); ++attempt)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    VJ_TEST_REQUIRE(async_trace_tiers->trace_for(4));
    VJ_TEST_REQUIRE(tiers->prepare_trace(4,error));
    VJ_TEST_REQUIRE(tiers->trace_for(4));
    VJ_TEST_REQUIRE(tiers->prepare_native_optimized(error));
    VJ_TEST_REQUIRE(tiers->has(ComponentExecutionTiers::Kind::NativeOptimized));
    VJ_TEST_REQUIRE(tiers->prepare_trace(4,error));
    VJ_TEST_REQUIRE(tiers->has(ComponentExecutionTiers::Kind::TraceSpecialized));
    const auto trace_plan = tiers->trace_for(4);
    VJ_TEST_REQUIRE(trace_plan && trace_plan->specialized_operations());
    const bool jit_ready=tiers->prepare_jit(4,error);
    if(!jit_ready){
        for(unsigned attempt=0;attempt<100 && !tiers->has(ComponentExecutionTiers::Kind::TieredJit);++attempt)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    VJ_TEST_REQUIRE(tiers->has(ComponentExecutionTiers::Kind::TieredJit));
    VJ_TEST_REQUIRE(tiers->jit_for(4));
    // A shared catalog is not proof that every function has been materialized.
    // The second function must be published only after its own compilation.
    VJ_TEST_REQUIRE(!tiers->jit_for(0));
    VJ_TEST_REQUIRE(tiers->prepare_jit(0,error));
    VJ_TEST_REQUIRE(tiers->jit_for(0));
    const auto retained_catalog = tiers->native_baseline();
    VJ_TEST_REQUIRE(retained_catalog && tiers->native_baseline_dispatch() == retained_catalog);
    // Replacing the checked generation retires the old tier owner. A frame
    // that still pins it can keep using the typed-slot fallback, but no old
    // native/JIT/trace publication or feedback promotion may survive.
    tiers->retire();
    VJ_TEST_REQUIRE(tiers->retired());
    VJ_TEST_REQUIRE(!tiers->native_baseline_dispatch() &&
        tiers->native_baseline() == retained_catalog);
    VJ_TEST_REQUIRE(tiers->has(ComponentExecutionTiers::Kind::TypedSlotInterpreter));
    VJ_TEST_REQUIRE(!tiers->has(ComponentExecutionTiers::Kind::NativeBaseline));
    VJ_TEST_REQUIRE(!tiers->has(ComponentExecutionTiers::Kind::TieredJit));
    VJ_TEST_REQUIRE(!tiers->has(ComponentExecutionTiers::Kind::TraceSpecialized));
    VJ_TEST_REQUIRE(!tiers->promote_native_for_invocation(4));
    tier_error.clear();
    VJ_TEST_REQUIRE(!tiers->prepare_trace(4, tier_error) && !tier_error.empty());
    VJ_TEST_REQUIRE(!ComponentProductSession::create(code,64,4096,error,{static_cast<SqliteStorageProfile>(999),100}));
    VJ_TEST_REQUIRE(!ComponentProductSession::create(code,64,4096,error,{SqliteStorageProfile::RollbackFull,-1}));
    auto a=ComponentProductSession::create(code,64,4096,error),b=ComponentProductSession::create(code,64,4096,error);VJ_TEST_REQUIRE(a && b);
    // A product owner publishes complete runtime generations, not individual
    // heaps or tier pointers. Existing requests pin the old generation; new
    // requests acquire the replacement, and retirement waits for the old
    // lease to drain before its runtime can be reclaimed.
    ComponentRuntimeGenerationOwner generations;
    ComponentRuntimeGenerationOwner::Retired retired_generation;
    VJ_TEST_REQUIRE(generations.publish(a->runtime(),retired_generation,error));
    auto old_lease=generations.acquire(error);VJ_TEST_REQUIRE(old_lease && old_lease.epoch()==1);
    VJ_TEST_REQUIRE(generations.publish(b->runtime(),retired_generation,error));
    VJ_TEST_REQUIRE(retired_generation && retired_generation.epoch==1 && old_lease.runtime()->tiers()->retired());
    auto new_lease=generations.acquire(error);VJ_TEST_REQUIRE(new_lease && new_lease.epoch()==2 && new_lease.runtime()==b->runtime());
    error.clear();VJ_TEST_REQUIRE(!generations.wait_drained(retired_generation,std::chrono::milliseconds(1),error));
    old_lease.reset();error.clear();VJ_TEST_REQUIRE(generations.wait_drained(retired_generation,std::chrono::milliseconds(50),error));
    new_lease.reset();
    VJ_TEST_REQUIRE(!a->submit(0,error));
    std::thread foreign([&]{std::string detail;VJ_TEST_REQUIRE(!a->execute(detail) && !a->close(detail));});foreign.join();
    auto first=a->execute(error);VJ_TEST_REQUIRE(first && scalar(*first)==101);VJ_TEST_REQUIRE(!a->execute(error));
    for(unsigned invalid:{1u,4u,99u})VJ_TEST_REQUIRE(!a->submit(invalid,error));
    auto second=b->execute(error);VJ_TEST_REQUIRE(second && scalar(*second)==101);
    for(unsigned i=0;i<24;++i){auto left=a->submit(2,error),right=b->submit(0,error);VJ_TEST_REQUIRE(left && right && scalar(*left)==111+10*i && scalar(*right)==102+i);}
    VJ_TEST_REQUIRE(scalar(*first)==101 && scalar(*second)==101);
    VJ_TEST_REQUIRE(!a->submit(3,error) && !error.empty());VJ_TEST_REQUIRE(!a->submit(0,error));
    VJ_TEST_REQUIRE(a->close(error) && a->close(error) && b->close(error));VJ_TEST_REQUIRE(scalar(*first)==101);VJ_TEST_REQUIRE(!b->submit(0,error));
    // One retained output plus the next input/array/output fits four entries.
    // Retaining the entire prior activation would keep three prior entries.
    auto json=ComponentProductSession::create(fixture::program("[1,true,null]"),4,4096,error);VJ_TEST_REQUIRE(json);
    auto retained=json->execute(error); VJ_TEST_REQUIRE(retained && retained->type()->kind==IR_TYPE_STRING);
    for(unsigned i=0;i<32;++i)VJ_TEST_REQUIRE(json->submit(0,error));
    VJ_TEST_REQUIRE(json->close(error));
    VJ_TEST_REQUIRE(retained->string(error)=="[1,true,null]");
    auto boolean=ComponentProductSession::create(fixture::program("null",0,true),32,4096,error);VJ_TEST_REQUIRE(boolean);
    auto truth=boolean->execute(error);VJ_TEST_REQUIRE(truth && scalar(*truth)==1 && boolean->close(error));
    {
        auto http=ComponentProductSession::create(test::component_http_program(),256,4096,error);VJ_TEST_REQUIRE(http);
        auto root=http->execute(error);VJ_TEST_REQUIRE(root && scalar(*root)==0);
        for(unsigned i=0;i<24;++i){VJ_TEST_REQUIRE(!http->submit(1,error));auto next=http->submit(0,error);VJ_TEST_REQUIRE(next && scalar(*next)==0);}
        VJ_TEST_REQUIRE(http->close(error));
    }
    for(int budget=0;budget<64;++budget){
        auto owner=ComponentProductSession::create(test::component_http_program(),256,4096,error);VJ_TEST_REQUIRE(owner);
        fail_after=budget;try{(void)owner->execute(error);}catch(const std::bad_alloc&){}fail_after=-1;
        VJ_TEST_REQUIRE(owner->close(error));
    }
    std::cout<<"typed product sessions, initialization, interleaved roots, terminal failure and retained managed results passed\n";
}
