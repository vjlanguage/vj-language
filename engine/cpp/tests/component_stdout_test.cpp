#include "vj/component_product_session.hpp"
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <memory>
#include <thread>

using namespace vj::engine::cpp;
using I=VJCompilerHostIdentity;
using T=VJCompilerHostType;
using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
static File temporary(){File file(std::tmpfile(),std::fclose);assert(file);return file;}
static std::string contents(std::FILE* file){
    assert(std::fflush(file)==0);assert(std::fseek(file,0,SEEK_SET)==0);
    std::string result;char bytes[4096];
    while(const auto count=std::fread(bytes,1,sizeof(bytes),file))result.append(bytes,count);
    assert(!std::ferror(file));assert(std::fseek(file,0,SEEK_END)==0);return result;
}
static CheckedTypeNode node(IRTypeKind kind,std::vector<unsigned> children={}){
    CheckedTypeNode result;result.kind=kind;result.children.assign(children.begin(), children.end());return result;
}
static std::shared_ptr<const CheckedComponentProgram> program(std::string_view text){
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_I64),node(IR_TYPE_STRING),node(IR_TYPE_VOID),
        node(IR_TYPE_FUNCTION,{0}),node(IR_TYPE_FUNCTION,{2}),node(IR_TYPE_FUNCTION,{2,1})},{3,4,5},error);assert(graph);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(4),*graph->identity(3)};
    t.function_results_={*graph->identity(2),*graph->identity(0)};
    t.host_signatures_={{static_cast<unsigned>(I::WriteStdout),5}};
    t.function_names_={"initializeOutput","outputEntry"};t.functions_.resize(2);t.entry_=1;t.initializers_={0};
    t.checked_types_=std::move(*graph);assert(t.literals_.append(text,error)==0);
    const auto write=[](){return VjCppScalarCfgInstruction{.opcode=VJ_CPP_OPCODE_CALL_HOST,
        .result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID,.host_module_index=vj_stdout_host_module,
        .host_function_ordinal=static_cast<unsigned>(I::WriteStdout),.host_result_type_index=static_cast<unsigned>(T::Void),.call_argument_count=1};};
    auto& init=t.functions_[0];init.descriptor.value_count=1;init.descriptor.result_type=VJ_CPP_SCALAR_VOID;
    init.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING},write()};
    init.call_arguments={{0}};init.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    auto& main=t.functions_[1];main.descriptor.value_count=3;main.descriptor.result_type=VJ_CPP_SCALAR_INT;
    main.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING},write(),
        {.opcode=VJ_CPP_OPCODE_HOST_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.host_module_index=vj_stdout_host_module,.host_function_ordinal=static_cast<unsigned>(I::WriteStdout)},
        {.opcode=VJ_CPP_OPCODE_CALL_INDIRECT,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID,.left=1,.host_result_type_index=static_cast<unsigned>(T::Void),.call_argument_count=1},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.immediate=42}};
    main.call_arguments={{0}};main.blocks={{.instruction_count=5,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::cerr<<error<<'\n';assert(source);
    auto frozen=CheckedComponentProgram::freeze(source,4096,error);if(!frozen)std::cerr<<error<<'\n';assert(frozen);return frozen;
}
static void sessions(){
    std::string error;const auto code=program(std::string_view("A\0B\xe2\x82\xac\n",7));
    auto first=temporary(),second=temporary();
    assert(!ComponentProductSession::create(code,4,4096,error,{},nullptr));
    auto a=ComponentProductSession::create(code,4,4096,error,{},first.get());
    auto b=ComponentProductSession::create(code,4,4096,error,{},second.get());assert(a && b);
    assert(contents(first.get()).empty() && contents(second.get()).empty());
    bool denied=false;std::thread thread([&]{std::string detail;denied=!a->execute(detail);});thread.join();assert(denied && contents(first.get()).empty());
    const std::string piece("A\0B\xe2\x82\xac\n",7);std::string expected;
    for(unsigned i=0;i<25;++i){
        auto x=i?a->submit(1,error):a->execute(error);if(!x)std::cerr<<error<<'\n';assert(x && x->scalar(error)->bits==42);
        expected+=piece;expected+=piece;if(!i)expected+=piece;
        assert(contents(first.get())==expected);
        if(!i)assert(contents(second.get()).empty());
        auto y=i?b->submit(1,error):b->execute(error);assert(y && y->scalar(error)->bits==42);
        assert(contents(second.get())==expected);
    }
    assert(a->close(error) && b->close(error));a.reset();b.reset();
    assert(native_write_stdout(first.get(),"caller still owns stream",error));
    assert(contents(first.get())==expected+"caller still owns stream");
    for(const auto& text:{std::string(),std::string(100000,'x')}){
        auto out=temporary();auto owner=ComponentProductSession::create(program(text),4,200000,error,{},out.get());assert(owner);
        auto result=owner->execute(error);assert(result && result->scalar(error)->bits==42);
        assert(contents(out.get())==text+text+text);assert(owner->close(error));
    }
}
#if defined(__APPLE__)
static int fail_write(void*,const char*,int){errno=ENOSPC;return -1;}
static int close_cookie(void*){return 0;}
static void flush_failure(){
    File out(::funopen(nullptr,nullptr,fail_write,nullptr,close_cookie),std::fclose);assert(out);
    char buffer[4096];assert(std::setvbuf(out.get(),buffer,_IOFBF,sizeof(buffer))==0);
    std::string error;auto owner=ComponentProductSession::create(program("buffered"),4,4096,error,{},out.get());assert(owner);
    assert(!owner->execute(error) && error=="stdout flush failed");
    assert(!owner->submit(1,error) && !owner->execute(error));assert(owner->close(error));owner.reset();
    // The stream buffer must outlive fclose.
    out.reset();
}
#endif
static void write_failure(){
    std::string error;std::filesystem::path directory;
    for(unsigned i=0;i<64;++i){auto candidate=std::filesystem::temp_directory_path()/("vj-output-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(i));if(std::filesystem::create_directory(candidate)){directory=std::move(candidate);break;}}
    assert(!directory.empty());const auto path=directory/"readOnly";
    {File file(std::fopen(path.string().c_str(),"wb"),std::fclose);assert(file);}
    {File file(std::fopen(path.string().c_str(),"rb"),std::fclose);assert(file);
        auto owner=ComponentProductSession::create(program("must fail"),4,4096,error,{},file.get());assert(owner);
        assert(!owner->execute(error) && error=="stdout write failed");
        assert(!owner->execute(error) && !owner->submit(1,error));assert(owner->close(error));
    }
    assert(std::filesystem::remove(path) && std::filesystem::remove(directory));
}
int main(){
    std::string error;assert(!native_write_stdout(nullptr,"",error));
    sessions();write_failure();
#if defined(__APPLE__)
    flush_failure();
#endif
    std::cout<<"typed stdout effects, exact bytes, borrowed streams and terminal I/O failures passed\n";
}
