#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
namespace {
bool is(const char* p,size_t n,const char* e){return p&&e&&n==std::strlen(e)&&!std::memcmp(p,e,n);}
bool input(void*,const char* n,size_t nl,const char* t,size_t tl,VjWorkflowArgumentSpec* out){
    static constexpr char json[]="{\"id\":41,\"address\":{\"city\":\"Singapore\"}}";
    if(!is(n,nl,"customer")||!is(t,tl,"Customer")||!out)return false;
    *out=VjWorkflowArgumentSpec{};out->kind=VJ_WORKFLOW_ARGUMENT_JSON;out->string_value=json;out->string_length=sizeof(json)-1;return true;
}
bool activity(void*,const VjWorkflowOperationSpec* op,const VjWorkflowActivitySpec*,const VjWorkflowArgumentSpec* args,size_t count,VjWorkflowArgumentSpec* result){
    return op&&is(op->binding,op->binding_length,"consume")&&args&&count==1&&!result&&args[0].kind==VJ_WORKFLOW_ARGUMENT_INTEGER&&args[0].integer_value==41;
}
}
int main(){const auto*p=vj_workflow_native_generated_program();assert(p&&p->abi_version==VJ_WORKFLOW_NATIVE_ABI_VERSION&&p->operation_count==1&&p->activity_spec_count==1);const auto&a=p->operations[0].arguments[0];assert(a.kind==VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT&&is(a.member_path,a.member_path_length,"id")&&is(a.input_type_name,a.input_type_name_length,"Customer"));VjWorkflowHostCallbacks c{};c.resolve_input=input;c.execute_activity=activity;auto*i=vj_workflow_native_instance_create(p,1,&c);assert(i);auto r=vj_workflow_native_instance_start(i);assert(r.status==VJ_WORKFLOW_RUNTIME_SUCCEEDED&&r.failed_operation_id==VJ_WORKFLOW_INVALID_ID);vj_workflow_native_instance_destroy(i);return 0;}
