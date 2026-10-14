#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
static bool sink(void*,const char* name,size_t length,const VjWorkflowArgumentSpec* value){static const char json[]={"{\"value\":41,\"children\":[null]}"};return name&&length==8&&!std::memcmp(name,"selected",8)&&value&&value->kind==VJ_WORKFLOW_ARGUMENT_JSON&&value->string_length==sizeof(json)-1&&!std::memcmp(value->string_value,json,sizeof(json)-1);}
int main(){auto*p=vj_workflow_native_generated_program();assert(p&&p->operation_count==1);VjWorkflowHostCallbacks callbacks{};callbacks.emit_output=sink;auto*i=vj_workflow_native_instance_create(p,1,&callbacks);assert(i);auto r=vj_workflow_native_instance_start(i);assert(r.status==VJ_WORKFLOW_RUNTIME_SUCCEEDED);vj_workflow_native_instance_destroy(i);}
