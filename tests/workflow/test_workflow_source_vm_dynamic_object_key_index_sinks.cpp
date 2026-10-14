#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"
#include <cassert>
#include <cstring>

namespace {
ASTProgram* parse(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}
struct Host { size_t input_count=0, output_count=0, publish_count=0, artifact_count=0; };
bool resolve_input(void* c, const char* n, size_t nl, const char* t, size_t tl,
                  VjWorkflowArgumentSpec* out) {
    auto* h=static_cast<Host*>(c); if (!h || !n || !t || !out) return false;
    *out=VjWorkflowArgumentSpec{};
    if (nl==7 && !std::memcmp(n,"payload",7) && tl==6 && !std::memcmp(t,"object",6)) {
        out->kind=VJ_WORKFLOW_ARGUMENT_JSON; out->string_value="{\"orders\":{\"items\":[{\"value\":44}]}}";
        out->string_length=std::strlen(out->string_value);
    } else if (nl==14 && !std::memcmp(n,"containerField",14) && tl==6 && !std::memcmp(t,"string",6)) {
        out->kind=VJ_WORKFLOW_ARGUMENT_STRING; out->string_value="orders"; out->string_length=6;
    } else if (nl==8 && !std::memcmp(n,"position",8) && tl==3 && !std::memcmp(t,"int",3)) {
        out->kind=VJ_WORKFLOW_ARGUMENT_INTEGER; out->integer_value=0;
    } else return false;
    ++h->input_count; return true;
}
bool emit_value(void* c,const char* n,size_t nl,const VjWorkflowArgumentSpec* v,const char* expected) {
    auto* h=static_cast<Host*>(c); return h && n && v && nl==std::strlen(expected) &&
        !std::memcmp(n,expected,nl) && v->kind==VJ_WORKFLOW_ARGUMENT_JSON && v->string_value &&
        v->string_length==2 && !std::memcmp(v->string_value,"44",2);
}
bool output(void* c,const char* n,size_t l,const VjWorkflowArgumentSpec* v){auto*h=static_cast<Host*>(c);if(!emit_value(c,n,l,v,"selected"))return false;++h->output_count;return true;}
bool publish(void* c,const char* n,size_t l,const VjWorkflowArgumentSpec* v){auto*h=static_cast<Host*>(c);if(!emit_value(c,n,l,v,"published"))return false;++h->publish_count;return true;}
bool artifact(void* c,const char* n,size_t l,const VjWorkflowArgumentSpec* v){auto*h=static_cast<Host*>(c);if(!emit_value(c,n,l,v,"packaged"))return false;++h->artifact_count;return true;}
}
int main() {
    const char* source="activity consumeAny(value: any) effect local {}\nfunc release() {\n"
        "input payload: object; input containerField: string; input position: int;\n"
        "consumeAny(payload[containerField].items[position].value);\n"
        "output selected from payload[containerField].items[position].value;\n"
        "publish payload[containerField].items[position].value as published;\n"
        "artifact packaged from payload[containerField].items[position].value;\n}\n";
    Arena* a=arena_create(64*1024); assert(a); ASTProgram* p=parse(a,source);
    TypeContext* types=static_cast<TypeContext*>(arena_alloc(a,sizeof(TypeContext))); assert(types&&type_context_init(types,a));
    SemanticAnalyzer* an=semantic_analyzer_create(nullptr,types,a); assert(an&&semantic_register_builtins(an)&&semantic_analyze(an,p)&&!an->has_errors);
    IRBuilder* b=ir_builder_create("workflow-vm-dynamic-object-key-index-sinks"); assert(b); ir_builder_set_excluded_function(b,"release",7); assert(ir_builder_build_program(b,p,an->symbol_table,an->module_loader));
    BCModule* bc=bc_emit_module(ir_builder_get_module(b)); assert(bc); VjWorkflowCompileResult cr{}; VjWorkflowIr* w=vj_workflow_compile_program(p,"release",7,&cr); assert(w&&cr.error==VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm=vj_vm_create(); assert(vm&&vj_vm_load_module(vm,bc)==VJ_RESULT_OK); Host h; VjWorkflowHostCallbacks cb{}; cb.context=&h; cb.resolve_input=resolve_input; cb.emit_output=output; cb.emit_publish=publish; cb.emit_artifact=artifact;
    VjWorkflowVmInstance* i=vj_workflow_vm_instance_create(vm,w,1,&cb); assert(i); auto r=vj_workflow_vm_instance_start(i);
    assert(r.workflow_status==VJ_WORKFLOW_RUNTIME_SUCCEEDED&&r.failed_operation_id==VJ_WORKFLOW_INVALID_ID&&h.input_count==12&&h.output_count==1&&h.publish_count==1&&h.artifact_count==1);
    vj_workflow_vm_instance_destroy(i); vj_vm_destroy(vm); vj_workflow_ir_destroy(w); bc_module_destroy(bc); ir_builder_destroy(b); semantic_analyzer_destroy(an); arena_destroy(a); return 0;
}
