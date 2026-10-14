#include "vj/component_cost_profile.hpp"
#include <cassert>
#include <memory>
#include <string>
#include <cstdlib>
#include <new>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/wait.h>
#endif

static thread_local int fail_after=-1;
void* operator new(std::size_t size){if(fail_after>=0 && fail_after--==0){fail_after=-1;throw std::bad_alloc{};}if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc{};}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}

using P=vj::engine::cpp::ComponentCostProfile;
static std::uint64_t time_value=0;
static std::uint64_t clock_value(){return time_value;}
int main(){
    using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
    File first(std::tmpfile(),std::fclose),second(std::tmpfile(),std::fclose);assert(first && second);
    P a(first.get(),clock_value),b(second.get(),clock_value);
    const std::string names[]{std::string("sample\"\0name",12),"child"};a.bind(names);b.bind({});
    for(int budget=0;budget<2;++budget){
        File file(std::tmpfile(),std::fclose);assert(file);P failed(file.get(),clock_value);
        fail_after=budget;bool rejected=false;try{failed.bind(names);}catch(const std::bad_alloc&){rejected=true;}fail_after=-1;assert(rejected);
        failed.bind(names);failed.close(); // Failed vector admission leaves a reusable unpublished owner.
    }
#if defined(__unix__) || defined(__APPLE__)
    const auto child=::fork();assert(child>=0);
    if(!child){std::set_terminate([]{std::_Exit(86);});P::Scope count(&a,P::Phase::Scalar,0);a.close();std::_Exit(0);}
    int status;assert(::waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==86);
#endif
    {
        P::Scope outer(&a,P::Phase::Dispatch);
        {
            P::FunctionTurn turn(&a);turn.select(0);time_value=10;
            const auto before=a.clock_reads();
            for(unsigned i=0;i<1024;++i){turn.select(0);P::Scope scalar(&a,P::Phase::Scalar,0);}
            assert(a.clock_reads()==before);
            {P::Scope call(&a,P::Phase::Call,0);time_value=30;}
            turn.select(1);time_value=40;
            {P::Scope gc(&a,P::Phase::Collection);time_value=50;}
            time_value=60;turn.select(0);
            // Independent profilers have distinct phase nesting and turn owners.
            {P::FunctionTurn empty(&b);P::Scope other(&b,P::Phase::OtherHost);time_value=70;}
        }
        time_value=80;
    }
    assert(a.counter(P::Phase::Dispatch).cpu_ns==70 && a.counter(P::Phase::Call).cpu_ns==0);
    assert(a.counter(P::Phase::Collection).cpu_ns==10 && b.counter(P::Phase::OtherHost).cpu_ns==10);
    assert(a.counter(P::Phase::Call).calls==1 && a.clock_reads()==8 && b.clock_reads()==2);
    a.close();a.close();b.close();
    {P::FunctionTurn closed(&a),absent(nullptr);closed.select(0);P::Scope disabled(&a,P::Phase::Call);time_value=90;}
    assert(a.clock_reads()==8 && a.counter(P::Phase::Call).calls==1);
    assert(std::fseek(first.get(),0,SEEK_SET)==0);char buffer[4096];const auto count=std::fread(buffer,1,sizeof(buffer),first.get());const std::string output(buffer,count);
    assert(output.find("\"clockReads\":8")!=std::string::npos);
    assert(output.find("\"collection\":{\"calls\":1,\"cpuNs\":10}")!=std::string::npos);
    assert(output.find("\"call\":{\"calls\":1,\"cpuNs\":null}")!=std::string::npos);
    assert(output.find("\"functionAndPhaseTimesOverlap\":true")!=std::string::npos);
    assert(output.find("\"performanceScoresExcluded\":true")!=std::string::npos);
    assert(output.find("\"nameHex\":\"73616d706c6522006e616d65\",\"scopes\":1025,\"cpuNs\":40,\"segments\":2")!=std::string::npos);
    assert(output.find("\"nameHex\":\"6368696c64\",\"scopes\":0,\"cpuNs\":30,\"segments\":1")!=std::string::npos);
    assert(std::fputc('x',first.get())!=EOF);
    File sampled_file(std::tmpfile(),std::fclose);assert(sampled_file);
    P sampled(sampled_file.get(),clock_value,1,17);sampled.bind(names);time_value=0;
    {
        P::Scope dispatch(&sampled,P::Phase::Dispatch);P::FunctionTurn turn(&sampled);turn.select(0);
        {P::Scope call(&sampled,P::Phase::Call);time_value=5;
            {P::Scope string(&sampled,P::Phase::StringHost);time_value=15;}
            time_value=20;}
    }
    assert(sampled.clock_reads()==4);
    assert(sampled.counter(P::Phase::Call).sampled_calls==1 && sampled.counter(P::Phase::Call).sampled_inclusive_cpu_ns==20);
    assert(sampled.counter(P::Phase::StringHost).sampled_calls==1 && sampled.counter(P::Phase::StringHost).sampled_inclusive_cpu_ns==10);
    assert(sampled.counter(P::Phase::Dispatch).sampled_calls==0);
    sampled.close();assert(std::fseek(sampled_file.get(),0,SEEK_SET)==0);
    const auto sampled_size=std::fread(buffer,1,sizeof(buffer),sampled_file.get());const std::string sampled_output(buffer,sampled_size);
    assert(sampled_output.find("\"schema\":\"vj-component-cost/v3\"")!=std::string::npos);
    assert(sampled_output.find("\"functionTimingEnabled\":false")!=std::string::npos);
    assert(sampled_output.find("\"sampledCalls\":1,\"sampledInclusiveCpuNs\":20")!=std::string::npos);
    File sparse_file(std::tmpfile(),std::fclose);assert(sparse_file);P sparse(sparse_file.get(),clock_value,64,17);sparse.bind(names);
    std::uint64_t state=17,expected=0;
    for(unsigned i=0;i<4096;++i){
        state^=state>>12;state^=state<<25;state^=state>>27;
        if(((state*UINT64_C(2685821657736338717))&63)==0)++expected;
        P::Scope scope(&sparse,P::Phase::Scalar,0);time_value+=5;
    }
    assert(expected>32 && expected<96);
    assert(sparse.counter(P::Phase::Scalar).calls==4096 && sparse.counter(P::Phase::Scalar).sampled_calls==expected);
    assert(sparse.counter(P::Phase::Scalar).sampled_inclusive_cpu_ns==5*expected && sparse.clock_reads()==2*expected);
    sparse.close();
    for(const auto period:{UINT64_C(3),UINT64_C(2097152)}){
        bool rejected=false;try{P invalid(sparse_file.get(),clock_value,period,17);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
    }
#if defined(__unix__) || defined(__APPLE__)
    const auto* old_path=std::getenv("VJ_COMPONENT_COST_PROFILE_FILE");
    const auto* old_period=std::getenv("VJ_COMPONENT_COST_SAMPLE_PERIOD");
    const bool had_path=old_path!=nullptr,had_period=old_period!=nullptr;
    const std::string saved_path=old_path?old_path:"",saved_period=old_period?old_period:"";
    char path[]="/tmp/vj-component-profile-XXXXXX";
    const auto fd=::mkstemp(path);assert(fd>=0 && ::close(fd)==0);
    assert(::setenv("VJ_COMPONENT_COST_PROFILE_FILE",path,1)==0);
    for(const char* invalid:{"","0","3","2097152","18446744073709551616","64x","-1"}){
        assert(::setenv("VJ_COMPONENT_COST_SAMPLE_PERIOD",invalid,1)==0);
        bool rejected=false;try{P native;}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
    }
    assert(::setenv("VJ_COMPONENT_COST_SAMPLE_PERIOD","64",1)==0);
    {P native;native.bind(names);P::Scope scope(&native,P::Phase::Scalar,0);}
    if(had_path)assert(::setenv("VJ_COMPONENT_COST_PROFILE_FILE",saved_path.c_str(),1)==0);else assert(::unsetenv("VJ_COMPONENT_COST_PROFILE_FILE")==0);
    if(had_period)assert(::setenv("VJ_COMPONENT_COST_SAMPLE_PERIOD",saved_period.c_str(),1)==0);else assert(::unsetenv("VJ_COMPONENT_COST_SAMPLE_PERIOD")==0);
    assert(::unlink(path)==0);
#endif
    bool rejected_seed=false;try{P invalid(sparse_file.get(),clock_value,1,0);}catch(const std::invalid_argument&){rejected_seed=true;}assert(rejected_seed);

}
