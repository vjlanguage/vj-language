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
ASTProgram* parse(Arena* a,const char*s){LLStarParser*p=llstar_parser_create(s,a);assert(p);auto*r=reinterpret_cast<ASTProgram*>(llstar_parse_program(p));assert(r&&!llstar_has_errors(p));llstar_parser_destroy(p);return r;}
struct Host{uint64_t inputs=0,activities=0;};
bool resolve(void*c,const char*n,size_t nl,const char*t,size_t tl,VjWorkflowArgumentSpec*o){auto*h=static_cast<Host*>(c);if(!h||!n||!t||!o||nl!=7||std::memcmp(n,"payload",7)||tl!=6||std::memcmp(t,"object",6))return false;*o=VjWorkflowArgumentSpec{};o->kind=VJ_WORKFLOW_ARGUMENT_JSON;o->string_value="{\"orderId\":41,\"tags\":[\"priority\"]}";o->string_length=std::strlen(o->string_value);++h->inputs;return true;}
bool activity(void*c,const VjWorkflowOperationSpec*op,const VjWorkflowActivitySpec*a,const VjWorkflowArgumentSpec*x,size_t n,VjWorkflowArgumentSpec*out){auto*h=static_cast<Host*>(c);if(!h||!op||!a||!x||out||n!=1||op->binding_length!=7||std::memcmp(op->binding,"consume",7)||!a->host_bound||a->parameter_count!=1||a->parameter_type_name_lengths[0]!=6||std::memcmp(a->parameter_type_names[0],"object",6)||x[0].kind!=VJ_WORKFLOW_ARGUMENT_JSON||x[0].string_length!=std::strlen("{\"orderId\":41,\"tags\":[\"priority\"]}")||std::memcmp(x[0].string_value,"{\"orderId\":41,\"tags\":[\"priority\"]}",x[0].string_length))return false;++h->activities;return true;}
}
int main(){const char*s="activity consume(value: object) effect external;\nfunc release() {\n input payload: object;\n consume() with payload;\n}\n";Arena*a=arena_create(65536);assert(a);auto*p=parse(a,s);auto*t=static_cast<TypeContext*>(arena_alloc(a,sizeof(TypeContext)));assert(t&&type_context_init(t,a));auto*an=semantic_analyzer_create(nullptr,t,a);assert(an&&semantic_register_builtins(an)&&semantic_analyze(an,p)&&!an->has_errors);auto*b=ir_builder_create("workflow-vm-object-input-with-activity");assert(b);ir_builder_set_excluded_function(b,"release",7);assert(ir_builder_build_program(b,p,an->symbol_table,nullptr));auto*bc=bc_emit_module(ir_builder_get_module(b));assert(bc);VjWorkflowCompileResult cr{};auto*w=vj_workflow_compile_program(p,"release",7,&cr);assert(w&&cr.error==VJ_WORKFLOW_COMPILE_OK);auto*vm=vj_vm_create();assert(vm&&vj_vm_load_module(vm,bc)==VJ_RESULT_OK);Host h;VjWorkflowHostCallbacks cb{};cb.context=&h;cb.resolve_input=resolve;cb.execute_activity=activity;auto*i=vj_workflow_vm_instance_create(vm,w,1,&cb);assert(i);auto r=vj_workflow_vm_instance_start(i);assert(r.workflow_status==VJ_WORKFLOW_RUNTIME_SUCCEEDED&&h.inputs==1&&h.activities==1);vj_workflow_vm_instance_destroy(i);vj_vm_destroy(vm);vj_workflow_ir_destroy(w);bc_module_destroy(bc);ir_builder_destroy(b);semantic_analyzer_destroy(an);arena_destroy(a);return 0;}
