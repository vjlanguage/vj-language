#include "vj/component_product_session.hpp"
#include "support/component_json_program.hpp"
#include "support/component_http_program.hpp"
#include "vj/checked_executable_body_jobs.hpp"
#include "vj/component_runtime_generation.hpp"
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace vj::engine::cpp;
static thread_local int fail_after=-1;
void* operator new(std::size_t size){if(fail_after>=0 && fail_after--==0){fail_after=-1;throw std::bad_alloc{};}if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc{};}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
static std::shared_ptr<const CheckedComponentProgram> counter_program(){
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_VOID),
        fixture::node(IR_TYPE_FUNCTION,{0}),fixture::node(IR_TYPE_FUNCTION,{1}),fixture::node(IR_TYPE_FUNCTION,{0,0})},{2,3,4},error);assert(graph);
    CheckedProgramTables t;t.checked_types_=*graph;t.function_signatures_={*graph->identity(2),*graph->identity(3),*graph->identity(2),*graph->identity(2),*graph->identity(4)};
    t.function_results_={*graph->identity(0),*graph->identity(1),*graph->identity(0),*graph->identity(0),*graph->identity(0)};
    t.function_names_={"counter","initializeCounter","addTen","uninitializedRead","identity"};t.functions_.resize(5);
    t.global_types_={*graph->identity(0),*graph->identity(0)};t.globals_={{VJ_CPP_SCALAR_INT,0,{}},{VJ_CPP_SCALAR_INT,0,{}}};t.initializers_={1};
    auto& b=t.functions_[0];b.descriptor.value_count=3;b.descriptor.result_type=VJ_CPP_SCALAR_INT;
    b.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL,.result=0,.result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=1},
        {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.left=0,.right=1},
        {.opcode=VJ_CPP_OPCODE_STORE_GLOBAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_INT,.left=2}};
    b.blocks={{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    t.functions_[2]=b;t.functions_[2].instructions[1].immediate=10;
    auto& init=t.functions_[1];init.descriptor.value_count=1;init.descriptor.result_type=VJ_CPP_SCALAR_VOID;
    init.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=100},
        {.opcode=VJ_CPP_OPCODE_STORE_GLOBAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_INT,.left=0}};
    init.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    auto& bad=t.functions_[3];bad.descriptor.value_count=1;bad.descriptor.result_type=VJ_CPP_SCALAR_INT;
    bad.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL,.result=0,.result_type=VJ_CPP_SCALAR_INT,.local_slot=1}};
    bad.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& child=t.functions_[4];child.descriptor.value_count=1;child.descriptor.local_count=1;child.descriptor.result_type=VJ_CPP_SCALAR_INT;
    child.parameters={{0,VJ_CPP_SCALAR_INT,0}};child.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::cerr<<error<<'\n';assert(source);
    auto code=CheckedComponentProgram::freeze(source,4096,error);assert(code);
    assert(!code->root_liveness_materialized(0));
    assert(code->root_liveness(0,error));
    const auto first_root_build_millis=code->root_liveness_build_millis(0);
    assert(code->root_liveness_materialized(0));
    assert(first_root_build_millis>=0.0);
    assert(code->root_liveness(0,error));
    assert(code->root_liveness_build_millis(0)==first_root_build_millis);
    return code;
}
static std::uint64_t scalar(const ComponentProductResult& result){std::string error;auto value=result.scalar(error);assert(value && error.empty());return value->bits;}
struct ImageFallbackTrace { bool observed = false; };
static void record_image_fallback(void* context, const char* phase, double) {
    auto* trace = static_cast<ImageFallbackTrace*>(context);
    if (trace && phase && std::string_view(phase) == "cpp.component-native-image.fallback") trace->observed = true;
}
static void invalid_native_image_falls_back_to_checked_owner() {
    std::string error;
    ComponentNativeImage invalid;
    invalid.emitter_version = ComponentNativeImage::format_version + 1;
    ImageFallbackTrace trace;
    auto runtime = ComponentJobRuntime::create(counter_program(), 64, 4096, error, {}, stdout, {},
        record_image_fallback, &trace, false, std::make_shared<const ComponentNativeImage>(invalid));
    assert(runtime && error.empty() && trace.observed);
    runtime.reset();
}
static void inflight_generation_invalidation(){
    CheckedExecutableBodyJobRegistry registry;
    CheckedPackageId package{}; package.digest[0]=31;
    std::array<std::uint8_t,32> generation{}; generation[0]=41;
    std::string error; assert(registry.register_generation(package,generation,error));
    CheckedBodyRequest request{}; request.package=package; request.package_generation=generation;
    request.function.package=package; request.function.symbol=9; request.body_fingerprint[0]=51;
    std::mutex gate; std::condition_variable entered_cv; bool entered=false; bool release=false;
    const auto old_lower=[&](const CheckedBodyRequest&){
        { std::lock_guard lock(gate); entered=true; }
        entered_cv.notify_one();
        std::unique_lock lock(gate);
        entered_cv.wait(lock,[&]{ return release; });
        return CheckedExecutableBodyJobRegistry::Result{
            std::make_shared<const CheckedFunctionTables>(),{},false,{}};
    };
    assert(registry.register_lowerer(request.function,generation,old_lower,error));
    CheckedExecutableBodyJobRegistry::Result old_result;
    std::thread worker([&]{ old_result=registry.request(request); });
    {
        std::unique_lock lock(gate);
        entered_cv.wait(lock,[&]{ return entered; });
    }
    auto next_generation=generation; next_generation[0]=42;
    assert(registry.register_generation(package,next_generation,error));
    { std::lock_guard lock(gate); release=true; }
    entered_cv.notify_one(); worker.join();
    assert(old_result.stale_generation && !old_result.succeeded());
    assert(!registry.published_body(request.function));

    request.package_generation=next_generation;
    const auto new_lower=[](const CheckedBodyRequest&){
        return CheckedExecutableBodyJobRegistry::Result{
            std::make_shared<const CheckedFunctionTables>(),{},false,{}};
    };
    assert(registry.register_lowerer(request.function,next_generation,new_lower,error));
    const auto fresh=registry.request(request);
    assert(fresh.succeeded() && !fresh.stale_generation);
    assert(registry.published_body(request.function));
}
static void reject_orphan_deferred_body() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned(
        {fixture::node(IR_TYPE_I64), fixture::node(IR_TYPE_FUNCTION, {0})}, {1}, error);
    assert(graph);
    CheckedProgramTables tables;
    tables.checked_types_ = *graph;
    tables.function_signatures_ = {*graph->identity(1)};
    tables.function_results_ = {*graph->identity(0)};
    tables.function_names_ = {"orphanDeferred"};
    tables.functions_.resize(1);
    tables.functions_[0].descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
    tables.functions_[0].descriptor.value_count = 1;
    tables.functions_[0].descriptor.result_type = VJ_CPP_SCALAR_INT;
    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
    assert(source && error.empty());
    error.clear();
    auto component = CheckedComponentProgram::freeze(source, 4096, error);
    assert(!component);
    assert(error == "component deferred body has no authenticated source or package owner");
}
static void http_generation_handoff() {
    constexpr unsigned port = 39587;
    std::string error;
    auto old_session = ComponentProductSession::create(
        test::component_http_program({}, 200, true, false, false, port), 256, 4096, error);
    auto new_session = ComponentProductSession::create(
        test::component_http_program({}, 201, true, false, false, port), 256, 4096, error);
    assert(old_session && new_session);
    ComponentRuntimeGenerationOwner generations;
    ComponentRuntimeGenerationOwner::Retired retired;
    assert(generations.publish(old_session->runtime(), retired, error));
    HostLoop loop;
    auto old_coordinator = ComponentHttpJobCoordinator::create(generations, loop, error);
    assert(old_coordinator);
    std::string hook_error;
    old_coordinator->set_request_admitted_hook([&] {
        if (!old_coordinator->begin_drain(hook_error)) std::abort();
    });
    assert(old_coordinator->start(0, error));
    assert(old_coordinator->state() == ComponentHttpJobCoordinator::State::Open);
    assert(old_coordinator->port() == port);
    std::unique_ptr<ComponentHttpJobCoordinator> new_coordinator;
    std::atomic<bool> new_ready{false};
    loop.retain_work(); // keep the owner loop alive across the handoff callback
    std::thread client([&] {
        auto request = [&](const char* expected_status) {
            const int fd = ::socket(AF_INET, SOCK_STREAM, 0); assert(fd >= 0);
            timeval timeout{5, 0};
            assert(::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0);
            sockaddr_in address{}; address.sin_family = AF_INET;
            address.sin_port = htons(port); address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            assert(::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
            const char message[] = "GET / HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n";
            const auto sent = ::send(fd, message, sizeof(message) - 1, 0);
            assert(sent == static_cast<ssize_t>(sizeof(message) - 1));
            std::string response; char buffer[1024];
            for (;;) {
                const auto count = ::recv(fd, buffer, sizeof(buffer), 0);
                if (count <= 0) break;
                response.append(buffer, static_cast<std::size_t>(count));
                if (response.find(expected_status) != std::string::npos) break;
            }
            ::close(fd);
            assert(response.find(expected_status) != std::string::npos);
        };
        request("HTTP/1.1 200");
        loop.post([&] {
            assert(old_coordinator->state() == ComponentHttpJobCoordinator::State::Closed);
            assert(generations.publish(new_session->runtime(), retired, error));
            new_coordinator = ComponentHttpJobCoordinator::create(generations, loop, error);
            assert(new_coordinator && new_coordinator->start(0, error));
            assert(new_coordinator->port() == port);
            new_ready.store(true, std::memory_order_release);
        });
        while (!new_ready.load(std::memory_order_acquire)) std::this_thread::yield();
        request("HTTP/1.1 201");
        loop.post([&] {
            assert(new_coordinator->begin_drain(error));
            loop.release_work();
        });
    });
    assert(old_coordinator->run(error));
    client.join();
    assert(old_coordinator->state() == ComponentHttpJobCoordinator::State::Closed);
    assert(new_coordinator && new_coordinator->state() == ComponentHttpJobCoordinator::State::Closed);
}
int main(){
    std::string error;auto code=counter_program();
    invalid_native_image_falls_back_to_checked_owner();
    inflight_generation_invalidation();
    reject_orphan_deferred_body();
    http_generation_handoff();
    // The five historical mechanisms are one coordinated owner now.  Prove
    // their lifecycle on the same immutable checked program before exercising
    // the product session: interpreter availability, eager package code,
    // feedback promotion, asynchronous JIT publication, and a guarded trace
    // plan must not create separate program or value owners.
    auto eager_code=ComponentBaselineCode::compile(code,error,nullptr,nullptr,true);
    assert(eager_code && eager_code->program().get()==code.get());
    auto tiers=ComponentExecutionTiers::create(code,eager_code,error,nullptr,nullptr,true);
    assert(tiers && tiers->program().get()==code.get());
    assert(tiers->has(ComponentExecutionTiers::Kind::TypedSlotInterpreter));
    assert(tiers->has(ComponentExecutionTiers::Kind::NativeBaseline));
    assert(tiers->has(ComponentExecutionTiers::Kind::AotPackage));
    assert(tiers->aot_package());
    // An authenticated AOT package publishes its immutable native image as
    // the optimized tier immediately.  This is the same checked-program
    // owner as the typed-slot and baseline tiers, so a pre-promotion absence
    // assertion would contradict the coordinated tier contract.
    assert(tiers->has(ComponentExecutionTiers::Kind::NativeOptimized));
    std::string tier_error;
    assert(!tiers->prepare_trace(3, tier_error));
    assert(!tier_error.empty());
    tier_error.clear();
    auto ordinary_tiers = ComponentExecutionTiers::create(code, eager_code, tier_error);
    assert(ordinary_tiers && tier_error.empty());
    tier_error.clear();
    assert(!ordinary_tiers->prepare_native_optimized(tier_error));
    assert(!tier_error.empty() && !ordinary_tiers->has(ComponentExecutionTiers::Kind::NativeOptimized));
    tiers->enable_native_promotion();
    for(std::uint32_t index=0;index<ComponentExecutionTiers::native_promotion_threshold;++index)
        assert(!tiers->promote_native_for_invocation(4));
    assert(tiers->promote_native_for_invocation(4));
    // Feedback must continue past baseline promotion.  Otherwise the JIT and
    // trace thresholds can never be reached by a real execution stream.
    for(std::uint32_t index = ComponentExecutionTiers::native_promotion_threshold + 1;
        index < ComponentExecutionTiers::jit_promotion_threshold; ++index)
        assert(tiers->promote_native_for_invocation(4));
    assert(tiers->jit_candidate(4));
    for(std::uint32_t index = ComponentExecutionTiers::jit_promotion_threshold;
        index < ComponentExecutionTiers::trace_promotion_threshold; ++index)
        assert(tiers->promote_native_for_invocation(4));
    // The threshold must be observable through the same feedback state that
    // the frame uses; construction itself remains an explicit tier action in
    // this lifecycle fixture.
    assert(tiers->jit_candidate(4));
    assert(tiers->prepare_trace(4,error));
    assert(tiers->trace_for(4));
    assert(tiers->prepare_native_optimized(error));
    assert(tiers->has(ComponentExecutionTiers::Kind::NativeOptimized));
    assert(tiers->prepare_trace(4,error));
    assert(tiers->has(ComponentExecutionTiers::Kind::TraceSpecialized));
    const auto trace_plan = tiers->trace_for(4);
    assert(trace_plan && trace_plan->specialized_operations());
    const bool jit_ready=tiers->prepare_jit(4,error);
    if(!jit_ready){
        for(unsigned attempt=0;attempt<100 && !tiers->has(ComponentExecutionTiers::Kind::TieredJit);++attempt)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(tiers->has(ComponentExecutionTiers::Kind::TieredJit));
    assert(tiers->jit_for(4));
    // A shared catalog is not proof that every function has been materialized.
    // The second function must be published only after its own compilation.
    assert(!tiers->jit_for(0));
    assert(tiers->prepare_jit(0,error));
    assert(tiers->jit_for(0));
    // Replacing the checked generation retires the old tier owner. A frame
    // that still pins it can keep using the typed-slot fallback, but no old
    // native/JIT/trace publication or feedback promotion may survive.
    tiers->retire();
    assert(tiers->retired());
    assert(tiers->has(ComponentExecutionTiers::Kind::TypedSlotInterpreter));
    assert(!tiers->has(ComponentExecutionTiers::Kind::NativeBaseline));
    assert(!tiers->has(ComponentExecutionTiers::Kind::TieredJit));
    assert(!tiers->has(ComponentExecutionTiers::Kind::TraceSpecialized));
    assert(!tiers->promote_native_for_invocation(4));
    tier_error.clear();
    assert(!tiers->prepare_trace(4, tier_error) && !tier_error.empty());
    assert(!ComponentProductSession::create(code,64,4096,error,{static_cast<SqliteStorageProfile>(999),100}));
    assert(!ComponentProductSession::create(code,64,4096,error,{SqliteStorageProfile::RollbackFull,-1}));
    auto a=ComponentProductSession::create(code,64,4096,error),b=ComponentProductSession::create(code,64,4096,error);assert(a && b);
    // A product owner publishes complete runtime generations, not individual
    // heaps or tier pointers. Existing requests pin the old generation; new
    // requests acquire the replacement, and retirement waits for the old
    // lease to drain before its runtime can be reclaimed.
    ComponentRuntimeGenerationOwner generations;
    ComponentRuntimeGenerationOwner::Retired retired_generation;
    assert(generations.publish(a->runtime(),retired_generation,error));
    auto old_lease=generations.acquire(error);assert(old_lease && old_lease.epoch()==1);
    assert(generations.publish(b->runtime(),retired_generation,error));
    assert(retired_generation && retired_generation.epoch==1 && old_lease.runtime()->tiers()->retired());
    auto new_lease=generations.acquire(error);assert(new_lease && new_lease.epoch()==2 && new_lease.runtime()==b->runtime());
    error.clear();assert(!generations.wait_drained(retired_generation,std::chrono::milliseconds(1),error));
    old_lease.reset();error.clear();assert(generations.wait_drained(retired_generation,std::chrono::milliseconds(50),error));
    new_lease.reset();
    assert(!a->submit(0,error));
    std::thread foreign([&]{std::string detail;assert(!a->execute(detail) && !a->close(detail));});foreign.join();
    auto first=a->execute(error);assert(first && scalar(*first)==101);assert(!a->execute(error));
    for(unsigned invalid:{1u,4u,99u})assert(!a->submit(invalid,error));
    auto second=b->execute(error);assert(second && scalar(*second)==101);
    for(unsigned i=0;i<24;++i){auto left=a->submit(2,error),right=b->submit(0,error);assert(left && right && scalar(*left)==111+10*i && scalar(*right)==102+i);}
    assert(scalar(*first)==101 && scalar(*second)==101);
    assert(!a->submit(3,error) && !error.empty());assert(!a->submit(0,error));
    assert(a->close(error) && a->close(error) && b->close(error));assert(scalar(*first)==101);assert(!b->submit(0,error));
    // One retained output plus the next input/array/output fits four entries.
    // Retaining the entire prior activation would keep three prior entries.
    auto json=ComponentProductSession::create(fixture::program("[1,true,null]"),4,4096,error);assert(json);
    auto retained=json->execute(error); assert(retained && retained->type()->kind==IR_TYPE_STRING);
    for(unsigned i=0;i<32;++i)assert(json->submit(0,error));
    assert(json->close(error));
    assert(retained->string(error)=="[1,true,null]");
    auto boolean=ComponentProductSession::create(fixture::program("null",0,true),32,4096,error);assert(boolean);
    auto truth=boolean->execute(error);assert(truth && scalar(*truth)==1 && boolean->close(error));
    {
        auto http=ComponentProductSession::create(test::component_http_program(),256,4096,error);assert(http);
        auto root=http->execute(error);assert(root && scalar(*root)==0);
        for(unsigned i=0;i<24;++i){assert(!http->submit(1,error));auto next=http->submit(0,error);assert(next && scalar(*next)==0);}
        assert(http->close(error));
    }
    for(int budget=0;budget<64;++budget){
        auto owner=ComponentProductSession::create(test::component_http_program(),256,4096,error);assert(owner);
        fail_after=budget;try{(void)owner->execute(error);}catch(const std::bad_alloc&){}fail_after=-1;
        assert(owner->close(error));
    }
    std::cout<<"typed product sessions, initialization, interleaved roots, terminal failure and retained managed results passed\n";
}
