#include "vj/language_primitives.hpp"

#include <cassert>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace vj::engine::cpp;

namespace {
void configure(const char* value) {
#ifdef _WIN32
    assert(_putenv_s("VJ_CPP_VALUE_FLOW_PROFILE_FILE", value ? value : "") == 0);
#else
    assert((value ? setenv("VJ_CPP_VALUE_FLOW_PROFILE_FILE", value, 1)
                  : unsetenv("VJ_CPP_VALUE_FLOW_PROFILE_FILE")) == 0);
#endif
}
struct RestoreEnvironment {
    std::optional<std::string> previous;
    RestoreEnvironment() {
        if (const char* value = std::getenv("VJ_CPP_VALUE_FLOW_PROFILE_FILE")) previous = value;
    }
    ~RestoreEnvironment() { configure(previous ? previous->c_str() : nullptr); }
};
}

int main() {
    RestoreEnvironment environment;
    configure(nullptr);
    {
        ValueStore disabled;
        assert(!disabled.value_flow_profile_enabled());
        assert(!disabled.value_flow_counts());
    }
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-value-flow-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".jsonl");
    assert(!std::filesystem::exists(path));
    configure(path.string().c_str());
    std::uint32_t owner = 0;
    {
        ValueStore values;
        owner = values.arena_id();
        std::string error;
        const auto layouts = values.register_aggregate_layouts(std::array{
            AggregateLayout{AggregateKind::Array, {{ValueKind::Int}}},
            AggregateLayout{AggregateKind::Record, {{ValueKind::Array, 1}}}}, error);
        assert(layouts && layouts->size() == 2);
        const auto invoke = [&](bool array, std::uint32_t operation, std::uint32_t layout,
                                std::initializer_list<VjValue> arguments, VjValue& result) {
            const auto opcode = array ? Opcode::ArrayPrimitive : Opcode::RecordPrimitive;
            const auto leaf = bind_aggregate_leaf(opcode, operation);
            assert(leaf);
            return execute_aggregate_primitive(values, opcode,
                operation, layout, std::span(arguments.begin(), arguments.size()), result, error, leaf);
        };
        assert(!bind_aggregate_leaf(Opcode::CallHost, 1));
        assert(!bind_aggregate_leaf(Opcode::RecordPrimitive, 6));
        assert(!bind_aggregate_leaf(Opcode::ArrayPrimitive, 8));
        const VjValue one{VJ_VALUE_INT, 0, 1}, two{VJ_VALUE_INT, 0, 2};
        const VjValue zero{VJ_VALUE_INT, 0, 0}, nine{VJ_VALUE_INT, 0, 9};
        VjValue array{}, record{}, borrowed{}, read{}, record_copy{}, array_copy{}, ignored{};
        assert(invoke(true, 1, 1, {one, two}, array) == VJ_STATUS_OK);
        assert(invoke(false, 1, 2, {array}, record) == VJ_STATUS_OK);
        assert(invoke(false, 5, 2, {record, zero}, borrowed) == VJ_STATUS_OK);
        assert(invoke(false, 2, 2, {record, zero}, read) == VJ_STATUS_OK);
        assert(invoke(false, 4, 2, {record}, record_copy) == VJ_STATUS_OK);
        assert(invoke(true, 4, 1, {array}, array_copy) == VJ_STATUS_OK);
        assert(invoke(true, 3, 1, {array_copy, zero, nine}, ignored) == VJ_STATUS_OK);
        array_copy = ignored;
        assert(values.inspect_array_element(array, 0, error)->payload == 1);
        assert(values.inspect_array_element(array_copy, 0, error)->payload == 9);
        assert(invoke(false, 3, 2, {record_copy, zero, array_copy}, ignored) == VJ_STATUS_OK);
        record_copy = ignored;
        const auto unchanged = values.inspect_record_field(record, 2, 0, error);
        assert(unchanged && values.inspect_array_element(*unchanged, 0, error)->payload == 1);
        const auto changed = values.inspect_record_field(record_copy, 2, 0, error);
        assert(changed && values.inspect_array_element(*changed, 0, error)->payload == 9);
        const VjValue negative{VJ_VALUE_INT, 0, static_cast<std::uint64_t>(-1)};
        assert(invoke(true, 2, 1, {array, negative}, ignored) == VJ_STATUS_FAILED);
        auto foreign = array; foreign.auxiliary = owner + 1;
        assert(!values.copy_value(foreign, error));
        auto counts = values.value_flow_counts();
        assert(counts && !counts->saturated);
        assert(values.allocation_count() == 4);
        assert(counts->allocations[1] == 2 && counts->allocations[3] == 2);
        assert(counts->copies[0] == 3 && counts->copies[2] == 4 && counts->copies[4] == 1);
        assert(counts->detachments[0] == 0 && counts->detachments[1] == 0);
        assert(counts->rejected_copy_handles == 1);
        assert(counts->primitive_allocations[0][1] == 1);
        assert(counts->primitive_allocations[0][2] == 0);
        assert(counts->primitive_allocations[0][3] == 1);
        assert(counts->primitive_allocations[0][4] == 0);
        assert(counts->primitive_allocations[0][5] == 0);
        assert(counts->primitive_allocations[1][1] == 1 && counts->primitive_allocations[1][4] == 0);
        assert(counts->primitive_calls[1][2] == 1 && counts->primitive_failures[1][2] == 1);
        ValueStore moved(std::move(values));
        assert(!values.value_flow_profile_enabled() && !values.value_flow_counts());
        assert(moved.value_flow_counts()->allocations == counts->allocations);
        configure(nullptr);
        ValueStore assigned;
        configure(path.string().c_str());
        assigned = std::move(moved);
        assert(!moved.value_flow_profile_enabled() && !moved.value_flow_counts());
        assert(assigned.value_flow_counts()->allocations == counts->allocations);
    }
    std::ifstream stream(path);
    assert(stream.is_open());
    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    assert(text.find("\"totalLogicalAllocations\":4") != std::string::npos);
    assert(text.find("\"arena\":" + std::to_string(owner)) != std::string::npos);
    assert(text.find('\n') == text.size() - 1 && text.find('\n', text.find('\n') + 1) == std::string::npos);
    stream.close();
    assert(std::fputs(text.c_str(), stdout) >= 0);
    // Windows requires all readers closed before removal.
    std::filesystem::remove(path);
}
