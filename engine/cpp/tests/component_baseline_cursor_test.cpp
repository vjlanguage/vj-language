#include "vj/component_baseline_code.hpp"
#include "vj/component_trace_plan.hpp"
#include <barrier>
#include "support/require.hpp"
#include <array>
#include <atomic>
#include <iostream>
#include <string_view>
#include <thread>

using namespace vj::engine::cpp;

namespace vj::engine::cpp {
class ComponentNativeInvocationFixture {
public:
    static bool install_optimized(const ComponentBaselineCode& code, std::string& error,
        std::weak_ptr<const ComponentBaselineCode::Version>* retained = nullptr) {
        auto version = code.prepare_version(0, error);
        if (version && retained) *retained = version;
        return version && code.publish_version(0, std::move(version));
    }
    static bool install_trace(const ComponentBaselineCode& code, std::string& error,
        std::weak_ptr<const ComponentBaselineCode::Version>* retained = nullptr) {
        auto trace = ComponentTracePlan::build(code.program(), 0, error);
        if (!trace) return false;
        auto version = code.prepare_version(0, error, std::move(trace));
        if (version && retained) *retained = version;
        return version && code.publish_version(0, std::move(version));
    }
    static bool reject_stale(const ComponentBaselineCode& code,std::string& error,bool trace) {
        auto plan=trace ? ComponentTracePlan::build(code.program(),0,error) : nullptr;
        if(trace && !plan)return false;
        auto version=code.prepare_version(0,error,std::move(plan));
        if(!version || !code.program()->invalidate_function_plan_if_body_shape_mismatch(0,0))return false;
        return !code.publish_version(0,std::move(version));
    }
};
}

enum class Scenario { Mixed, Adjacent, Phi, Failure, Function, DirectCall, Trace, LocalString, LocalRecord,
    KernelRecord, KernelArray, HostBoundary, HostString, ManagedDirect, ManagedIndirect, Closure,
    GlobalInt, GlobalString, GlobalRecord, TraceRecord, TraceArray };

static std::shared_ptr<const CheckedComponentProgram> cursor_program(Scenario scenario = Scenario::Mixed) {
    std::string error;
    CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
    CheckedTypeNode string; string.kind = IR_TYPE_STRING;
    CheckedTypeNode function; function.kind = IR_TYPE_FUNCTION; function.children = {0};
    const bool kernel = scenario == Scenario::KernelRecord || scenario == Scenario::KernelArray;
    const bool invocation = scenario == Scenario::ManagedDirect || scenario == Scenario::ManagedIndirect || scenario == Scenario::Closure;
    const bool trace_aggregate=scenario==Scenario::TraceRecord || scenario==Scenario::TraceArray;
    const bool global = scenario == Scenario::GlobalInt || scenario == Scenario::GlobalString || scenario == Scenario::GlobalRecord;
    const bool record_value = scenario == Scenario::LocalRecord || scenario == Scenario::KernelRecord || scenario == Scenario::GlobalRecord || scenario==Scenario::TraceRecord;
    const bool local_copy = scenario == Scenario::LocalString || scenario == Scenario::LocalRecord || kernel;
    const auto local_type = record_value || scenario == Scenario::KernelArray ? 3u : 1u;
    if (local_copy || global) function.children = {0, scenario == Scenario::GlobalInt ? 0u : local_type};
    if(trace_aggregate)function.children={0,3};
    std::vector<CheckedTypeNode> nodes{integer, string, function};
    if (record_value) {
        CheckedTypeNode record; record.kind = IR_TYPE_STRUCT; record.children = {0, 1};
        record.field_names = {"number", "text"}; nodes.push_back(std::move(record));
    } else if (scenario == Scenario::KernelArray || scenario==Scenario::TraceArray) {
        CheckedTypeNode array; array.kind = IR_TYPE_ARRAY; array.children = {1};
        nodes.push_back(std::move(array));
    }
    if (invocation) {
        CheckedTypeNode callee; callee.kind=IR_TYPE_FUNCTION; callee.children={1};
        nodes.push_back(std::move(callee));
    } else if (scenario == Scenario::HostString) {
        CheckedTypeNode host; host.kind=IR_TYPE_FUNCTION; host.children={1,1};
        nodes.push_back(std::move(host));
    }
    auto graph = CheckedTypeGraph::admit_owned(std::move(nodes), {2}, error);
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables tables;
    tables.function_signatures_ = {*graph->identity(2)};
    tables.function_results_ = {*graph->identity(0)};
    tables.checked_types_ = std::move(*graph);
    tables.function_names_ = {"mixed"};
    tables.functions_.resize(invocation ? 2 : 1);
    if (invocation) {
        tables.function_signatures_.push_back(*tables.checked_types_.identity(3));
        tables.function_results_.push_back(*tables.checked_types_.identity(1));
        tables.function_names_.push_back("callee");
        auto& callee=tables.functions_[1];callee.descriptor.value_count=1;callee.descriptor.result_type=VJ_CPP_SCALAR_STRING;
        callee.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING}};
        callee.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_STRING}}};
    }
    VJ_TEST_REQUIRE(tables.literals_.append("checked-only", error) == 0);
    auto& body = tables.functions_[0];
    body.descriptor.value_count = 4;
    body.descriptor.result_type = VJ_CPP_SCALAR_INT;
    body.instructions = {
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=0, .result_type=VJ_CPP_SCALAR_INT, .immediate=40},
        {.opcode=VJ_CPP_OPCODE_STRING_CONSTANT, .result=1, .result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=2, .result_type=VJ_CPP_SCALAR_INT, .immediate=2},
        {.opcode=VJ_CPP_OPCODE_ADD_INT, .result=3, .result_type=VJ_CPP_SCALAR_INT, .left=0, .right=2}};
    body.blocks = {{.instruction_count=4, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=3, .result_type=VJ_CPP_SCALAR_INT}}};
    if (local_copy) {
        const auto scalar_type = scenario == Scenario::LocalString ? VJ_CPP_SCALAR_STRING : VJ_CPP_SCALAR_HANDLE;
        body.descriptor.local_count = 2;
        body.parameters = {{0, scalar_type, 0}};
        body.value_type_roots = {*tables.checked_types_.identity(local_type), *tables.checked_types_.identity(local_type),
            *tables.checked_types_.identity(local_type), *tables.checked_types_.identity(0)};
        body.local_type_roots = {*tables.checked_types_.identity(local_type), *tables.checked_types_.identity(local_type)};
        body.instructions = {
            {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL, .result=1, .result_type=scalar_type, .local_slot=0},
            {.opcode=VJ_CPP_OPCODE_STORE_LOCAL, .result=UINT32_MAX, .result_type=scalar_type, .left=1, .local_slot=1},
            {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL, .result=2, .result_type=scalar_type, .local_slot=1},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=3, .result_type=VJ_CPP_SCALAR_INT, .immediate=42}};
        if (kernel) {
            auto layouts = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error);
            VJ_TEST_REQUIRE(layouts && layouts->layout(3));
            body.instructions = {{.opcode=scenario == Scenario::KernelRecord ? VJ_CPP_OPCODE_RECORD_PRIMITIVE : VJ_CPP_OPCODE_ARRAY_PRIMITIVE,
                .result=1, .result_type=VJ_CPP_SCALAR_HANDLE, .local_slot=*layouts->layout(3),
                .immediate=4, .call_argument_count=1},
                {.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=2, .result_type=VJ_CPP_SCALAR_INT, .immediate=42}};
            body.descriptor.value_count = 3;
            body.value_type_roots = {*tables.checked_types_.identity(local_type),
                *tables.checked_types_.identity(local_type), *tables.checked_types_.identity(0)};
            body.call_arguments = {{0}};
            body.blocks[0].instruction_count = 2;
            body.blocks[0].terminator.value = 2;
        }
    } else if (invocation) {
        const bool closure=scenario==Scenario::Closure;
        body.descriptor.value_count=closure?2:3;
        body.instructions={{.opcode=closure?VJ_CPP_OPCODE_MAKE_CLOSURE:VJ_CPP_OPCODE_FUNCTION_ID,
            .result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=1,.target_function=1}};
        body.value_type_roots={*tables.checked_types_.identity(3)};
        if(!closure){
            body.instructions.push_back({.opcode=scenario==Scenario::ManagedDirect?VJ_CPP_OPCODE_CALL_DIRECT:VJ_CPP_OPCODE_CALL_INDIRECT,
                .result=1,.result_type=VJ_CPP_SCALAR_STRING,.left=0,.target_function=1});
            body.value_type_roots.push_back(*tables.checked_types_.identity(1));
        }
        const auto result=closure?1u:2u;
        body.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=result,.result_type=VJ_CPP_SCALAR_INT,.immediate=42});
        body.value_type_roots.push_back(*tables.checked_types_.identity(0));
        body.blocks={{.instruction_count=static_cast<unsigned>(body.instructions.size()),
            .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=result,.result_type=VJ_CPP_SCALAR_INT}}};
    } else if (scenario == Scenario::HostBoundary || scenario == Scenario::HostString) {
        const auto identity = scenario == Scenario::HostBoundary ? VJCompilerHostIdentity::ClockUnixSeconds
            : VJCompilerHostIdentity::StringHostToLower;
        const auto* contract = vj_compiler_host_contract(identity); VJ_TEST_REQUIRE(contract);
        tables.host_signatures_ = {{static_cast<unsigned>(identity), scenario == Scenario::HostBoundary ? 2u : 3u}};
        body.descriptor.value_count = scenario == Scenario::HostBoundary ? 2 : 3;
        const auto host_result = scenario == Scenario::HostBoundary ? 0u : 1u;
        body.instructions.clear();
        if (scenario == Scenario::HostString) {
            body.instructions.push_back({.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING});
            body.call_arguments = {{0}};
            body.value_type_roots = {*tables.checked_types_.identity(1),*tables.checked_types_.identity(1),
                *tables.checked_types_.identity(0)};
        }
        body.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=host_result,
            .result_type=scenario == Scenario::HostBoundary ? VJ_CPP_SCALAR_INT : VJ_CPP_SCALAR_STRING,
            .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
            .host_result_type_index=static_cast<unsigned>(contract->result),
            .call_argument_count=scenario == Scenario::HostBoundary ? 0u : 1u});
        body.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=host_result+1,
            .result_type=VJ_CPP_SCALAR_INT,.immediate=42});
        body.blocks = {{.instruction_count=static_cast<unsigned>(body.instructions.size()),
            .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=host_result+1,.result_type=VJ_CPP_SCALAR_INT}}};
    } else if (scenario == Scenario::Adjacent || scenario == Scenario::Phi || scenario == Scenario::Trace) {
        body.descriptor.value_count = 3;
        body.instructions = {
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=0, .result_type=VJ_CPP_SCALAR_INT, .immediate=40},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=1, .result_type=VJ_CPP_SCALAR_INT, .immediate=2},
            {.opcode=VJ_CPP_OPCODE_ADD_INT, .result=2, .result_type=VJ_CPP_SCALAR_INT, .left=0, .right=1}};
        body.blocks = {
            {.instruction_count=1, .terminator={.kind=VJ_CPP_TERMINATOR_BRANCH, .first_block=2}},
            {.id=2, .first_instruction=1, .instruction_count=1,
                .terminator={.kind=VJ_CPP_TERMINATOR_BRANCH, .first_block=1}},
            {.id=1, .first_instruction=2, .instruction_count=1,
                .terminator={.kind=VJ_CPP_TERMINATOR_RETURN, .value=2, .result_type=VJ_CPP_SCALAR_INT}}};
        if (scenario == Scenario::Phi) {
            body.descriptor.value_count = 4;
            body.instructions.insert(body.instructions.begin() + 2,
                {.opcode=VJ_CPP_OPCODE_PHI, .result=2, .result_type=VJ_CPP_SCALAR_INT, .phi_input_count=1});
            body.instructions.back().left = 2;
            body.instructions.back().result = 3;
            body.blocks.back().terminator.value = 3;
            body.phi_inputs = {{2, 0}};
            body.blocks.back().instruction_count = 2;
        } else if (scenario == Scenario::Trace) {
            body.blocks = {{.instruction_count=3, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
                .value=2, .result_type=VJ_CPP_SCALAR_INT}}};
        }
    } else if (scenario == Scenario::Failure) {
        body.descriptor.value_count = 1;
        body.instructions.resize(1);
        body.blocks = {{.instruction_count=1, .terminator={.kind=VJ_CPP_TERMINATOR_FAILURE,
            .value=0, .result_type=VJ_CPP_SCALAR_INT}}};
    } else if (scenario == Scenario::Function || scenario == Scenario::DirectCall) {
        body.instructions = {
            {.opcode=VJ_CPP_OPCODE_FUNCTION_ID, .result=0, .result_type=VJ_CPP_SCALAR_FUNCTION, .target_function=0},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=1, .result_type=VJ_CPP_SCALAR_INT, .immediate=42}};
        if (scenario == Scenario::DirectCall) body.instructions[1] = {
            .opcode=VJ_CPP_OPCODE_CALL_DIRECT, .result=1, .result_type=VJ_CPP_SCALAR_INT, .left=0, .target_function=0};
        body.descriptor.value_count = 2;
        body.blocks = {{.instruction_count=2, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=1, .result_type=VJ_CPP_SCALAR_INT}}};
    }
    if(trace_aggregate){
        auto layouts=CheckedAggregateLayoutPlan::capture(tables.checked_types_,error);
        VJ_TEST_REQUIRE(layouts && layouts->layout(3));
        body.descriptor.value_count=4;body.descriptor.local_count=1;
        body.parameters={{0,VJ_CPP_SCALAR_HANDLE,0}};body.local_type_roots={*tables.checked_types_.identity(3)};
        body.value_type_roots={*tables.checked_types_.identity(3),*tables.checked_types_.identity(0),
            *tables.checked_types_.identity(0),*tables.checked_types_.identity(0)};
        body.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=0},
            {.opcode=scenario==Scenario::TraceRecord?VJ_CPP_OPCODE_RECORD_PRIMITIVE:VJ_CPP_OPCODE_ARRAY_PRIMITIVE,
                .result=2,.result_type=VJ_CPP_SCALAR_INT,.local_slot=*layouts->layout(3),
                .immediate=scenario==Scenario::TraceRecord?2:5,.call_argument_count=scenario==Scenario::TraceRecord?2u:1u},
            {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.left=1,.right=2}};
        body.call_arguments={{0}};
        if(scenario==Scenario::TraceRecord)body.call_arguments.push_back({1});
        body.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_INT}}};
    }
    std::shared_ptr<CheckedLinkedProgramMetadata> metadata;
    if(global){
        const auto type=scenario==Scenario::GlobalInt?0u:local_type;
        const auto scalar=scenario==Scenario::GlobalInt?VJ_CPP_SCALAR_INT:
            scenario==Scenario::GlobalString?VJ_CPP_SCALAR_STRING:VJ_CPP_SCALAR_HANDLE;
        body.descriptor.value_count=3;body.descriptor.local_count=1;
        body.parameters={{0,scalar,0}};
        body.value_type_roots={*tables.checked_types_.identity(type),*tables.checked_types_.identity(type),*tables.checked_types_.identity(0)};
        body.local_type_roots={*tables.checked_types_.identity(type)};
        body.instructions={{.opcode=VJ_CPP_OPCODE_STORE_GLOBAL,.result=UINT32_MAX,.result_type=scalar,.left=0},
            {.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL,.result=1,.result_type=scalar},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.immediate=42}};
        body.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
        tables.global_types_={*tables.checked_types_.identity(type)};tables.globals_={{scalar,0,{}}};
        CheckedPackageId package{};package.digest[0]=91;
        tables.global_bindings_={{{package,0},CheckedGlobalRole::Definition}};
        metadata=std::make_shared<CheckedLinkedProgramMetadata>();
        VJ_TEST_REQUIRE(metadata->add_package(package,error) && metadata->add_body({package,0},error));
        metadata->set_primary_package(package,1);
    }
    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error,nullptr,
        CheckedSourceProgram::PublicationTier::Baseline,nullptr,{},{},{},metadata);
    if (!source) std::cerr << error << '\n';
    VJ_TEST_REQUIRE(source);
    auto program = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(program && program->ensure_function_plan(0, error));
    return program;
}

struct Invocation {
    std::string error;
    std::shared_ptr<const CheckedComponentProgram> program;
    std::shared_ptr<const ComponentBaselineCode> code;
    std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan;
    std::vector<std::uint64_t> words, staging;
    std::vector<std::uint8_t> initialized, destinations;
    ComponentNativeFrame frame{};
    ComponentNativeCursor cursor;
    ComponentNativeEntryTier selected_tier=ComponentNativeEntryTier::Baseline;
    ComponentNativeControl control{10};
    unsigned transfers = 0;
    std::uint64_t traced = 0;
    unsigned local_copies = 0;
    unsigned kernel_calls = 0;
    unsigned trace_attempts = 0, trace_exits = 0;
    unsigned global_writes = 0, global_reads = 0;
    std::array<std::uint64_t,2> global_words{};
    bool global_ready = false;
    std::uint32_t global_decline_at = UINT32_MAX;
    ComponentNativeHelperStatus local_status = ComponentNativeHelperStatus::Success;
    Invocation(Scenario scenario, bool serialized) : program(cursor_program(scenario)) {
        if (serialized) {
            const auto image = ComponentBaselineCode::emit_image(program, error);
            VJ_TEST_REQUIRE(image);
            code = ComponentBaselineCode::load_image(program, *image, error);
        } else code = ComponentBaselineCode::compile(program, error);
        if(!code)std::cerr << "baseline compile scenario=" << static_cast<int>(scenario) << " error=" << error << '\n';
        VJ_TEST_REQUIRE(code);
        plan=program->function_plan(0,error);VJ_TEST_REQUIRE(plan);
        const auto& ranges = program->functions()[0].executable->frame->ranges();
        words.resize(ranges.words); staging.resize(ranges.words);
        initialized.resize(ranges.values.size()); destinations.resize(ranges.values.size());
        frame.words = words.data(); frame.initialized = initialized.data();
        frame.staging = staging.data(); frame.destinations = destinations.data();
        frame.word_count = words.size(); frame.value_count = initialized.size();
        frame.helper_context = this;
        frame.publish_reference = +[](void* raw, std::uint32_t result, std::uint64_t value) noexcept {
            auto& invocation = *static_cast<Invocation*>(raw);
            if (result >= invocation.initialized.size()) return ComponentNativeHelperStatus::Rejected;
            invocation.word(result) = value;
            invocation.initialized[result] = 1;
            return ComponentNativeHelperStatus::Success;
        };
        frame.parallel_transfer = +[](void*, const ComponentTransfer*, std::uint64_t) noexcept {
            return ComponentNativeHelperStatus::Handoff;
        };
        frame.synchronous_operation = +[](void* raw, const ComponentOperationPlan* operation) noexcept {
            return apply_scalar_operation(*static_cast<Invocation*>(raw), operation);
        };
        frame.synchronous_operation_batch = +[](void* raw, const ComponentOperationPlan* first,
            std::uint64_t count) noexcept {
            auto& invocation = *static_cast<Invocation*>(raw);
            if (!first || count == 0) return ComponentNativeHelperStatus::Rejected;
            for (std::uint64_t offset = 0; offset < count; ++offset) {
                const auto status = apply_scalar_operation(invocation, first + offset);
                if (status != ComponentNativeHelperStatus::Success) return status;
            }
            return ComponentNativeHelperStatus::Success;
        };
    }
    static ComponentNativeHelperStatus apply_scalar_operation(Invocation& invocation,
        const ComponentOperationPlan* operation) noexcept {
        if (!operation || operation->function() != 0) return ComponentNativeHelperStatus::Rejected;
        const auto index = operation->instruction();
        const auto& body = *invocation.program->functions()[0].executable->body_owner;
        if (index >= body.instructions.size()) return ComponentNativeHelperStatus::Rejected;
        const auto& instruction = body.instructions[index];
        auto assign = [&](std::uint64_t value) {
            invocation.word(instruction.result) = value;
            invocation.initialized[instruction.result] = 1;
        };
        switch (instruction.opcode) {
        case VJ_CPP_OPCODE_INT_CONSTANT:
            assign(static_cast<std::uint64_t>(instruction.immediate));
            return ComponentNativeHelperStatus::Success;
        case VJ_CPP_OPCODE_BOOL_CONSTANT:
            assign(instruction.immediate != 0);
            return ComponentNativeHelperStatus::Success;
        case VJ_CPP_OPCODE_ADD_INT:
            if (!invocation.initialized[instruction.left] || !invocation.initialized[instruction.right])
                return ComponentNativeHelperStatus::Rejected;
            assign(invocation.word(instruction.left) + invocation.word(instruction.right));
            return ComponentNativeHelperStatus::Success;
        default:
            return ComponentNativeHelperStatus::Handoff;
        }
    }
    std::uint64_t& word(std::uint32_t id) {
        return words[program->functions()[0].executable->frame->ranges().values[id].offset];
    }
    void run() {
        const bool ok = code->run(0, frame, cursor, control, error, selected_tier,*plan);
        if (!ok) {
            const auto& ranges = program->functions()[0].executable->frame->ranges();
            std::cerr << "native cursor run failed: " << error << " frame=" << frame.word_count << '/'
                << frame.value_count << " expected=" << ranges.words << '/' << ranges.values.size()
                << " pointers=" << (frame.words != nullptr) << '/' << (frame.initialized != nullptr)
                << " callbacks=" << (frame.helper_context != nullptr) << '/'
                << (frame.publish_reference != nullptr) << '/' << (frame.parallel_transfer != nullptr)
                << '/' << (frame.synchronous_operation != nullptr) << '/'
                << (frame.synchronous_operation_batch != nullptr) << '\n';
        }
        VJ_TEST_REQUIRE(ok);
    }
};

static void invalidated_native_plan_preserves_checked_fallback(bool serialized) {
    Invocation invocation(Scenario::Mixed,serialized);
    auto old=invocation.program->function_plan(0,invocation.error);VJ_TEST_REQUIRE(old);
    std::weak_ptr<const CheckedComponentProgram::FunctionPlan> old_weak=old;
    invocation.control=ComponentNativeControl{1};
    VJ_TEST_REQUIRE(invocation.code->run(0,invocation.frame,invocation.cursor,invocation.control,
        invocation.error,ComponentNativeEntryTier::Baseline,*old));
    VJ_TEST_REQUIRE(invocation.program->invalidate_function_plan_if_body_shape_mismatch(0,0));
    const auto replacement=invocation.program->function_plan(0,invocation.error);
    VJ_TEST_REQUIRE(replacement && replacement!=old);
    invocation.plan.reset();old.reset();
    old=old_weak.lock();VJ_TEST_REQUIRE(old);
    invocation.cursor={};invocation.control=ComponentNativeControl{10};
    VJ_TEST_REQUIRE(invocation.code->run(0,invocation.frame,invocation.cursor,invocation.control,
        invocation.error,ComponentNativeEntryTier::Baseline,*replacement));
    VJ_TEST_REQUIRE(invocation.control.exit==ComponentNativeExit::Handoff && invocation.control.remaining==10 &&
        invocation.control.reserved==static_cast<std::uint32_t>(ComponentNativeHandoffReason::PlanMismatch));
    invocation.cursor={};invocation.control=ComponentNativeControl{1};
    VJ_TEST_REQUIRE(invocation.code->run(0,invocation.frame,invocation.cursor,invocation.control,
        invocation.error,ComponentNativeEntryTier::Baseline,*old));
    VJ_TEST_REQUIRE(invocation.control.remaining<1);
}
static void mixed_cursor_resumes(bool serialized) {
    Invocation test(Scenario::Mixed, serialized);
    test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Handoff);
    VJ_TEST_REQUIRE(test.cursor.instruction == 1 && test.control.remaining == 9);
    VJ_TEST_REQUIRE(test.initialized[0] && test.word(0) == 40);
    VJ_TEST_REQUIRE(!test.initialized[1]);
    // The checked owner handles instruction 1. This probe carries no managed
    // reference: it resumes only the native scalar suffix after that boundary.
    test.cursor.instruction = 2;
    test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Return);
    VJ_TEST_REQUIRE(test.cursor.instruction == 4 && test.control.remaining == 7);
    VJ_TEST_REQUIRE(test.initialized[3] && test.word(3) == 42);
}

static void cursor_boundaries(bool serialized) {
    Invocation adjacent(Scenario::Adjacent, serialized);
    adjacent.run();
    VJ_TEST_REQUIRE(adjacent.control.exit == ComponentNativeExit::Return);
    VJ_TEST_REQUIRE(adjacent.cursor.block == 1 && adjacent.cursor.instruction == 3);
    VJ_TEST_REQUIRE(adjacent.control.remaining == 5 && adjacent.word(2) == 42);

    Invocation invalid(Scenario::Adjacent, serialized);
    invalid.cursor = {0, 2, UINT32_MAX, 1};
    invalid.run();
    VJ_TEST_REQUIRE(invalid.control.exit == ComponentNativeExit::InvalidCursor);
    VJ_TEST_REQUIRE(invalid.control.remaining == 10 && !invalid.initialized[2]);

    Invocation quantum(Scenario::Mixed, serialized);
    quantum.control.remaining = 1;
    quantum.run();
    VJ_TEST_REQUIRE(quantum.control.exit == ComponentNativeExit::Yield);
    VJ_TEST_REQUIRE(quantum.control.remaining == 0 && quantum.cursor.instruction == 1);
    quantum.run();
    VJ_TEST_REQUIRE(quantum.control.exit == ComponentNativeExit::Yield);

    Invocation uninitialized(Scenario::Mixed, serialized);
    uninitialized.cursor = {0, 3, UINT32_MAX, 1};
    uninitialized.run();
    VJ_TEST_REQUIRE(uninitialized.control.exit == ComponentNativeExit::Uninitialized);
    VJ_TEST_REQUIRE(uninitialized.control.remaining == 10 && !uninitialized.initialized[3]);

    Invocation failure(Scenario::Failure, serialized);
    failure.run();
    VJ_TEST_REQUIRE(failure.control.exit == ComponentNativeExit::Handoff);
    VJ_TEST_REQUIRE(failure.control.reserved == static_cast<unsigned>(ComponentNativeHandoffReason::Terminator));
    VJ_TEST_REQUIRE(failure.cursor.instruction == 1 && failure.control.remaining == 9);

    Invocation function_id(Scenario::Function, serialized);
    function_id.cursor.entered = 1;
    function_id.run();
    VJ_TEST_REQUIRE(function_id.control.exit == ComponentNativeExit::Return);
    VJ_TEST_REQUIRE(function_id.control.remaining == 8 && function_id.initialized[0] && function_id.word(0) == 0);
    Invocation missing_direct(Scenario::DirectCall, serialized);
    missing_direct.cursor.instruction = 1;
    missing_direct.cursor.entered = 1;
    missing_direct.run();
    VJ_TEST_REQUIRE(missing_direct.control.exit == ComponentNativeExit::Handoff);
    VJ_TEST_REQUIRE(missing_direct.control.remaining == 10 && missing_direct.cursor.instruction == 1);

    Invocation phi(Scenario::Phi, serialized);
    phi.frame.parallel_transfer = +[](void* raw, const ComponentTransfer* moves, std::uint64_t count) noexcept {
        auto& test = *static_cast<Invocation*>(raw);
        if (count != 1 || moves[0].source != 0 || moves[0].destination != 2 || !test.initialized[0])
            return ComponentNativeHelperStatus::Rejected;
        test.word(2) = test.word(0); test.initialized[2] = 1; ++test.transfers;
        return ComponentNativeHelperStatus::Success;
    };
    phi.run();
    VJ_TEST_REQUIRE(phi.control.exit == ComponentNativeExit::Return);
    VJ_TEST_REQUIRE(phi.control.remaining == 4 && phi.word(3) == 42 && phi.transfers == 1);

    Invocation missing_phi(Scenario::Phi, serialized);
    missing_phi.run();
    VJ_TEST_REQUIRE(missing_phi.control.exit == ComponentNativeExit::Handoff);
    VJ_TEST_REQUIRE(missing_phi.control.remaining == 6 && missing_phi.cursor.block == 1);
    VJ_TEST_REQUIRE(!missing_phi.cursor.entered && !missing_phi.initialized[2]);

    Invocation layout(Scenario::Mixed, serialized);
    --layout.frame.value_count;
    VJ_TEST_REQUIRE(!layout.code->run(0, layout.frame, layout.cursor, layout.control, layout.error,ComponentNativeEntryTier::Baseline,*layout.plan));
    VJ_TEST_REQUIRE(layout.control.remaining == 10);
}

static void trace_callback_preserves_cursor(bool serialized) {
    Invocation trace(Scenario::Trace, serialized);
    VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::install_trace(*trace.code, trace.error));
    trace.selected_tier=ComponentNativeEntryTier::Trace;
    trace.frame.trace_completed = +[](void* raw, std::uint64_t count) noexcept {
        static_cast<Invocation*>(raw)->traced += count;
        // All caller-saved registers may change at a checked callback boundary.
        // A post-call store through the emitter's old scratch register must
        // never occur, on either native architecture.
#if defined(__aarch64__)
        asm volatile("mov x10, xzr" ::: "x10");
#else
        asm volatile("xor %%r10d, %%r10d" ::: "r10");
#endif
    };
    trace.run();
    VJ_TEST_REQUIRE(trace.control.exit == ComponentNativeExit::Return);
    VJ_TEST_REQUIRE(trace.control.remaining == 7 && trace.traced == 3);
    VJ_TEST_REQUIRE(trace.control.trace_completed_instructions == 3 && trace.word(2) == 42);
    trace.control = {10}; trace.cursor = {0, 1, UINT32_MAX, 1}; trace.traced = 0;
    trace.run();
    VJ_TEST_REQUIRE(trace.control.remaining == 8 && trace.traced == 2);
    VJ_TEST_REQUIRE(trace.control.trace_completed_instructions == 2);
    trace.control = {2}; trace.cursor = {}; trace.traced = 0;
    trace.run();
    VJ_TEST_REQUIRE(trace.control.exit == ComponentNativeExit::Handoff);
    VJ_TEST_REQUIRE(trace.control.remaining == 2 && trace.traced == 0 && trace.cursor.instruction == 0);
}

static void optimized_and_trace_versions_dispatch_independently(bool serialized) {
    Invocation test(Scenario::Trace,serialized);
    VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::install_optimized(*test.code,test.error));
    VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::install_trace(*test.code,test.error));
    test.frame.trace_attempt=+[](void* raw)noexcept{++static_cast<Invocation*>(raw)->trace_attempts;};
    test.frame.trace_exit=+[](void* raw,ComponentNativeExit)noexcept{++static_cast<Invocation*>(raw)->trace_exits;};
    test.frame.trace_completed=+[](void* raw,std::uint64_t count)noexcept{
        static_cast<Invocation*>(raw)->traced+=count;
    };
    test.selected_tier=ComponentNativeEntryTier::Optimized;
    test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.word(2)==42);
    VJ_TEST_REQUIRE(test.trace_attempts==0 && test.trace_exits==0 && test.traced==0);
    test.selected_tier=ComponentNativeEntryTier::Trace;
    test.control={10};test.cursor={};std::fill(test.initialized.begin(),test.initialized.end(),0);
    test.trace_attempts=test.trace_exits=0;test.traced=0;test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.word(2)==42);
    VJ_TEST_REQUIRE(test.trace_attempts==1 && test.trace_exits==1 && test.traced==3);
}

static void invalidated_versions_keep_exact_frame_owner(bool serialized) {
    Invocation test(Scenario::Trace,serialized);
    const auto old=test.program->function_plan(0,test.error);VJ_TEST_REQUIRE(old);
    VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::install_optimized(*test.code,test.error));
    VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::install_trace(*test.code,test.error));
    VJ_TEST_REQUIRE(test.code->run(0,test.frame,test.cursor,test.control,test.error,
        ComponentNativeEntryTier::Baseline,*old));
    VJ_TEST_REQUIRE(test.program->invalidate_function_plan_if_body_shape_mismatch(0,0));
    const auto replacement=test.program->function_plan(0,test.error);VJ_TEST_REQUIRE(replacement && replacement!=old);
    for(const auto tier:{ComponentNativeEntryTier::Baseline,ComponentNativeEntryTier::Optimized,ComponentNativeEntryTier::Trace}){
        test.cursor={};test.control=ComponentNativeControl{10};
        VJ_TEST_REQUIRE(test.code->run(0,test.frame,test.cursor,test.control,test.error,tier,*replacement));
        VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Handoff && test.control.remaining==10);
        test.cursor={};test.control=ComponentNativeControl{10};std::fill(test.initialized.begin(),test.initialized.end(),0);
        VJ_TEST_REQUIRE(test.code->run(0,test.frame,test.cursor,test.control,test.error,tier,*old));
        VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.word(2)==42);
    }
}

static void native_execution_survives_concurrent_plan_invalidation(bool serialized) {
    Invocation test(Scenario::Trace,serialized);
    const auto old=test.program->function_plan(0,test.error);VJ_TEST_REQUIRE(old);
    VJ_TEST_REQUIRE(test.code->run(0,test.frame,test.cursor,test.control,test.error,
        ComponentNativeEntryTier::Baseline,*old));
    std::atomic<unsigned> failures{0};std::barrier start(2);
    std::thread invalidator([&]{
        std::string detail;start.arrive_and_wait();
        for(unsigned i=0;i<64;++i){
            if(!test.program->invalidate_function_plan_if_body_shape_mismatch(0,0) ||
                !test.program->function_plan(0,detail))++failures;
        }
    });
    start.arrive_and_wait();
    for(unsigned i=0;i<64;++i){
        test.cursor={};test.control=ComponentNativeControl{10};
        std::fill(test.initialized.begin(),test.initialized.end(),0);
        if(!test.code->run(0,test.frame,test.cursor,test.control,test.error,
            ComponentNativeEntryTier::Baseline,*old) || test.control.exit!=ComponentNativeExit::Return ||
            !test.initialized[2])++failures;
    }
    invalidator.join();VJ_TEST_REQUIRE(failures==0);
}
static void stale_native_versions_are_not_published(bool serialized) {
    for(bool trace:{false,true}){
        Invocation test(Scenario::Trace,serialized);
        VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::reject_stale(*test.code,test.error,trace));
    }
}

static void retained_version_limit_preserves_old_code(bool serialized) {
    Invocation test(Scenario::Trace, serialized);
    const auto plan = test.program->function_plan(0, test.error);
    VJ_TEST_REQUIRE(plan);
    for (unsigned i = 0; i < 16; ++i)
        VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::install_optimized(*test.code, test.error));
    VJ_TEST_REQUIRE(!ComponentNativeInvocationFixture::install_optimized(*test.code, test.error));
    test.cursor = {}; test.control = ComponentNativeControl{10};
    VJ_TEST_REQUIRE(test.code->run(0, test.frame, test.cursor, test.control, test.error,
        ComponentNativeEntryTier::Optimized, *plan));
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Return && test.word(2) == 42);
}

static void concurrent_version_publication_keeps_old_code_alive(bool serialized) {
    Invocation test(Scenario::Trace, serialized);
    const auto initial_code_bytes = test.code->code_bytes();
    test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Return && test.word(2) == 42);
    std::weak_ptr<const ComponentBaselineCode::Version> retained_version;
    VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::install_trace(
        *test.code, test.error, &retained_version));
    test.selected_tier=ComponentNativeEntryTier::Trace;

    std::atomic<unsigned> published{0};
    std::atomic<bool> start{false};
    std::thread publisher([&] {
        while (!start.load(std::memory_order_acquire)) std::this_thread::yield();
        for (unsigned index = 0; index < 4; ++index) {
            std::string error;
            if (ComponentNativeInvocationFixture::install_trace(*test.code, error))
                published.fetch_add(1, std::memory_order_release);
        }
    });
    start.store(true, std::memory_order_release);
    for (unsigned iteration = 0; iteration < 64; ++iteration) {
        test.cursor = {};
        test.control = {10};
        std::fill(test.initialized.begin(), test.initialized.end(), 0);
        test.run();
        VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Return && test.word(2) == 42);
    }
    publisher.join();
    VJ_TEST_REQUIRE(published.load(std::memory_order_acquire) == 4);
    VJ_TEST_REQUIRE(test.code->code_bytes() > initial_code_bytes);

    test.cursor = {};
    test.control = {10};
    test.traced = 0;
    test.trace_attempts = 0;
    test.trace_exits = 0;
    test.frame.trace_attempt = +[](void* raw) noexcept {
        ++static_cast<Invocation*>(raw)->trace_attempts;
    };
    test.frame.trace_exit = +[](void* raw, ComponentNativeExit) noexcept {
        ++static_cast<Invocation*>(raw)->trace_exits;
    };
    test.frame.trace_completed = +[](void* raw, std::uint64_t count) noexcept {
        static_cast<Invocation*>(raw)->traced += count;
    };
    test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Return && test.word(2) == 42);
    VJ_TEST_REQUIRE(test.trace_attempts == 1 && test.trace_exits == 1 && test.traced == 3);
    VJ_TEST_REQUIRE(!retained_version.expired());
    test.code.reset();
    VJ_TEST_REQUIRE(retained_version.expired());
}

static void managed_local_callback_abi(Scenario scenario, bool serialized) {
    Invocation test(scenario, serialized);
    const auto& plan = *test.program->functions()[0].executable;
    const auto local = plan.local_base;
    const auto& ranges = plan.frame->ranges().values;
    const auto words = plan.frame->owner()->layouts()[ranges[local].shape].words;
    VJ_TEST_REQUIRE(words == (scenario == Scenario::LocalString ? 1 : 2));
    // Opaque ABI witnesses only; real managed handles and collections are
    // exercised by the product-session regression, not by this synthetic frame.
    test.word(local) = 77;
    if (words == 2) test.words[ranges[local].offset + 1] = 99;
    test.initialized[local] = 1;
    test.frame.synchronous_operation = +[](void* raw, const ComponentOperationPlan* operation) noexcept {
        auto& test = *static_cast<Invocation*>(raw);
        const auto& plan = *test.program->functions()[0].executable;
        const auto index = test.cursor.instruction;
        if (index >= plan.operations.size() || operation != &plan.operations[index] ||
            operation->frame() != plan.frame.get()) return ComponentNativeHelperStatus::Rejected;
        if (test.local_status != ComponentNativeHelperStatus::Success) return test.local_status;
        const auto& op = plan.body_owner->instructions[index];
        const auto source = op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ? plan.local_base + op.local_slot : op.left;
        const auto destination = op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ? op.result : plan.local_base + op.local_slot;
        const auto& ranges = plan.frame->ranges().values;
        if (!test.initialized[source] || ranges[source].shape != ranges[destination].shape)
            return ComponentNativeHelperStatus::Rejected;
        const auto count = plan.frame->owner()->layouts()[ranges[source].shape].words;
        std::copy_n(test.words.begin() + ranges[source].offset, count,
                    test.words.begin() + ranges[destination].offset);
        test.initialized[destination] = 1; ++test.local_copies;
        return ComponentNativeHelperStatus::Success;
    };
    test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Return);
    VJ_TEST_REQUIRE(test.control.remaining == 6 && test.local_copies == 3 && test.word(3) == 42);
    VJ_TEST_REQUIRE(test.word(2) == 77 && test.initialized[2]);
    if (words == 2) VJ_TEST_REQUIRE(test.words[ranges[2].offset + 1] == 99);

    test.cursor = {}; test.control = {10}; test.local_copies = 0;
    test.local_status = ComponentNativeHelperStatus::Handoff;
    test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Handoff && test.control.remaining == 10);
    VJ_TEST_REQUIRE(test.cursor.instruction == 0 && test.local_copies == 0);
    test.local_status = ComponentNativeHelperStatus::Rejected;
    test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::HelperRejected && test.control.remaining == 9);
    test.local_status = ComponentNativeHelperStatus::Success; test.control = {10};
    test.initialized[local] = 0;
    test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::HelperRejected && test.control.remaining == 9);
    test.frame.synchronous_operation = nullptr; test.control = {10};
    test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Handoff && test.control.remaining == 10);
    VJ_TEST_REQUIRE(test.control.reserved == static_cast<unsigned>(ComponentNativeHandoffReason::OperationHelperMissing));
}

static void rooted_kernel_callback_abi(Scenario scenario, bool serialized) {
    Invocation test(scenario, serialized);
    test.frame.synchronous_operation = +[](void* raw, const ComponentOperationPlan* operation) noexcept {
        auto& test = *static_cast<Invocation*>(raw);
        const auto& plan = *test.program->functions()[0].executable;
        const auto index = test.cursor.instruction;
        if (index >= plan.operations.size() || operation != &plan.operations[index] ||
            operation->frame() != plan.frame.get() || operation->kind() == ComponentOperationPlan::Kind::Boundary)
            return ComponentNativeHelperStatus::Rejected;
        if (test.local_status != ComponentNativeHelperStatus::Success) return test.local_status;
        // Opaque slot witness only; product tests own real roots and values.
        test.word(operation->result()) = 77; test.initialized[operation->result()] = 1;
        ++test.kernel_calls;
        return ComponentNativeHelperStatus::Success;
    };
    test.run();
    const auto index = scenario == Scenario::Mixed ? 1u : 0u;
    const auto consumed = scenario == Scenario::Mixed ? 4u : 2u;
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Return && test.kernel_calls == 1);
    VJ_TEST_REQUIRE(test.control.remaining == 10-consumed && test.word(scenario == Scenario::Mixed ? 3 : 2) == 42);
    for (const auto status : {ComponentNativeHelperStatus::Handoff, ComponentNativeHelperStatus::Rejected,
                              ComponentNativeHelperStatus::Exception}) {
        test.cursor = {0, index, UINT32_MAX, 1}; test.control = {10}; test.local_status = status;
        test.initialized[1] = 0; test.kernel_calls = 0; test.run();
        VJ_TEST_REQUIRE(test.cursor.instruction == index && !test.initialized[1] && test.kernel_calls == 0);
        VJ_TEST_REQUIRE(test.control.exit == (status == ComponentNativeHelperStatus::Handoff
            ? ComponentNativeExit::Handoff : ComponentNativeExit::HelperRejected));
        VJ_TEST_REQUIRE(test.control.remaining == (status == ComponentNativeHelperStatus::Handoff ? 10u : 9u));
        if (status == ComponentNativeHelperStatus::Handoff)
            VJ_TEST_REQUIRE(test.control.reserved == static_cast<unsigned>(scenario == Scenario::Mixed
                ? ComponentNativeHandoffReason::Capacity : ComponentNativeHandoffReason::Operation));
    }
    test.local_status = ComponentNativeHelperStatus::Success;
    test.control = {0}; test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Yield && test.cursor.instruction == index);
    test.frame.synchronous_operation = nullptr; test.control = {10}; test.run();
    VJ_TEST_REQUIRE(test.control.exit == ComponentNativeExit::Handoff && test.control.remaining == 10);
    VJ_TEST_REQUIRE(test.control.reserved == static_cast<unsigned>(ComponentNativeHandoffReason::OperationHelperMissing));
}

static void rooted_host_callback_abi(Scenario scenario, bool serialized) {
    Invocation test(scenario, serialized);
    const auto index = scenario == Scenario::HostBoundary ? 0u : 1u;
    if (index) { test.word(0)=77; test.initialized[0]=1; }
    test.cursor={0,index,UINT32_MAX,1};
    const auto operation_callback=+[](void* raw,const ComponentOperationPlan* operation) noexcept {
        auto& test=*static_cast<Invocation*>(raw);
        const auto& plan=*test.program->functions()[0].executable;
        const auto index=test.cursor.instruction;
        if (index>=plan.operations.size() || operation!=&plan.operations[index] || operation->frame()!=plan.frame.get())
            return ComponentNativeHelperStatus::Rejected;
        if (test.local_status!=ComponentNativeHelperStatus::Success) return test.local_status;
        const auto result=plan.body_owner->instructions[index].result;
        test.word(result)=77; test.initialized[result]=1; ++test.kernel_calls;
        return ComponentNativeHelperStatus::Success;
    };
    test.frame.host_operation=operation_callback;
    test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.control.remaining==8 && test.kernel_calls==1);
    VJ_TEST_REQUIRE(test.word(index+1)==42);
    for(auto status:{ComponentNativeHelperStatus::Handoff,ComponentNativeHelperStatus::Rejected,ComponentNativeHelperStatus::Exception}){
        test.cursor={0,index,UINT32_MAX,1}; test.control={10}; test.local_status=status;
        test.initialized[index]=0; test.kernel_calls=0; test.run();
        VJ_TEST_REQUIRE(test.cursor.instruction==index && !test.initialized[index] && test.kernel_calls==0);
        VJ_TEST_REQUIRE(test.control.exit==(status==ComponentNativeHelperStatus::Handoff
            ? ComponentNativeExit::Handoff : ComponentNativeExit::HelperRejected));
        VJ_TEST_REQUIRE(test.control.remaining==(status==ComponentNativeHelperStatus::Handoff ? 10u : 9u));
        if(status==ComponentNativeHelperStatus::Handoff)
            VJ_TEST_REQUIRE(test.control.reserved==static_cast<unsigned>(scenario==Scenario::HostBoundary
                ? ComponentNativeHandoffReason::HostDeferred : ComponentNativeHandoffReason::Capacity));
    }
    test.control={0}; test.run(); VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Yield);
    test.frame.host_operation=nullptr;
    test.control={10}; test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Handoff && test.control.remaining==10);
    VJ_TEST_REQUIRE(test.control.reserved==static_cast<unsigned>(ComponentNativeHandoffReason::HostHelperMissing));
}

static void trace_aggregate_callback_abi(Scenario scenario,bool serialized) {
    Invocation test(scenario,serialized);test.word(0)=77;test.initialized[0]=1;
    VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::install_trace(*test.code,test.error));
    test.selected_tier=ComponentNativeEntryTier::Trace;
    test.frame.trace_attempt=+[](void* raw)noexcept{++static_cast<Invocation*>(raw)->trace_attempts;};
    test.frame.trace_exit=+[](void* raw,ComponentNativeExit)noexcept{++static_cast<Invocation*>(raw)->trace_exits;};
    test.frame.trace_completed=+[](void* raw,std::uint64_t count)noexcept{static_cast<Invocation*>(raw)->traced+=count;};
    test.frame.synchronous_operation=+[](void* raw,const ComponentOperationPlan* operation)noexcept{
        auto& test=*static_cast<Invocation*>(raw);const auto& plan=*test.program->functions()[0].executable;
        if(test.cursor.instruction!=1 || operation!=&plan.operations[1] || !operation->nonallocating() ||
            operation->frame()!=plan.frame.get())return ComponentNativeHelperStatus::Rejected;
        if(test.local_status!=ComponentNativeHelperStatus::Success)return test.local_status;
        const bool record_read = test.program->functions()[0].executable->body_owner->instructions[1].opcode ==
            VJ_CPP_OPCODE_RECORD_PRIMITIVE;
        test.word(2)=record_read ? test.word(0) : 42;
        test.initialized[2]=1;++test.kernel_calls;return ComponentNativeHelperStatus::Success;
    };
    test.cursor={0,0,UINT32_MAX,1};test.run();
    const auto expected_result = scenario == Scenario::TraceRecord ? 77u : 42u;
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.control.remaining==7 && test.word(3)==expected_result);
    VJ_TEST_REQUIRE(test.traced==3 && test.control.trace_completed_instructions==3 && test.trace_attempts==1 && test.trace_exits==1);
    if (scenario == Scenario::TraceRecord) {
        // Both targets preserve the same projection semantics. AArch64 emits
        // the admitted inline record read directly; x86 uses the checked,
        // nonallocating operation helper as its conservative fallback.
#if defined(__aarch64__)
        VJ_TEST_REQUIRE(test.kernel_calls == 0 && test.word(2) == 77);
#else
        VJ_TEST_REQUIRE(test.kernel_calls == 1 && test.word(2) == 77);
#endif
        return;
    }
    const auto callback=test.frame.synchronous_operation;
    for(auto status:{ComponentNativeHelperStatus::Handoff,ComponentNativeHelperStatus::Rejected,ComponentNativeHelperStatus::Exception}){
        test.cursor={0,0,UINT32_MAX,1};test.control={10};test.local_status=status;test.kernel_calls=0;
        test.initialized[1]=test.initialized[2]=test.initialized[3]=0;test.traced=0;test.trace_attempts=test.trace_exits=0;test.run();
        VJ_TEST_REQUIRE(test.control.exit==(status==ComponentNativeHelperStatus::Handoff?ComponentNativeExit::Handoff:ComponentNativeExit::HelperRejected));
        VJ_TEST_REQUIRE(test.cursor.instruction==1 && test.control.remaining==(status==ComponentNativeHelperStatus::Handoff?9u:8u));
        VJ_TEST_REQUIRE(test.word(1)==0 && test.initialized[1] && !test.initialized[2] && !test.initialized[3] && test.kernel_calls==0);
        VJ_TEST_REQUIRE(test.traced==0 && test.control.trace_completed_instructions==0 && test.trace_attempts==1 && test.trace_exits==1);
    }
    test.cursor={0,0,UINT32_MAX,1};test.control={10};test.local_status=ComponentNativeHelperStatus::Handoff;
    test.traced=0;test.trace_attempts=test.trace_exits=0;test.run();
    VJ_TEST_REQUIRE(test.cursor.instruction==1 && test.control.remaining==9 && test.traced==0);
    test.local_status=ComponentNativeHelperStatus::Success;test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.control.remaining==7 && test.word(3)==42);
    VJ_TEST_REQUIRE(test.traced==2 && test.control.trace_completed_instructions==2 && test.kernel_calls==1 && test.trace_attempts==2 && test.trace_exits==2);
    test.frame.synchronous_operation=nullptr;test.cursor={0,0,UINT32_MAX,1};test.control={10};test.traced=0;test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Handoff && test.cursor.instruction==1 && test.control.remaining==9);
    VJ_TEST_REQUIRE(test.control.reserved==static_cast<unsigned>(ComponentNativeHandoffReason::OperationHelperMissing) && test.traced==0);
    test.frame.synchronous_operation=callback;
    for(unsigned budget:{0u,2u}){test.cursor={0,0,UINT32_MAX,1};test.control={budget};test.traced=0;test.kernel_calls=0;
        test.initialized[1]=test.initialized[2]=test.initialized[3]=0;test.run();
        VJ_TEST_REQUIRE(test.control.exit==(budget==0?ComponentNativeExit::Yield:ComponentNativeExit::Handoff));
        VJ_TEST_REQUIRE(test.control.reserved==(budget==0?0u:static_cast<unsigned>(ComponentNativeHandoffReason::Budget)));
        VJ_TEST_REQUIRE(test.cursor.instruction==0 && test.control.remaining==budget && !test.initialized[1] && test.traced==0 && test.kernel_calls==0);}
}
static void global_callback_abi(Scenario scenario,bool serialized) {
    Invocation test(scenario,serialized);
    const auto width=scenario==Scenario::GlobalRecord?2u:1u;
    test.word(0)=81;if(width==2)test.words[test.program->functions()[0].executable->frame->ranges().values[0].offset+1]=77;
    test.initialized[0]=1;test.cursor={0,0,UINT32_MAX,1};
    test.frame.global_operation=+[](void* raw,std::uint32_t instruction) noexcept {
        auto& test=*static_cast<Invocation*>(raw);const auto& plan=*test.program->functions()[0].executable;
        if(instruction!=test.cursor.instruction || instruction>=plan.operations.size() ||
            plan.operations[instruction].frame()!=plan.frame.get() || plan.operations[instruction].instruction()!=instruction)
            return ComponentNativeHelperStatus::Rejected;
        if(instruction==test.global_decline_at && test.local_status!=ComponentNativeHelperStatus::Success)return test.local_status;
        const auto& op=plan.body_owner->instructions[instruction];const bool store=op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL;
        if(!store && op.opcode!=VJ_CPP_OPCODE_LOAD_GLOBAL)return ComponentNativeHelperStatus::Rejected;
        const auto value=store?op.left:op.result;
        if(value>=plan.frame->ranges().values.size())return ComponentNativeHelperStatus::Rejected;
        const auto range=plan.frame->ranges().values[value];const auto width=test.program->shapes()->layouts()[range.shape].words;
        if(width>test.global_words.size() || (store?!test.initialized[value]:!test.global_ready))return ComponentNativeHelperStatus::Rejected;
        for(unsigned i=0;i<width;++i){
            if(store)test.global_words[i]=test.words[range.offset+i];
            else test.words[range.offset+i]=test.global_words[i];
        }
        if(store){++test.global_writes;test.global_ready=true;}
        else{++test.global_reads;test.initialized[value]=1;}
        return ComponentNativeHelperStatus::Success;
    };
    const auto callback=test.frame.global_operation;
    test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.control.remaining==7);
    VJ_TEST_REQUIRE(test.global_writes==1 && test.global_reads==1 && test.word(1)==81 && test.word(2)==42);
    if(width==2)VJ_TEST_REQUIRE(test.words[test.program->functions()[0].executable->frame->ranges().values[1].offset+1]==77);
    for(unsigned index:{0u,1u})for(auto status:{ComponentNativeHelperStatus::Handoff,ComponentNativeHelperStatus::Rejected,
        ComponentNativeHelperStatus::Exception,ComponentNativeHelperStatus::Activation,ComponentNativeHelperStatus::CallActivation}){
        test.cursor={0,index,UINT32_MAX,1};test.control={10};test.global_decline_at=index;test.local_status=status;
        test.global_writes=test.global_reads=0;test.initialized[1]=test.initialized[2]=0;test.run();
        VJ_TEST_REQUIRE(test.cursor.instruction==index && !test.initialized[1] && !test.initialized[2]);
        VJ_TEST_REQUIRE(test.global_writes==0 && test.global_reads==0);
        VJ_TEST_REQUIRE(test.control.exit==(status==ComponentNativeHelperStatus::Handoff?ComponentNativeExit::Handoff:ComponentNativeExit::HelperRejected));
        VJ_TEST_REQUIRE(test.control.remaining==(status==ComponentNativeHelperStatus::Handoff?10u:9u));
        if(status==ComponentNativeHelperStatus::Handoff)VJ_TEST_REQUIRE(test.control.reserved==static_cast<unsigned>(ComponentNativeHandoffReason::GlobalDeferred));
    }
    // A committed store preceding a declined read must never be replayed.
    test.cursor={0,0,UINT32_MAX,1};test.control={10};test.global_decline_at=1;test.local_status=ComponentNativeHelperStatus::Handoff;
    test.global_writes=test.global_reads=0;test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Handoff && test.cursor.instruction==1 && test.control.remaining==9);
    VJ_TEST_REQUIRE(test.global_writes==1 && test.global_reads==0);
    test.local_status=ComponentNativeHelperStatus::Success;test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.control.remaining==7 && test.global_writes==1 && test.global_reads==1);
    test.cursor={0,0,UINT32_MAX,1};test.control={0};test.run();VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Yield);
    test.frame.global_operation=nullptr;test.control={10};test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Handoff && test.control.remaining==10 && test.cursor.instruction==0);
    VJ_TEST_REQUIRE(test.control.reserved==static_cast<unsigned>(ComponentNativeHandoffReason::OperationHelperMissing));
    if(scenario==Scenario::GlobalInt){
        auto trace=ComponentTracePlan::build(test.program,0,test.error);VJ_TEST_REQUIRE(trace);
        for(const auto& region:trace->regions())VJ_TEST_REQUIRE(region.first_instruction==2 && region.instruction_count==1);
        VJ_TEST_REQUIRE(ComponentNativeInvocationFixture::install_trace(*test.code,test.error));
        test.selected_tier=ComponentNativeEntryTier::Trace;
        test.frame.global_operation=callback;test.frame.trace_completed=+[](void* raw,std::uint64_t count)noexcept{
            static_cast<Invocation*>(raw)->traced+=count;};
        test.cursor={0,0,UINT32_MAX,1};test.control={10};test.global_writes=test.global_reads=0;
        test.global_decline_at=UINT32_MAX;test.global_ready=false;test.initialized[1]=test.initialized[2]=0;test.run();
        VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.control.remaining==7);
        VJ_TEST_REQUIRE(test.global_writes==1 && test.global_reads==1 && test.traced==1 && test.word(2)==42);
    }
}
static void invocation_callback_abi(Scenario scenario,bool serialized) {
    Invocation test(scenario,serialized);
    const bool closure=scenario==Scenario::Closure;
    const auto index=closure?0u:1u;
    test.cursor={0,index,UINT32_MAX,1};
    if(!closure){test.word(0)=1;test.initialized[0]=1;}
    const auto callback=+[](void* raw,std::uint32_t instruction) noexcept {
        auto& test=*static_cast<Invocation*>(raw);
        const auto& body=*test.program->functions()[0].executable->body_owner;
        if(instruction!=test.cursor.instruction || instruction>=body.instructions.size())
            return ComponentNativeHelperStatus::Rejected;
        const auto status=test.local_status;
        if(status==ComponentNativeHelperStatus::Success){
            const auto result=body.instructions[instruction].result;
            test.word(result)=77;test.initialized[result]=1;++test.kernel_calls;
            test.control.remaining-=2;
        }else if(status==ComponentNativeHelperStatus::Activation || status==ComponentNativeHelperStatus::CallActivation){
            test.control.remaining-=2;
            if(status==ComponentNativeHelperStatus::Activation)++test.cursor.instruction;
        }
        return status;
    };
    test.frame.indirect_call=callback;test.frame.closure_operation=callback;
    test.frame.direct_call=+[](void* raw,std::uint32_t instruction,std::uint32_t target) noexcept {
        auto& test=*static_cast<Invocation*>(raw);
        if(target!=1)return ComponentNativeHelperStatus::Rejected;
        return test.frame.indirect_call(raw,instruction);
    };
    test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Return && test.control.remaining==6 && test.kernel_calls==1);
    VJ_TEST_REQUIRE(test.word(index+1)==42);
    for(auto status:{ComponentNativeHelperStatus::Handoff,ComponentNativeHelperStatus::Rejected,ComponentNativeHelperStatus::Exception,
                    ComponentNativeHelperStatus::Activation,ComponentNativeHelperStatus::CallActivation}){
        if(closure && (status==ComponentNativeHelperStatus::Activation || status==ComponentNativeHelperStatus::CallActivation))continue;
        test.cursor={0,index,UINT32_MAX,1};test.control={10};test.local_status=status;test.kernel_calls=0;
        test.initialized[index]=0;test.initialized[index+1]=0;test.run();
        const bool activation=status==ComponentNativeHelperStatus::Activation || status==ComponentNativeHelperStatus::CallActivation;
        VJ_TEST_REQUIRE(test.control.exit==(activation?ComponentNativeExit::Continue:
            status==ComponentNativeHelperStatus::Handoff?ComponentNativeExit::Handoff:ComponentNativeExit::HelperRejected));
        VJ_TEST_REQUIRE(test.cursor.instruction==index+(status==ComponentNativeHelperStatus::Activation?1:0));
        VJ_TEST_REQUIRE(test.control.remaining==(activation?7u:status==ComponentNativeHelperStatus::Handoff?10u:9u));
        if(status==ComponentNativeHelperStatus::Handoff)
            VJ_TEST_REQUIRE(test.control.reserved==static_cast<unsigned>(closure?ComponentNativeHandoffReason::ClosureDeferred:
                scenario==Scenario::ManagedDirect?ComponentNativeHandoffReason::DirectCall:ComponentNativeHandoffReason::IndirectCall));
        VJ_TEST_REQUIRE(!test.initialized[index] && !test.initialized[index+1] && test.kernel_calls==0);
    }
    test.cursor={0,index,UINT32_MAX,1};test.control={0};test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Yield);
    test.frame.direct_call=nullptr;test.frame.indirect_call=nullptr;test.frame.closure_operation=nullptr;
    test.control={10};test.run();
    VJ_TEST_REQUIRE(test.control.exit==ComponentNativeExit::Handoff && test.control.remaining==10 && test.cursor.instruction==index);
    VJ_TEST_REQUIRE(test.control.reserved==static_cast<unsigned>(ComponentNativeHandoffReason::OperationHelperMissing));
}

static void fallback_requires_checked_progress() {
    const ComponentNativeCursor start{2, 17, 1, 1};
    for (unsigned field=0; field<4; ++field) {
        ComponentNativeFallback state;
        VJ_TEST_REQUIRE(!state.blocked()); state.handoff(start);
        VJ_TEST_REQUIRE(state.blocked() && !state.resume_after_checked_progress(start));
        auto next = start;
        if (field==0) ++next.block;
        if (field==1) ++next.instruction;
        if (field==2) ++next.predecessor;
        if (field==3) next.entered=0;
        VJ_TEST_REQUIRE(state.resume_after_checked_progress(next) && !state.blocked());
        state.deoptimize();
        VJ_TEST_REQUIRE(state.blocked() && !state.resume_after_checked_progress(start));
        state.handoff(next);
        VJ_TEST_REQUIRE(state.blocked() && !state.resume_after_checked_progress(start));
    }
    ComponentNativeFallback next_activation; VJ_TEST_REQUIRE(!next_activation.blocked());
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--trace-record") {
        trace_aggregate_callback_abi(Scenario::TraceRecord, false);
        trace_aggregate_callback_abi(Scenario::TraceRecord, true);
        return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--trace-array") {
        trace_aggregate_callback_abi(Scenario::TraceArray, false);
        trace_aggregate_callback_abi(Scenario::TraceArray, true);
        return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--publication-lifetime") {
        concurrent_version_publication_keeps_old_code_alive(false);
        concurrent_version_publication_keeps_old_code_alive(true);
        std::cout << "component native publication lifetime tests passed\n";
        return 0;
    }
    for(auto scenario:{Scenario::TraceRecord,Scenario::TraceArray})
        for(bool serialized:{false,true})trace_aggregate_callback_abi(scenario,serialized);
    for(auto scenario:{Scenario::GlobalInt,Scenario::GlobalString,Scenario::GlobalRecord})
        for(bool serialized:{false,true})global_callback_abi(scenario,serialized);
    for(auto scenario:{Scenario::ManagedDirect,Scenario::ManagedIndirect,Scenario::Closure})
        for(bool serialized:{false,true})invocation_callback_abi(scenario,serialized);
    for(auto scenario:{Scenario::HostBoundary,Scenario::HostString})
        for(bool serialized:{false,true})rooted_host_callback_abi(scenario,serialized);
    for (const auto scenario : {Scenario::Mixed, Scenario::KernelRecord, Scenario::KernelArray})
        for (const bool serialized : {false, true}) rooted_kernel_callback_abi(scenario, serialized);
    fallback_requires_checked_progress();
    invalidated_native_plan_preserves_checked_fallback(false);
    invalidated_native_plan_preserves_checked_fallback(true);
    mixed_cursor_resumes(false);
    mixed_cursor_resumes(true);
    cursor_boundaries(false);
    cursor_boundaries(true);
    trace_callback_preserves_cursor(false);
    trace_callback_preserves_cursor(true);
    optimized_and_trace_versions_dispatch_independently(false);
    optimized_and_trace_versions_dispatch_independently(true);
    invalidated_versions_keep_exact_frame_owner(false);
    invalidated_versions_keep_exact_frame_owner(true);
    native_execution_survives_concurrent_plan_invalidation(false);
    native_execution_survives_concurrent_plan_invalidation(true);
    stale_native_versions_are_not_published(false);
    stale_native_versions_are_not_published(true);
    retained_version_limit_preserves_old_code(false);
    retained_version_limit_preserves_old_code(true);
    concurrent_version_publication_keeps_old_code_alive(false);
    concurrent_version_publication_keeps_old_code_alive(true);
    for (const auto scenario : {Scenario::LocalString, Scenario::LocalRecord})
        for (const bool serialized : {false, true}) managed_local_callback_abi(scenario, serialized);
    std::cout << "component native cursor tests passed (28 prior scenarios and managed local callback matrix)\n";
}
