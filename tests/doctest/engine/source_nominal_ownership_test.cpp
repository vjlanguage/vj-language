#include "doctest/doctest.h"
#include "vj/checked_source_nominals.hpp"
#include <array>
#include <string>

TEST_CASE("source nominal ownership authenticates declarations and wrappers") {
    using namespace vj::engine::cpp;
    ASTDecl record{};record.type=ASTDeclType::DECL_STRUCT;
    record.as.struct_decl.name="Record";record.as.struct_decl.name_length=6;
    record.location.offset=7;
    ASTDecl enumeration{};enumeration.type=ASTDeclType::DECL_ENUM;
    enumeration.as.enum_decl.name="Choice";enumeration.as.enum_decl.name_length=6;
    enumeration.location.offset=40;
    ASTEnumVariant alternative{};alternative.name="Pair";alternative.name_length=4;
    alternative.has_data=true;alternative.tuple_type_count=2;alternative.location.offset=53;
    enumeration.as.enum_decl.variants=&alternative;enumeration.as.enum_decl.variant_count=1;
    ASTDecl* declarations[]{&record,&enumeration};
    ASTProgram program{};program.declarations=declarations;program.decl_count=2;
    Scope scope{};SymbolTable symbols{};symbols.global_scope=&scope;
    SemanticAnalyzer analyzer{};analyzer.symbol_table=&symbols;analyzer.current_program=&program;
    analyzer.source_path="/checked/app.vj";analyzer.analysis_complete=true;
    analyzer.checked_module_program=&program;analyzer.checked_export_program=&program;
    for(auto& pass:analyzer.pass_results)pass.status=PASS_STATUS_COMPLETED;
    std::string error;
    auto admitted=vj::semantic::CheckedCompilationGraph::admit(analyzer,error);REQUIRE((admitted));
    REQUIRE((admitted->declaration_owner(&record)==&analyzer));
    Type integer{};integer.kind=TypeKind::TYPE_INT;
    TypeField field{};field.name="value";field.name_length=5;field.type=&integer;
    Type source_record{};source_record.kind=TypeKind::TYPE_STRUCT;
    auto& fields=source_record.as.structure;
    fields.name="Record";fields.name_length=6;fields.fields=&field;fields.field_count=1;
    fields.defining_module_path=analyzer.source_path;fields.declaration_offset=7;fields.has_declaration_offset=true;
    fields.definition_declaration=&record;
    Type source_enum{};source_enum.kind=TypeKind::TYPE_STRUCT;
    auto& variants=source_enum.as.structure;
    variants.name="Choice";variants.name_length=6;variants.defining_module_path=analyzer.source_path;
    variants.declaration_offset=40;variants.has_declaration_offset=true;
    variants.definition_declaration=&enumeration;variants.enum_declaration=&enumeration.as.enum_decl;
    Type* parameters[]{&integer,&integer};
    Type constructor{};constructor.kind=TypeKind::TYPE_FUNCTION;
    constructor.as.function.return_type=&source_enum;constructor.as.function.param_types=parameters;
    constructor.as.function.param_count=2;
    Type* constructors[]{&constructor};variants.checked_enum_constructors=constructors;
    variants.checked_enum_constructor_count=1;
    const std::array<const Type*,2> roots{&source_record,&source_enum};
    std::vector<SourceNominalOrigin> origins;
    auto graph=CheckedTypeGraph::capture_source(roots,error,nullptr,&origins);REQUIRE((graph));
    REQUIRE((authenticate_source_nominals(*admitted,*graph,origins,error)));
    std::size_t record_index=SIZE_MAX,payload_index=SIZE_MAX,enum_index=SIZE_MAX;
    for(std::size_t i=0;i<origins.size();++i) {
        if(origins[i].declaration==&record)record_index=i;
        if(origins[i].declaration==&enumeration) {
            if(origins[i].alternative==UINT32_MAX)enum_index=i;else payload_index=i;
        }
    }
    REQUIRE((record_index!=SIZE_MAX && enum_index!=SIZE_MAX && payload_index!=SIZE_MAX));
    REQUIRE((origins[payload_index].alternative==0));
    ASTDecl impostor=record; // Same name, source position and shape, different declaration.
    origins[record_index].declaration=&impostor;
    REQUIRE((!authenticate_source_nominals(*admitted,*graph,origins,error)));
    origins[record_index].declaration=&record;
    origins[payload_index].alternative=1;
    REQUIRE((!authenticate_source_nominals(*admitted,*graph,origins,error)));
    origins[payload_index].alternative=0;
    origins[enum_index].declaration=&record;
    REQUIRE((!authenticate_source_nominals(*admitted,*graph,origins,error)));
    origins[enum_index].declaration=&enumeration;
    REQUIRE((authenticate_source_nominals(*admitted,*graph,origins,error)));
    ASTEnumDecl foreign_enum=enumeration.as.enum_decl;
    variants.enum_declaration=&foreign_enum;
    graph=CheckedTypeGraph::capture_source(roots,error,nullptr,&origins);REQUIRE((graph));
    REQUIRE((!authenticate_source_nominals(*admitted,*graph,origins,error)));
    variants.enum_declaration=&enumeration.as.enum_decl;
    // Export wrappers and inline modules retain their contained canonical owners.
    VJExportDecl export_record{},export_enum{};
    export_record.kind=EXPORT_DECLARATION;export_record.as.decl.declaration=&record;
    export_enum.kind=EXPORT_DECLARATION;export_enum.as.decl.declaration=&enumeration;
    ASTDecl record_wrapper{},enum_wrapper{},module{};
    record_wrapper.type=enum_wrapper.type=ASTDeclType::DECL_EXPORT;
    record_wrapper.as.export_decl=&export_record;enum_wrapper.as.export_decl=&export_enum;
    ASTDecl* wrapped[]{&record_wrapper,&enum_wrapper};
    program.declarations=wrapped;
    admitted=vj::semantic::CheckedCompilationGraph::admit(analyzer,error);REQUIRE((admitted));
    graph=CheckedTypeGraph::capture_source(roots,error,nullptr,&origins);REQUIRE((graph));
    REQUIRE((authenticate_source_nominals(*admitted,*graph,origins,error)));
    module.type=ASTDeclType::DECL_MODULE;
    module.as.module.declarations=wrapped;module.as.module.decl_count=2;
    ASTDecl* nested[]{&module};program.declarations=nested;program.decl_count=1;
    admitted=vj::semantic::CheckedCompilationGraph::admit(analyzer,error);REQUIRE((admitted));
    REQUIRE((authenticate_source_nominals(*admitted,*graph,origins,error)));
    // Cyclic declaration containment is rejected without recursive traversal.
    module.as.module.declarations=nested;module.as.module.decl_count=1;
    REQUIRE((!vj::semantic::CheckedCompilationGraph::admit(analyzer,error)));
    program.declarations=declarations;program.decl_count=2;
    admitted=vj::semantic::CheckedCompilationGraph::admit(analyzer,error);REQUIRE((admitted));
    fields.definition_declaration=nullptr;
    graph=CheckedTypeGraph::capture_source(roots,error,nullptr,&origins);REQUIRE((graph));
    REQUIRE((!authenticate_source_nominals(*admitted,*graph,origins,error)));
    // Rejected graph admission cannot alias the same declaration into two slots.
    declarations[1]=&record;
    REQUIRE((!vj::semantic::CheckedCompilationGraph::admit(analyzer,error)));
}
