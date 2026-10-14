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
ASTProgram* parse(Arena* arena, const char* source) { LLStarParser* p=llstar_parser_create(source,arena); assert(p); auto* r=reinterpret_cast<ASTProgram*>(llstar_parse_program(p)); assert(r&&!llstar_has_errors(p)); llstar_parser_destroy(p); return r; }
struct Host { size_t inputs=0,outputs=0,publishes=0,artifacts=0; };
bool resolve(void* c,const char* n,size_t nl,const char* t,size_t tl,VjWorkflowArgumentSpec* o){auto*h=static_cast<Host*>(c);static const char j[]={"{\"value\":{\"id\":null}}"};if(!h||!o||!n||!t||nl!=7||std::memcmp(n,"payload",7)||tl!=std::strlen("Envelope<Order>")||std::memcmp(t,"Envelope<Order>",tl))return false;*o=VjWorkflowArgumentSpec{};o->kind=VJ_WORKFLOW_ARGUMENT_JSON;o->string_value=j;o->string_length=std::strlen(j);++h->inputs;return true;}
bool sink(void*c,const char*n,size_t l,const VjWorkflowArgumentSpec*v,const char*e,size_t*count){auto*h=static_cast<Host*>(c);if(!h||!n||!v||l!=std::strlen(e)||std::memcmp(n,e,l)||v->kind!=VJ_WORKFLOW_ARGUMENT_NULL)return false;++*count;return true;}
bool output(void*c,const char*n,size_t l,const VjWorkflowArgumentSpec*v){auto*h=static_cast<Host*>(c);return sink(c,n,l,v,"selected",&h->outputs);} bool publish(void*c,const char*n,size_t l,const VjWorkflowArgumentSpec*v){auto*h=static_cast<Host*>(c);return sink(c,n,l,v,"published",&h->publishes);} bool artifact(void*c,const char*n,size_t l,const VjWorkflowArgumentSpec*v){auto*h=static_cast<Host*>(c);return sink(c,n,l,v,"packaged",&h->artifacts);}
}
int main(){const char*s="import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\nstruct Order { id: int? }\nfunc release() { input payload: Envelope<Order>; output selected from payload.value.id; publish payload.value.id as published; artifact packaged from payload.value.id; }\n";Arena*a=arena_create(65536);assert(a);ASTProgram*p=parse(a,s);auto*t=static_cast<TypeContext*>(arena_alloc(a,sizeof(TypeContext)));assert(t&&type_context_init(t,a));auto*an=semantic_analyzer_create(nullptr,t,a);assert(an&&semantic_register_builtins(an));an->source_path="tests/workflow/workflowImportedNullableGenericInputMemberDataSinkBinding.vj";assert(semantic_analyze(an,p)&&!an->has_errors);IRBuilder*b=ir_builder_create("workflow-vm-imported-nullable-generic-input-member-sinks");assert(b);ir_builder_set_excluded_function(b,"release",7);assert(ir_builder_build_program(b,p,an->symbol_table,an->module_loader));BCModule*bc=bc_emit_module(ir_builder_get_module(b));assert(bc);VjWorkflowCompileContext cc{static_cast<VJModuleLoader*>(an->module_loader),an->source_path};VjWorkflowCompileResult cr{};VjWorkflowIr*w=vj_workflow_compile_program_with_context(p,"release",7,&cc,&cr);assert(w&&cr.error==VJ_WORKFLOW_COMPILE_OK);VjVM*vm=vj_vm_create();assert(vm&&vj_vm_load_module(vm,bc)==VJ_RESULT_OK);Host h;VjWorkflowHostCallbacks cb{};cb.context=&h;cb.resolve_input=resolve;cb.emit_output=output;cb.emit_publish=publish;cb.emit_artifact=artifact;auto*i=vj_workflow_vm_instance_create(vm,w,1,&cb);assert(i);auto r=vj_workflow_vm_instance_start(i);assert(r.workflow_status==VJ_WORKFLOW_RUNTIME_SUCCEEDED&&r.failed_operation_id==VJ_WORKFLOW_INVALID_ID&&h.inputs==3&&h.outputs==1&&h.publishes==1&&h.artifacts==1);vj_workflow_vm_instance_destroy(i);vj_vm_destroy(vm);vj_workflow_ir_destroy(w);bc_module_destroy(bc);ir_builder_destroy(b);semantic_analyzer_destroy(an);arena_destroy(a);return 0;}
