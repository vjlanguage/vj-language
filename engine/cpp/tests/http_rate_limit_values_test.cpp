#include "vj/http_rate_limit_values.hpp"
#include <cassert>
#include <cstdlib>
#include <new>

namespace { std::size_t fail_after = SIZE_MAX; }
// Standalone scalar-new fault fixture; no production allocator is replaced.
void* operator new(std::size_t size) {
    if (fail_after == 0) { fail_after = SIZE_MAX; throw std::bad_alloc(); }
    if (fail_after != SIZE_MAX) --fail_after;
    if (auto* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
using namespace vj::engine::cpp;
int main() {
    IRType boolean{}, integer{}, decision{};
    boolean.kind=IR_TYPE_I1; integer.kind=IR_TYPE_I64; decision.kind=IR_TYPE_STRUCT;
    decision.name=const_cast<char*>("RateLimitDecision"); decision.name_length=17;
    decision.defining_module_path=const_cast<char*>("/checked/std/httpTypes.vj");
    decision.has_declaration_offset=true; decision.declaration_offset=15;
    char* names[]={const_cast<char*>("remaining"),const_cast<char*>("retryAfterMilliseconds"),const_cast<char*>("allowed")};
    IRType* types[]={&integer,&integer,&boolean};
    decision.struct_type.field_names=names; decision.struct_type.field_types=types; decision.struct_type.field_count=3;
    IRCompilerHostNominal anchor{static_cast<std::uint32_t>(VJCompilerHostType::HttpRateLimitDecision),&decision};
    IRModule module{}; module.compiler_host_nominals=&anchor; module.compiler_host_nominal_count=1;
    const IRType* roots[]={&decision}; std::string error;
    std::unordered_map<const IRType*,std::uint32_t> ids;
    auto graph=CheckedTypeGraph::capture(roots,error,&ids); assert(graph);
    ValueStore values; auto layouts=CheckedAggregateLayouts::bind(*graph,values,error); assert(layouts);
    auto binding=HttpRateLimitValues::bind(module,*graph,*layouts,values,error); assert(binding);
    auto scope=values.make_string("api",error), remote=values.make_string("127.0.0.1",error); assert(scope&&remote);
    const VjValue args[]={*scope,*remote,{VJ_VALUE_INT,0,60000},{VJ_VALUE_INT,0,1}};
    HttpRateLimitStore store;
    std::array<VjValue,4> malformed{args[0],args[1],args[2],args[3]};
    malformed[2].auxiliary=1;
    assert(!binding->consume(values,store,malformed,error) && store.active_bucket_count()==0);
    malformed[2].auxiliary=0; malformed[3].auxiliary=1;
    assert(!binding->consume(values,store,malformed,error) && store.active_bucket_count()==0);
    auto first=binding->consume(values,store,args,error); assert(first);
    const auto layout=*layouts->layout(ids.at(&decision),values);
    assert(values.inspect_record_field(*first,layout,2,error)->payload==1);
    assert(values.inspect_record_field(*first,layout,0,error)->payload==0);
    auto second=binding->consume(values,store,args,error); assert(second);
    assert(values.inspect_record_field(*second,layout,2,error)->payload==0);
    assert(values.inspect_record_field(*second,layout,1,error)->payload>0);
    assert(!binding->consume(values,store,std::span(args,3),error));
    ValueStore foreign; assert(!binding->consume(foreign,store,args,error));
    for (unsigned seeded = 0; seeded != 2; ++seeded) {
        std::size_t failures = 0;
        bool completed = false;
        for (std::size_t position = 0; position < 100; ++position) {
            ValueStore trial;
            auto trial_layouts = CheckedAggregateLayouts::bind(*graph, trial, error); assert(trial_layouts);
            auto trial_binding = HttpRateLimitValues::bind(module, *graph, *trial_layouts, trial, error); assert(trial_binding);
            auto a = trial.make_string("fault", error), b = trial.make_string("remote", error); assert(a && b);
            const VjValue inputs[]{*a, *b, {VJ_VALUE_INT,0,600000}, {VJ_VALUE_INT,0,2}};
            HttpRateLimitStore limits;
            if (seeded) assert(trial_binding->consume(trial, limits, inputs, error));
            fail_after = position;
            std::optional<VjValue> failed;
            try { failed = trial_binding->consume(trial, limits, inputs, error); }
            catch (const std::bad_alloc&) { assert(fail_after == SIZE_MAX); }
            const bool triggered = fail_after == SIZE_MAX; fail_after = SIZE_MAX;
            if (!triggered) { assert(failed); completed = true; break; }
            ++failures; assert(!failed && limits.active_bucket_count() == seeded);
            auto retry = trial_binding->consume(trial, limits, inputs, error); assert(retry);
            const auto trial_layout = *trial_layouts->layout(ids.at(&decision), trial);
            assert(trial.inspect_record_field(*retry, trial_layout, 2, error)->payload == 1);
            assert(trial.inspect_record_field(*retry, trial_layout, 0, error)->payload == 1 - seeded);
        }
        assert(completed && failures > 0);
    }
    ++decision.declaration_offset; assert(!HttpRateLimitValues::bind(module,*graph,*layouts,values,error));
}
