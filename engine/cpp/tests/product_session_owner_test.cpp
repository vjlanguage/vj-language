#include "vj/checked_source_program.hpp"
#include "vj/component_product_result.hpp"
#include "vj/component_product_session.hpp"
#include "support/component_json_program.hpp"
#include "support/component_http_program.hpp"
#include "vj/cpp_product_runner.h"

#include <cassert>
#include <cstdio>
#include <thread>
#include <cstdlib>
#include <new>
#include <cstring>
#include <chrono>
#ifndef _WIN32
#include <csignal>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace vj::engine::cpp;

static std::shared_ptr<const CheckedSourceProgram> checked_fixture() {
    std::string error;
    std::vector<CheckedTypeNode> nodes(4);
    nodes[0].kind = IR_TYPE_I64;
    nodes[1].kind = IR_TYPE_VOID;
    nodes[2].kind = IR_TYPE_FUNCTION; nodes[2].children = {1};
    nodes[3].kind = IR_TYPE_FUNCTION; nodes[3].children = {0};
    auto graph = CheckedTypeGraph::admit_owned(std::move(nodes), {2, 3, 0}, error);
    assert(graph);
    const auto integer = *graph->identity(0);
    const auto unit = *graph->identity(1);
    CheckedProgramTables tables;
    tables.function_signatures_ = {*graph->identity(2), *graph->identity(3), *graph->identity(3)};
    tables.function_results_ = {unit, integer, integer};
    tables.checked_types_ = std::move(*graph);
    tables.function_names_ = {"initialize", "main", "readUninitialized"};
    tables.globals_.resize(2);
    for (auto& global : tables.globals_) global.scalar_type = VJ_CPP_SCALAR_INT;
    tables.global_types_ = {integer, integer};
    tables.entry_ = 1;
    tables.initializers_ = {0};
    tables.functions_.resize(3);
    auto& init = tables.functions_[0];
    init.descriptor.value_count = 1;
    init.descriptor.result_type = VJ_CPP_SCALAR_VOID;
    init.instructions = {
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=0, .result_type=VJ_CPP_SCALAR_INT, .immediate=100},
        {.opcode=VJ_CPP_OPCODE_STORE_GLOBAL, .result=UINT32_MAX, .result_type=VJ_CPP_SCALAR_INT, .left=0},
    };
    init.blocks = {{.instruction_count=2, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=UINT32_MAX, .result_type=VJ_CPP_SCALAR_VOID}}};
    init.value_type_roots = {integer};
    auto& main = tables.functions_[1];
    main.descriptor.value_count = 3;
    main.descriptor.result_type = VJ_CPP_SCALAR_INT;
    main.instructions = {
        {.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL, .result=0, .result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=1, .result_type=VJ_CPP_SCALAR_INT, .immediate=1},
        {.opcode=VJ_CPP_OPCODE_ADD_INT, .result=2, .result_type=VJ_CPP_SCALAR_INT, .left=0, .right=1},
        {.opcode=VJ_CPP_OPCODE_STORE_GLOBAL, .result=UINT32_MAX, .result_type=VJ_CPP_SCALAR_INT, .left=2},
    };
    main.blocks = {{.instruction_count=4, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=2, .result_type=VJ_CPP_SCALAR_INT}}};
    // Publication must retain solved facts even without optional SSA hints.
    main.value_type_roots.clear();
    auto& failure = tables.functions_[2];
    failure.descriptor.value_count = 1;
    failure.descriptor.result_type = VJ_CPP_SCALAR_INT;
    failure.instructions = {{.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL, .result=0,
        .result_type=VJ_CPP_SCALAR_INT, .local_slot=1}};
    failure.blocks = {{.instruction_count=1, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=0, .result_type=VJ_CPP_SCALAR_INT}}};
    failure.value_type_roots = {integer};
    auto program = CheckedSourceProgram::publish_tables(std::move(tables), error);
    if (!program) std::fprintf(stderr, "%s\n", error.c_str());
    assert(program && program->product_entry_admitted());
    assert(program->admitted_types().values.size() == 3);
    assert(program->admitted_types().values[1] == std::vector<uint32_t>({integer, integer, integer}));
    assert(program->admitted_types().locals.size() == 3);
    return program;
}


static thread_local long fail_after=-1;
void* operator new(std::size_t n){if(fail_after==0){fail_after=-1;throw std::bad_alloc();}if(fail_after>0)--fail_after;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
void operator delete[](void* p,std::size_t) noexcept{std::free(p);}

#ifndef _WIN32
static void product_http_entry(){
    constexpr unsigned port=39127;
    int fd=-1;
    for(unsigned attempt=0;attempt<200 && fd<0;++attempt){
        fd=::socket(AF_INET,SOCK_STREAM,0);assert(fd>=0);
        sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(port);address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        if(::connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address))!=0){::close(fd);fd=-1;std::this_thread::sleep_for(std::chrono::milliseconds(2));}
    }
    assert(fd>=0);
    const std::string body="product-http";
    const std::string request="POST / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
    assert(::send(fd,request.data(),request.size(),0)==static_cast<ssize_t>(request.size()));
    std::string response;char buffer[1024];for(;;){const auto n=::recv(fd,buffer,sizeof(buffer),0);if(n<=0)break;response.append(buffer,static_cast<std::size_t>(n));}
    assert(response.find("HTTP/1.1 201")!=std::string::npos);assert(response.find(body)!=std::string::npos);::close(fd);assert(::kill(::getpid(),SIGTERM)==0);
}
#endif

static std::uint64_t integer(const VjCppProductResultOwner& result){
    char error[512]{};assert(result);const auto* typed=vj_cpp_product_result_value(result.get(),error,sizeof(error));assert(typed);
    std::string detail;auto scalar=typed->scalar(detail);assert(scalar && scalar->kind==ComponentProductResult::Scalar::Kind::Integer);return scalar->bits;
}
static std::shared_ptr<const CheckedSourceProgram> aggregate_fixture(){
    std::string error;auto record=fixture::node(IR_TYPE_STRUCT,{0,1});record.field_names={"number","text"};
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_STRING),record,fixture::node(IR_TYPE_FUNCTION,{2}),fixture::node(IR_TYPE_FUNCTION,{1})},{3,4},error);assert(graph);
    auto layouts=CheckedAggregateLayoutPlan::capture(*graph,error);assert(layouts);const auto layout=layouts->layout(2);assert(layout);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(3),*graph->identity(4)};t.function_results_={*graph->identity(2),*graph->identity(1)};t.checked_types_=std::move(*graph);
    t.function_names_={"returnInline","laterString"};t.functions_.resize(2);assert(t.literals_.append(std::string_view("x\0y",3),error)==0);
    auto& main=t.functions_[0];main.descriptor.value_count=3;main.descriptor.result_type=VJ_CPP_SCALAR_HANDLE;
    main.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=42},
        {.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_RECORD_PRIMITIVE,.result=2,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=*layout,.immediate=1,.call_argument_count=2}};
    main.call_arguments={{0},{1}};main.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_HANDLE}}};
    auto& later=t.functions_[1];later.descriptor.value_count=1;later.descriptor.result_type=VJ_CPP_SCALAR_STRING;
    later.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING}};
    later.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_STRING}}};
    auto result=CheckedSourceProgram::publish_tables(std::move(t),error);assert(result);return result;
}
static void retained_results(){
    char error[512]{};auto session=vj_cpp_product_session_create(aggregate_fixture(),"aggregate.vj",error,sizeof(error));assert(session);
    auto first=vj_cpp_product_session_execute(session.get(),error,sizeof(error));assert(first);
    const auto* result=vj_cpp_product_result_value(first.get(),error,sizeof(error));assert(result);
    std::string detail;assert(result->words(detail).size()==2 && result->words(detail)[0]==42);
    const ComponentProductResult::Segment field[]{ {ComponentProductResult::Segment::Kind::Field,1} };
    assert(result->string_at(field,detail)==std::string_view("x\0y",3));
    for(unsigned i=0;i<32;++i){auto later=vj_cpp_product_session_submit(session.get(),1,error,sizeof(error));assert(later);}
    assert(vj_cpp_product_session_close(session.get(),error,sizeof(error))==0);session.reset();
    assert(result->words(detail)[0]==42 && result->string_at(field,detail)==std::string_view("x\0y",3));
    std::thread foreign([&]{char diagnostic[256]{};assert(!vj_cpp_product_result_value(first.get(),diagnostic,sizeof(diagnostic)));});foreign.join();
}
struct Reentry{VjCppProductSession* session=nullptr;unsigned rejected=0;};
static void trace(void* opaque,const char* phase,double){
    auto& state=*static_cast<Reentry*>(opaque);
    if(!state.session || std::strcmp(phase,"cpp.component-scheduler-drive"))return;
    char detail[512]{};assert(!vj_cpp_product_session_submit(state.session,1,detail,sizeof(detail)));
    assert(vj_cpp_product_session_close(state.session,detail,sizeof(detail))!=0);++state.rejected;
}
int main(){
    char error[1024]{};
    assert(!vj_cpp_product_session_create({},"session.vj",error,sizeof(error)));
    assert(!vj_cpp_product_session_execute(nullptr,error,sizeof(error)));
    auto code=checked_fixture();
    assert(!vj_cpp_product_session_create(code,"session.vj",error,sizeof(error),nullptr,nullptr,false,static_cast<VjCppSqliteProfile>(99)));
    assert(!vj_cpp_product_session_create(code,"session.vj",error,sizeof(error),nullptr,nullptr,false,VjCppSqliteProfile::RollbackFull,nullptr));
    Reentry reentry;auto first=vj_cpp_product_session_create(code,"session.vj",error,sizeof(error),trace,&reentry);
    auto second=vj_cpp_product_session_create(code,"session.vj",error,sizeof(error));assert(first && second);code.reset();
    assert(!vj_cpp_product_session_submit(first.get(),1,error,sizeof(error)));
    auto initial=vj_cpp_product_session_execute(first.get(),error,sizeof(error));assert(integer(initial)==101);
    auto moved=std::move(first);reentry.session=moved.get();assert(!vj_cpp_product_session_execute(moved.get(),error,sizeof(error)));
    for(unsigned index:{0u,99u})assert(!vj_cpp_product_session_submit(moved.get(),index,error,sizeof(error)));
    std::thread foreign([&]{char detail[512]{};assert(!vj_cpp_product_session_submit(moved.get(),1,detail,sizeof(detail)));assert(vj_cpp_product_session_close(moved.get(),detail,sizeof(detail))!=0);});foreign.join();
    fail_after=0;auto rejected=vj_cpp_product_session_submit(moved.get(),1,error,sizeof(error));fail_after=-1;assert(!rejected);
    for(std::uint64_t expected=102;expected<=228;++expected){auto next=vj_cpp_product_session_submit(moved.get(),1,error,sizeof(error));assert(integer(next)==expected);}
    assert(integer(initial)==101 && reentry.rejected>=127);
    auto independent=vj_cpp_product_session_execute(second.get(),error,sizeof(error));assert(integer(independent)==101);
    assert(!vj_cpp_product_session_submit(moved.get(),2,error,sizeof(error)) && error[0]);
    // Runtime failure after effects is terminal; there is no implicit retry.
    assert(!vj_cpp_product_session_submit(moved.get(),1,error,sizeof(error)));
    assert(vj_cpp_product_session_close(moved.get(),error,sizeof(error))==0);
    assert(vj_cpp_product_session_close(moved.get(),error,sizeof(error))==0);
    assert(!vj_cpp_product_session_execute(moved.get(),error,sizeof(error)));moved.reset();second.reset();
    assert(integer(initial)==101 && integer(independent)==101);
    auto ordinary=vj_cpp_product_run(checked_fixture(),"ordinary.vj",error,sizeof(error));assert(integer(ordinary)==101);
#ifndef _WIN32
    {
        std::string detail;auto http_code=test::component_http_program({},201,true,false,false,39127);
        auto http_session=ComponentProductSession::create(http_code,256,16*1024*1024,detail);assert(http_session);
        std::thread client(product_http_entry);
        auto http_result=http_session->execute(detail,true);client.join();assert(http_result && detail.empty());
        auto scalar=http_result->scalar(detail);assert(scalar && scalar->kind==ComponentProductResult::Scalar::Kind::Integer && scalar->bits==42);
        assert(http_session->close(detail));
    }
#endif
    retained_results();std::puts("canonical product facade, retained results and terminal failure passed");
}
