// Diagnostic-only thread accounting; never substitute this for a scored run.
#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>
#if defined(__APPLE__)
#include <libproc.h>
#include <mach/mach_time.h>
#include <mach/mach.h>
#include <sys/resource.h>

namespace {
// XNU bsd/sys/proc_info_private.h defines this flavor. The installed public SDK
// omits it. Runtime admission is mandatory; unsupported kernels fail explicitly.
// https://github.com/apple-oss-distributions/xnu/blob/main/bsd/sys/proc_info_private.h
constexpr int list_thread_ids=28;
constexpr std::size_t capacity=4096;
using Ids=std::array<std::uint64_t,capacity>;
bool enumerate(int pid,Ids& ids,std::size_t& count) {
    errno=0;
    const int bytes=proc_pidinfo(pid,list_thread_ids,0,ids.data(),sizeof(ids));
    if(bytes<=0 || bytes>=static_cast<int>(sizeof(ids)) || bytes%sizeof(std::uint64_t)) {
        std::fprintf(stderr,"Thread ID enumeration rejected: bytes=%d errno=%d\n",bytes,errno);
        return false;
    }
    count=static_cast<std::size_t>(bytes)/sizeof(std::uint64_t);
    std::sort(ids.begin(),ids.begin()+count);
    if(!ids[0] || std::adjacent_find(ids.begin(),ids.begin()+count)!=ids.begin()+count) {
        std::fprintf(stderr,"Thread ID enumeration has zero or duplicate IDs\n");return false;
    }
    return true;
}
bool same_process(const rusage_info_v0& a,const rusage_info_v0& b) {
    return a.ri_proc_start_abstime==b.ri_proc_start_abstime &&
        std::memcmp(a.ri_uuid,b.ri_uuid,sizeof(a.ri_uuid))==0 &&
        !a.ri_proc_exit_abstime && !b.ri_proc_exit_abstime;
}
void print_ids(const Ids& ids,std::size_t count) {
    for(std::size_t i=0;i<count;++i)std::printf("%s\"%llu\"",i ? "," : "",
        static_cast<unsigned long long>(ids[i]));
}
struct TaskName {
    mach_port_t port=MACH_PORT_NULL;
    ~TaskName() {if(port!=MACH_PORT_NULL)mach_port_deallocate(mach_task_self(),port);}
};
bool task_cpu(mach_port_t port,task_absolutetime_info_data_t& cpu) {
    mach_msg_type_number_t count=TASK_ABSOLUTETIME_INFO_COUNT;
    return task_info(port,TASK_ABSOLUTETIME_INFO,reinterpret_cast<task_info_t>(&cpu),&count)==KERN_SUCCESS && count==TASK_ABSOLUTETIME_INFO_COUNT;
}
struct Observation {
    proc_threadinfo info{};
    std::uint64_t begin=0,end=0;
    int bytes=0,error=0;
};
}
#endif
int main(int argc,char** argv) {
    if(argc!=2) {std::fprintf(stderr,"Expected one positive process ID\n");return 2;}
    unsigned parsed=0;const std::string_view argument=argv[1];
    const auto number=std::from_chars(argument.data(),argument.data()+argument.size(),parsed);
    if(number.ec!=std::errc{} || number.ptr!=argument.data()+argument.size() || !parsed ||
       parsed>static_cast<unsigned>(std::numeric_limits<int>::max()))return 2;
#if defined(__APPLE__)
    const int pid=static_cast<int>(parsed);const auto begin=mach_absolute_time();
    rusage_info_v0 before{},after{},port_identity{};
    if(proc_pid_rusage(pid,RUSAGE_INFO_V0,reinterpret_cast<rusage_info_t*>(&before)))return 1;
    TaskName task;
    if(task_name_for_pid(mach_task_self(),pid,&task.port)!=KERN_SUCCESS)return 1;
    if(proc_pid_rusage(pid,RUSAGE_INFO_V0,reinterpret_cast<rusage_info_t*>(&port_identity)) ||
       !same_process(before,port_identity))return 1;
    task_absolutetime_info_data_t cpu_before{},cpu_after{};
    const auto process_before_begin=mach_absolute_time();
    if(!task_cpu(task.port,cpu_before))return 1;
    const auto process_before_end=mach_absolute_time();
    Ids ids{},later{};std::size_t count=0,later_count=0;
    if(!enumerate(pid,ids,count))return 1;
    std::array<Observation,capacity> observations{};bool queries_complete=true;
    for(std::size_t i=0;i<count;++i) {
        auto& row=observations[i];row.begin=mach_absolute_time();errno=0;
        row.bytes=proc_pidinfo(pid,PROC_PIDTHREADID64INFO,ids[i],&row.info,sizeof(row.info));
        row.error=errno;row.end=mach_absolute_time();
        queries_complete &= row.bytes==static_cast<int>(sizeof(row.info));
    }
    if(!enumerate(pid,later,later_count))return 1;
    const auto process_after_begin=mach_absolute_time();
    if(!task_cpu(task.port,cpu_after))return 1;
    if(proc_pid_rusage(pid,RUSAGE_INFO_V0,reinterpret_cast<rusage_info_t*>(&after)) ||
       !same_process(before,after)) {
        std::fprintf(stderr,"Process changed or exited during thread observation\n");return 1;
    }
    const auto process_after_end=mach_absolute_time();
    mach_timebase_info_data_t timebase{};
    if(mach_timebase_info(&timebase)!=KERN_SUCCESS || !timebase.numer || !timebase.denom)return 1;
    const auto end=mach_absolute_time();
    const bool stable=count==later_count && std::equal(ids.begin(),ids.begin()+count,later.begin());
    std::printf("{\"schema\":\"darwin-thread-info/v3\",\"pid\":%d,\"processStartTicks\":\"%llu\","
        "\"snapshotBeginTicks\":\"%llu\",\"snapshotEndTicks\":\"%llu\",\"timebaseNumer\":%u,\"timebaseDenom\":%u,"
        "\"cpuUnit\":\"nanoseconds\",\"reportedCpuPrecisionNanoseconds\":1000,"
        "\"enumerationStable\":%s,\"queriesComplete\":%s,\"threadIdsBefore\":[",
        pid,static_cast<unsigned long long>(before.ri_proc_start_abstime),
        static_cast<unsigned long long>(begin),static_cast<unsigned long long>(end),
        timebase.numer,timebase.denom,stable ? "true" : "false",queries_complete ? "true" : "false");
    print_ids(ids,count);std::printf("],\"threadIdsAfter\":[");print_ids(later,later_count);
    // TASK_ABSOLUTETIME_INFO CPU fields use Mach ticks; thread CPU uses nanoseconds.
    // Outer process counters bracket every thread query in this invocation.
    std::printf("],\"processSnapshots\":[");
    const task_absolutetime_info_data_t* process_rows[]={&cpu_before,&cpu_after};
    const std::uint64_t process_begins[]={process_before_begin,process_after_begin};
    const std::uint64_t process_ends[]={process_before_end,process_after_end};
    for(std::size_t i=0;i<2;++i) {
        std::printf("%s{\"queryBeginTicks\":\"%llu\",\"queryEndTicks\":\"%llu\","
            "\"userTicks\":\"%llu\",\"systemTicks\":\"%llu\"}",i ? "," : "",
            static_cast<unsigned long long>(process_begins[i]),
            static_cast<unsigned long long>(process_ends[i]),
            static_cast<unsigned long long>(process_rows[i]->total_user),
            static_cast<unsigned long long>(process_rows[i]->total_system));
    }
    std::printf("],\"threads\":[");
    for(std::size_t i=0;i<count;++i) {
        const auto& row=observations[i];
        std::printf("%s{\"id\":\"%llu\",\"queryBeginTicks\":\"%llu\",\"queryEndTicks\":\"%llu\","
            "\"returnedBytes\":%d,\"errno\":%d,\"valid\":%s",i ? "," : "",
            static_cast<unsigned long long>(ids[i]),static_cast<unsigned long long>(row.begin),
            static_cast<unsigned long long>(row.end),row.bytes,row.error,row.bytes==static_cast<int>(sizeof(row.info)) ? "true" : "false");
        if(row.bytes==static_cast<int>(sizeof(row.info))) {
            std::printf(",\"userNanoseconds\":\"%llu\",\"systemNanoseconds\":\"%llu\",\"runState\":%d,\"nameHex\":\"",
                static_cast<unsigned long long>(row.info.pth_user_time),
                static_cast<unsigned long long>(row.info.pth_system_time),row.info.pth_run_state);
            for(unsigned char byte:row.info.pth_name) {if(!byte)break;std::printf("%02x",byte);}
            std::printf("\"");
        }
        std::printf("}");
    }
    std::printf("]}\n");
    if(std::fflush(stdout)!=0 || std::ferror(stdout))return 1;
    return queries_complete && stable ? 0 : 3;
#else
    std::fprintf(stderr,"Darwin thread accounting is unavailable on this platform\n");return 1;
#endif
}
