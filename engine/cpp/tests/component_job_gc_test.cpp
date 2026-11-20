#include "vj/component_job_frames.hpp"
#include "vj/value_store.hpp"
#include "vj/component_job_runtime.hpp"
#include "vj/checked_program_artifact.hpp"
#include <bit>
#include <chrono>
#include "support/require.hpp"
#include <cstdlib>
#include <new>
#include <cstdio>
#include <memory>
#include <thread>
using namespace vj::engine::cpp;
thread_local bool allocation_disabled=false;
void* operator new(std::size_t bytes){if(allocation_disabled)throw std::bad_alloc{};if(auto* p=std::malloc(bytes?bytes:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t bytes){return ::operator new(bytes);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
static bool await_test_baseline(const std::shared_ptr<const ComponentExecutionTiers>& tiers,
                                std::string& error) {
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    do {
        if(tiers->prepare_native_baseline(error))return true;
        if(!error.empty())return false;
        std::this_thread::yield();
    } while(std::chrono::steady_clock::now()<deadline);
    error="baseline publication did not complete before the test deadline";
    return false;
}
static CheckedTypeNode node(IRTypeKind kind,std::vector<std::uint32_t> children={}){CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());return n;}
static void check_roots(bool native, std::uint32_t function){
    std::string error;auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_FUNCTION,{0,0})},{1},error);VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;tables.function_signatures_={*graph->identity(1)};tables.function_results_={*graph->identity(0)};tables.checked_types_=std::move(*graph);tables.function_names_={"identity"};tables.functions_.resize(1);
    auto& body=tables.functions_[0];body.descriptor.value_count=1;body.descriptor.local_count=1;body.descriptor.result_type=VJ_CPP_SCALAR_STRING;body.parameters={{0,VJ_CPP_SCALAR_STRING,0}};
    body.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_STRING}}};
    body.cleanup_regions={{0,0,0},{1,0,0}};
    tables.function_signatures_.push_back(tables.function_signatures_[0]);tables.function_results_.push_back(tables.function_results_[0]);tables.function_names_.push_back("caller");tables.functions_.resize(2);
    auto& caller=tables.functions_[1];caller.descriptor.value_count=3;caller.descriptor.local_count=1;caller.descriptor.result_type=VJ_CPP_SCALAR_STRING;caller.parameters={{0,VJ_CPP_SCALAR_STRING,0}};
    caller.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_STRING,.left=1,.call_argument_count=1}};
    caller.call_arguments={{0}};caller.blocks={{.id=0,.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1}},
        {.id=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_STRING}}};
    caller.cleanup_regions={{0,1,0},{1,1,0}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);VJ_TEST_REQUIRE(source);auto program=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(program);
    VJ_TEST_REQUIRE(program->ensure_function_plan(0,error));
    VJ_TEST_REQUIRE(program->ensure_function_plan(1,error));
    auto store=std::make_shared<ValueStore>();auto live=store->make_string("live",error),dead=store->make_string("dead",error);VJ_TEST_REQUIRE(live&&dead);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{store->arena_id(),2,store,+[](void* context,const CheckedValueLayouts&,std::uint32_t,VjValue v,std::string& e){return v.tag==VJ_VALUE_FUNCTION_ID || static_cast<ValueStore*>(context)->string_view(v,e).has_value();}});
    std::unique_ptr<std::FILE, decltype(&std::fclose)> output(std::tmpfile(), &std::fclose);
    VJ_TEST_REQUIRE(output);
    auto profile = std::make_unique<ComponentCostProfile>(output.get(), +[]() -> std::uint64_t { return 0; });
    profile->bind(source->function_names());
    ComponentJobFrames job(program->shapes(),refs,4096,128,65536,profile.get());
    auto frame=job.push(program->functions()[function].executable->frame,error);VJ_TEST_REQUIRE(frame);
    const std::uint64_t live_words[]{live->payload};VJ_TEST_REQUIRE(job.publish(*frame,0,live_words,error));
    std::shared_ptr<const ComponentExecutionTiers> tiers;
#ifdef VJ_CPP_COMPONENT_BASELINE
    if (native) {
        auto code=ComponentBaselineCode::compile(program,error);VJ_TEST_REQUIRE(code);
        tiers=ComponentExecutionTiers::create(program,code,error);
        VJ_TEST_REQUIRE(tiers);
        tiers->enable_native_promotion();
        for (std::uint32_t target=0;target<program->functions().size();++target)
            for (std::uint32_t invocation=0;invocation<=ComponentExecutionTiers::native_promotion_threshold;++invocation)
                VJ_TEST_REQUIRE(tiers->promote_native_for_invocation(target)==
                    (invocation==ComponentExecutionTiers::native_promotion_threshold));
    }
#else
    VJ_TEST_REQUIRE(!native);
#endif
    VJ_TEST_REQUIRE(job.bind_execution(*frame,program,function,error,tiers));

    auto roots=job.root_source();
    auto collect=[&]{
        ComponentJobFrames::CollectionLease lease(job);
        std::vector<VjValue> reachable;
        reachable.reserve(16);
        VJ_TEST_REQUIRE(store->trace_root_sources(&roots,reachable,error));
        VJ_TEST_REQUIRE(store->prepare_collection(error));
        VJ_TEST_REQUIRE(store->sweep_traced(reachable));
    };
    collect();VJ_TEST_REQUIRE(store->string_view(*live,error));VJ_TEST_REQUIRE(!store->string_view(*dead,error));
    auto step=job.advance(*frame,32,error);
    if(!step)std::fprintf(stderr,"GC frame advance failed (function=%u, native=%u): %s\n",
        function,native?1u:0u,error.c_str());
    VJ_TEST_REQUIRE(step);
    if (!native && function==1) VJ_TEST_REQUIRE(step->action==ComponentJobFrames::Action::ManagedCall);
    if (step->action==ComponentJobFrames::Action::ManagedCall) {
        VJ_TEST_REQUIRE(function==1 && step->managed_call);
        VJ_TEST_REQUIRE(step->managed_call->target_function<program->functions().size());
        const auto index=step->managed_call->direct_site;
        VJ_TEST_REQUIRE(index<program->direct_sites().size());
        auto child=job.enter_admitted_call(*frame,program->direct_sites()[index].site,
            program->functions()[step->managed_call->target_function].executable->target,error);
        if (!child) std::fprintf(stderr,"GC call admission: %s\n",error.c_str());
        VJ_TEST_REQUIRE(child);
        collect();VJ_TEST_REQUIRE(store->string_view(*live,error));
        auto returned=job.advance(*child,32,error);
        VJ_TEST_REQUIRE(returned && returned->action==ComponentJobFrames::Action::Return);
        collect();VJ_TEST_REQUIRE(store->string_view(*live,error));
        VJ_TEST_REQUIRE(job.finish_call(*child,returned->result,error));
        step=job.advance(*frame,32,error);
    }
    VJ_TEST_REQUIRE(step&&step->action==ComponentJobFrames::Action::Return);
    const auto result=function==0 ? 0u : 2u;
    VJ_TEST_REQUIRE(job.with_value(*frame,result,[&](auto words){return words.size()==1 && words[0]==live->payload;},error));
    collect();VJ_TEST_REQUIRE(store->string_view(*live,error));
    VJ_TEST_REQUIRE((profile->counter(ComponentCostProfile::Phase::Native).calls>0)==native);
    // A cleanup continuation can outlive the ordinary terminal cursor. Enter
    // the authenticated unwind state before collection and verify that the
    // conservative frame bridge keeps the managed result rooted until the
    // region is explicitly completed.
    const auto cleanup_body_block=function==0 ? 0u : 1u;
    ComponentCleanupStack::Region cleanup_region{0,function,cleanup_body_block,0,false};
    VJ_TEST_REQUIRE(job.register_cleanup(*frame,cleanup_region,error));
    ComponentCleanupStack::Region nested_cleanup{1,function,cleanup_body_block,0,false};
    VJ_TEST_REQUIRE(job.register_cleanup(*frame,nested_cleanup,error));
    const auto active=job.begin_cleanup(*frame,error);
    VJ_TEST_REQUIRE(active && active->identity==1 && active->body_function==function);
    const auto cursor=job.cleanup_cursor(*frame,error);
    VJ_TEST_REQUIRE(cursor && cursor->site_identity==active->identity &&
        cursor->registration==active->registration && cursor->body_block==active->body_block &&
        cursor->parent_block==active->parent_block);
    VJ_TEST_REQUIRE(!job.cleanup_retirement_ready(*frame,error));
    collect();VJ_TEST_REQUIRE(store->string_view(*live,error));
    VJ_TEST_REQUIRE(!job.complete_cleanup(*frame,active->identity,active->registration+1,error));
    VJ_TEST_REQUIRE(!job.pop(*frame,error));
    const auto cleanup_step=job.advance(*frame,32,error);
    VJ_TEST_REQUIRE(cleanup_step && cleanup_step->action==ComponentJobFrames::Action::Continue);
    const auto next_cursor=job.cleanup_cursor(*frame,error);
    VJ_TEST_REQUIRE(next_cursor && next_cursor->site_identity==0 && next_cursor->parent_block==0);
    VJ_TEST_REQUIRE(!job.complete_cleanup(*frame,active->identity,active->registration,error));
    const auto final_cleanup_step=job.advance(*frame,32,error);
    VJ_TEST_REQUIRE(final_cleanup_step && final_cleanup_step->action==ComponentJobFrames::Action::Continue);
    VJ_TEST_REQUIRE(!job.cleanup_cursor(*frame,error));
    VJ_TEST_REQUIRE(!job.complete_cleanup(*frame,0,0,error));
    VJ_TEST_REQUIRE(job.pop(*frame,error));collect();VJ_TEST_REQUIRE(!store->string_view(*live,error));
}

#ifdef VJ_CPP_COMPONENT_BASELINE
static std::shared_ptr<const CheckedComponentProgram> continuation_program() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING), node(IR_TYPE_I64),
        node(IR_TYPE_F64), node(IR_TYPE_FUNCTION, {0, 0}), node(IR_TYPE_VOID),
        node(IR_TYPE_FUNCTION, {4})}, {0, 1, 2, 3, 4, 5}, error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;
    tables.checked_types_ = *graph;
    tables.function_signatures_ = {*graph->identity(5), *graph->identity(3), *graph->identity(3)};
    tables.function_results_ = {*graph->identity(4), *graph->identity(0), *graph->identity(0)};
    tables.function_names_ = {"main", "identity", "rootedContinuation"};
    tables.functions_.resize(3);
    auto& entry = tables.functions_[0];
    entry.descriptor.result_type = VJ_CPP_SCALAR_VOID;
    entry.blocks = {{.terminator = {.kind = VJ_CPP_TERMINATOR_RETURN,
        .value = UINT32_MAX, .result_type = VJ_CPP_SCALAR_VOID}}};
    auto& identity = tables.functions_[1];
    identity.descriptor.value_count = 1;
    identity.descriptor.local_count = 1;
    identity.descriptor.result_type = VJ_CPP_SCALAR_STRING;
    identity.parameters = {{0, VJ_CPP_SCALAR_STRING, 0}};
    identity.blocks = {{.terminator = {.kind = VJ_CPP_TERMINATOR_RETURN,
        .value = 0, .result_type = VJ_CPP_SCALAR_STRING}}};
    auto& body = tables.functions_[2];
    body.descriptor.value_count = 7;
    body.descriptor.local_count = 1;
    body.descriptor.result_type = VJ_CPP_SCALAR_STRING;
    body.parameters = {{0, VJ_CPP_SCALAR_STRING, 0}};
    body.instructions = {
        {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 1, .result_type = VJ_CPP_SCALAR_INT, .immediate = 7},
        {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 2, .result_type = VJ_CPP_SCALAR_INT, .immediate = 6},
        {.opcode = VJ_CPP_OPCODE_MULTIPLY_INT, .result = 3, .result_type = VJ_CPP_SCALAR_INT, .left = 1, .right = 2},
        {.opcode = VJ_CPP_OPCODE_FUNCTION_ID, .result = 4, .result_type = VJ_CPP_SCALAR_FUNCTION, .immediate = 1, .target_function = 1},
        {.opcode = VJ_CPP_OPCODE_INT_TO_FLOAT, .result = 5, .result_type = VJ_CPP_SCALAR_FLOAT, .left = 3},
        {.opcode = VJ_CPP_OPCODE_CALL_DIRECT, .result = 6, .result_type = VJ_CPP_SCALAR_STRING,
            .left = 4, .target_function = 1, .call_argument_count = 1}};
    body.call_arguments = {{0}};
    body.blocks = {{.instruction_count = 6, .terminator = {.kind = VJ_CPP_TERMINATOR_RETURN,
        .value = 6, .result_type = VJ_CPP_SCALAR_STRING}}};
    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
    if (!source) std::fprintf(stderr, "GC continuation source: %s\n", error.c_str());
    VJ_TEST_REQUIRE(source);
    auto program = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(program);
    return program;
}

static void check_continuation(unsigned lane, bool artifact, bool retire_code) {
    std::string error;
    auto program = continuation_program();
    std::shared_ptr<const ComponentNativeImage> image;
    if (artifact) {
        std::optional<ComponentNativeImage> emitted;
        if (lane == 4) {
            emitted = ComponentBaselineCode::emit_image(program, error);
            VJ_TEST_REQUIRE(emitted);
        }
        CheckedProgramArtifact::Digest producer{};
        producer[0] = 91;
        auto bytes = CheckedProgramArtifact::encode(*program, "rootedContinuation.vj", producer,
            {}, error, lane == 4, emitted ? &*emitted : nullptr);
        VJ_TEST_REQUIRE(bytes);
        auto restored = CheckedProgramArtifact::decode(*bytes, producer, {}, error);
        VJ_TEST_REQUIRE(restored && restored->component && restored->aot_package == (lane == 4));
        VJ_TEST_REQUIRE(bool(restored->native_image) == (lane == 4));
        program = restored->component;
        image = restored->native_image;
    }
    auto runtime = ComponentJobRuntime::create(program, 8, 4096, error, {}, stdout,
        {}, nullptr, nullptr, lane == 4, image);
    if (!runtime) std::fprintf(stderr, "GC continuation runtime: %s\n", error.c_str());
    VJ_TEST_REQUIRE(runtime);
    const auto tiers = runtime->tiers();
    if (lane != 0) {
        if (lane != 4) VJ_TEST_REQUIRE(await_test_baseline(tiers,error));
        tiers->enable_native_promotion();
        if (lane != 4) {
            const auto threshold = lane == 3 ? ComponentExecutionTiers::trace_promotion_threshold :
                (lane == 2 ? ComponentExecutionTiers::jit_promotion_threshold :
                             ComponentExecutionTiers::native_promotion_threshold);
            for (unsigned function = 1; function < 3; ++function)
                for (unsigned n = 0; n <= threshold; ++n)
                    (void)tiers->promote_native_for_invocation(function);
        }
        if (lane == 2) VJ_TEST_REQUIRE(tiers->prepare_jit(2, error));
        if (lane == 3) {
            VJ_TEST_REQUIRE(tiers->prepare_trace(2, error));
            VJ_TEST_REQUIRE(tiers->trace_for(2)->first_instruction() == 0 &&
                tiers->trace_for(2)->instruction_count() == 3);
        }
        if (lane == 4) VJ_TEST_REQUIRE(image && tiers->native_optimized());
    }
    auto live = runtime->heap()->make_string(*program->shapes()->graph().identity(0), "continuation payload", error);
    auto dead = runtime->heap()->make_string(*program->shapes()->graph().identity(0), "unreachable", error);
    VJ_TEST_REQUIRE(live && dead && program->ensure_function_plan(2, error));
    std::unique_ptr<std::FILE, decltype(&std::fclose)> output(std::tmpfile(), &std::fclose);
    VJ_TEST_REQUIRE(output);
    auto profile = std::make_unique<ComponentCostProfile>(output.get(), +[]() -> std::uint64_t { return 0; });
    profile->bind(program->source()->function_names());
    ComponentJobFrames job(program->shapes(), runtime->references(), 4096, 128, 65536, profile.get());
    auto frame = job.push(program->functions()[2].executable->frame, error);
    const std::uint64_t input[]{live->payload};
    VJ_TEST_REQUIRE(frame && job.publish(*frame, 0, input, error));
    VJ_TEST_REQUIRE(job.bind_execution(*frame, program, 2, error, tiers));
    VJ_TEST_REQUIRE(job.bind_operations(runtime->operations(), error));
    auto roots = job.root_source();
    unsigned collections = 0;
    const auto collect = [&] {
        ComponentJobFrames::CollectionLease lease(job);
        VJ_TEST_REQUIRE(runtime->heap()->collect(&roots, error));
        ++collections;
    };
    const auto retained = [&] {
        VJ_TEST_REQUIRE(runtime->heap()->string(*live, error) == "continuation payload");
    };
    collect(); retained();
    VJ_TEST_REQUIRE(!runtime->heap()->string(*dead, error));
    auto step = job.advance(*frame, 3, error);
    VJ_TEST_REQUIRE(step && step->action == ComponentJobFrames::Action::Yield &&
        step->steps == 3 && step->instruction == 3);
    collect(); retained();
    VJ_TEST_REQUIRE(job.with_value(*frame, 3, [](auto words) { return words.size() == 1 && words[0] == 42; }, error));
    const auto native_before_retirement = profile->counter(ComponentCostProfile::Phase::Native).calls;
    VJ_TEST_REQUIRE((native_before_retirement > 0) == (lane != 0));
    if (retire_code) {
        tiers->retire();
        VJ_TEST_REQUIRE(tiers->retired() && !tiers->native_for_progress(2));
    }
    // The same cursor must cross the reference-producing neighbor and the
    // unsupported conversion without replaying its committed scalar prefix.
    for (unsigned instruction = 4; instruction <= 5; ++instruction) {
        step = job.advance(*frame, 1, error);
        VJ_TEST_REQUIRE(step && step->action == ComponentJobFrames::Action::Yield &&
            step->steps == 1 && step->instruction == instruction);
        if (instruction == 5)
            VJ_TEST_REQUIRE(job.with_value(*frame, 5, [](auto words) {
                return words.size() == 1 && std::bit_cast<double>(words[0]) == 42.0;
            }, error));
        collect(); retained();
    }
    step = job.advance(*frame, 32, error);
    VJ_TEST_REQUIRE(step);
    const bool managed_child = step->action == ComponentJobFrames::Action::ManagedCall;
    VJ_TEST_REQUIRE(managed_child == (lane == 0 || retire_code));
    if (managed_child) {
        VJ_TEST_REQUIRE(step->managed_call && step->managed_call->target_function < program->functions().size());
        // Match the scheduler's reached managed-call admission before using
        // its lazily published target; a cold callee is not a bad program.
        VJ_TEST_REQUIRE(program->ensure_function_plan(step->managed_call->target_function, error));
        const auto& target = program->functions()[step->managed_call->target_function].executable;
        VJ_TEST_REQUIRE(target && target->target);
        const auto index = step->managed_call->direct_site;
        VJ_TEST_REQUIRE(index < program->direct_sites().size());
        auto child = job.enter_admitted_call(*frame, program->direct_sites()[index].site,
            target->target, error);
        VJ_TEST_REQUIRE(child);
        collect(); retained();
        auto returned = job.advance(*child, 32, error);
        VJ_TEST_REQUIRE(returned && returned->action == ComponentJobFrames::Action::Return);
        collect(); retained();
        VJ_TEST_REQUIRE(job.finish_call(*child, returned->result, error));
        step = job.advance(*frame, 32, error);
    }
    VJ_TEST_REQUIRE(step && step->action == ComponentJobFrames::Action::Return);
    VJ_TEST_REQUIRE(job.with_value(*frame, 6, [&](auto words) {
        return words.size() == 1 && words[0] == live->payload;
    }, error));
    collect(); retained();
    if (retire_code)
        VJ_TEST_REQUIRE(profile->counter(ComponentCostProfile::Phase::Native).calls == native_before_retirement);
    VJ_TEST_REQUIRE(job.pop(*frame, error));
    collect();
    VJ_TEST_REQUIRE(!runtime->heap()->string(*live, error));
    profile->close();
    VJ_TEST_REQUIRE(std::fseek(output.get(), 0, SEEK_SET) == 0);
    std::string report; char buffer[4096];
    while (const auto count = std::fread(buffer, 1, sizeof(buffer), output.get())) report.append(buffer, count);
    VJ_TEST_REQUIRE(!std::ferror(output.get()));
    const auto function = report.find("\"id\":2,\"nameHex\":");
    VJ_TEST_REQUIRE(function != std::string::npos);
    const auto at = report.find("\"rootedTierInstructions\":[", function);
    unsigned long long work[3]{};
    VJ_TEST_REQUIRE(at != std::string::npos && std::sscanf(report.c_str() + at,
        "\"rootedTierInstructions\":[%llu,%llu,%llu]", &work[0], &work[1], &work[2]) == 3);
    if (lane == 0) VJ_TEST_REQUIRE(work[0] + work[1] + work[2] == 0);
    // Trace work has its own attribution stream; it must not be folded into
    // the three rooted tier buckets or counted twice.
    else if (lane == 3) VJ_TEST_REQUIRE(work[0] + work[1] + work[2] == 0);
    else VJ_TEST_REQUIRE(work[lane == 2 ? 1 : (lane == 4 ? 2 : 0)] >= 3);
    const auto trace_at = report.find("\"nativeTraceInstructions\":", function);
    unsigned long long traced = 0;
    VJ_TEST_REQUIRE(trace_at != std::string::npos && std::sscanf(report.c_str() + trace_at,
        "\"nativeTraceInstructions\":%llu", &traced) == 1);
    VJ_TEST_REQUIRE((traced == 3) == (lane == 3));
    // Emit full raw diagnostics so the independent evidence verifier can bind
    // mechanism attribution rather than trusting the test's summary marker.
    std::printf("GC_CONTINUATION_DIAGNOSTIC lane=%u artifact=%u retired=%u %s", lane, artifact, retire_code, report.c_str());
    std::printf("GC_CONTINUATION_PASS lane=%u artifact=%u retired=%u collections=%u managedChild=%u\n",
        lane, artifact, retire_code, collections, managed_child);
}
#endif

int main(){
    for (std::uint32_t function=0;function<2;++function) check_roots(false,function);
    std::puts("GC_ROOTS_TYPED_SLOT_PASS cases=2");
#ifdef VJ_CPP_COMPONENT_BASELINE
    for (std::uint32_t function=0;function<2;++function) check_roots(true,function);
    std::puts("GC_ROOTS_NATIVE_BASELINE_PASS cases=2");
    for (unsigned lane = 0; lane < 5; ++lane)
        for (bool artifact : {false, true}) {
            if (lane == 4 && !artifact) continue;
            for (bool retire_code : {false, true}) check_continuation(lane, artifact, retire_code);
        }
    std::puts("GC_ROOTS_FIVE_TIER_CONTINUATION_PASS cases=18");
#endif
}
