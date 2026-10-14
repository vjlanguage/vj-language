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
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}
struct Host { size_t payloads=0, fields=0, activities=0, outputs=0, publishes=0, artifacts=0; };
bool resolve(void* c,const char*n,size_t nl,const char*t,size_t tl,VjWorkflowArgumentSpec*o) {
    auto*h=static_cast<Host*>(c); if(!h||!n||!t||!o)return false; *o=VjWorkflowArgumentSpec{};
    if(nl==7&&!std::memcmp(n,"payload",7)&&tl==std::strlen("Envelope<Order>")&&!std::memcmp(t,"Envelope<Order>",tl)) {
        static const char j[]={"{\"value\":{\"id\":41},\"payload\":{\"ready\":{\"id\":42}}}"};
        o->kind=VJ_WORKFLOW_ARGUMENT_JSON;o->string_value=j;o->string_length=std::strlen(j);++h->payloads;return true;
    }
    if(nl==5&&!std::memcmp(n,"field",5)&&tl==6&&!std::memcmp(t,"string",6)) {
        static const char v[]={"ready"}; o->kind=VJ_WORKFLOW_ARGUMENT_STRING;o->string_value=v;o->string_length=5;++h->fields;return true;
    }
    return false;
}
bool check(void* c,const VjWorkflowArgumentSpec* v,size_t* count) {
    auto*h=static_cast<Host*>(c); if(!h||!v||v->kind!=VJ_WORKFLOW_ARGUMENT_JSON||v->string_length!=9||std::memcmp(v->string_value,"{\"id\":42}",9))return false; ++*count; return true;
}
bool activity(void*c,const VjWorkflowOperationSpec*,const VjWorkflowActivitySpec*,const VjWorkflowArgumentSpec*a,size_t n,VjWorkflowArgumentSpec*r){auto*h=static_cast<Host*>(c);if(!h||!a||r!=nullptr||n!=1||a[0].kind!=VJ_WORKFLOW_ARGUMENT_JSON||a[0].string_length!=9||std::memcmp(a[0].string_value,"{\"id\":42}",9))return false;++h->activities;return true;}
bool output(void*c,const char*,size_t,const VjWorkflowArgumentSpec*v){return check(c,v,&static_cast<Host*>(c)->outputs);}
bool publish(void*c,const char*,size_t,const VjWorkflowArgumentSpec*v){return check(c,v,&static_cast<Host*>(c)->publishes);}
bool artifact(void*c,const char*,size_t,const VjWorkflowArgumentSpec*v){return check(c,v,&static_cast<Host*>(c)->artifacts);}
}
int main(){const char*s="import { ImportedObjectEnvelope as Envelope } from \"./importedGenericObjectSchema\"\nstruct Order { id: int }\nactivity consume(value: any) effect external;\nfunc release() { input payload: Envelope<Order>; input field: string; consume() with (payload.payload[field]); output selected from payload.payload[field]; publish payload.payload[field] as published; artifact packaged from payload.payload[field]; }\n";Arena*a=arena_create(65536);assert(a);auto*p=parse(a,s);auto*t=static_cast<TypeContext*>(arena_alloc(a,sizeof(TypeContext)));assert(t&&type_context_init(t,a));auto*x=semantic_analyzer_create(nullptr,t,a);assert(x&&semantic_register_builtins(x));x->source_path="tests/workflow/workflowImportedGenericInputKeyAggregateDataFlow.vj";assert(semantic_analyze(x,p)&&!x->has_errors);auto*b=ir_builder_create("workflow-vm-imported-generic-input-key-aggregate");assert(b);ir_builder_set_excluded_function(b,"release",7);assert(ir_builder_build_program(b,p,x->symbol_table,x->module_loader));auto*bc=bc_emit_module(ir_builder_get_module(b));assert(bc);VjWorkflowCompileContext cc{static_cast<VJModuleLoader*>(x->module_loader),x->source_path};VjWorkflowCompileResult cr{};auto*w=vj_workflow_compile_program_with_context(p,"release",7,&cc,&cr);assert(w&&cr.error==VJ_WORKFLOW_COMPILE_OK);auto*vm=vj_vm_create();assert(vm&&vj_vm_load_module(vm,bc)==VJ_RESULT_OK);Host h;VjWorkflowHostCallbacks cb{};cb.context=&h;cb.resolve_input=resolve;cb.execute_activity=activity;cb.emit_output=output;cb.emit_publish=publish;cb.emit_artifact=artifact;auto*i=vj_workflow_vm_instance_create(vm,w,1,&cb);assert(i);auto r=vj_workflow_vm_instance_start(i);assert(r.workflow_status==VJ_WORKFLOW_RUNTIME_SUCCEEDED&&h.payloads==4&&h.fields==4&&h.activities==1&&h.outputs==1&&h.publishes==1&&h.artifacts==1);vj_workflow_vm_instance_destroy(i);vj_vm_destroy(vm);vj_workflow_ir_destroy(w);bc_module_destroy(bc);ir_builder_destroy(b);semantic_analyzer_destroy(x);arena_destroy(a);}
