#pragma once

#include "vj/component_heap.hpp"
#include "vj/component_native_callable.hpp"

namespace vj::engine::cpp {

class ComponentCallableName final {
public:
    static bool compute(const CheckedComponentProgram& program, ComponentHeap& heap,
        std::uint32_t any_type_word, std::span<const std::uint64_t> argument,
        std::uint32_t result_word, std::uint64_t& output, std::string& error) {
        if (argument.size() != 1 || any_type_word == 0) {
            error = "String callable-name host requires one checked Any value";
            return false;
        }
        const auto value = heap.any_view(any_type_word - 1,
            {VJ_VALUE_HEAP_HANDLE, heap.arena_id(), argument[0]}, error);
        if (!value) return false;

        const auto& graph = program.shapes()->graph();
        const auto& dynamic = graph.nodes()[value->dynamic_type_word - 1];
        std::string name;
        if (dynamic.kind == IR_TYPE_FUNCTION && value->words.size() == 1) {
            const auto payload = value->words[0];
            if (ComponentNativeCallable::is_native(payload)) {
                const auto identity = ComponentNativeCallable::lookup(program, payload, error);
                if (!identity) return false;
                const auto* contract = vj_compiler_host_contract(
                    static_cast<VJCompilerHostIdentity>(identity->function.function_ordinal));
                if (!contract) {
                    error = "native callable has no admitted display name";
                    return false;
                }
                name = contract->name;
            } else {
                const auto names = program.source()->function_names();
                if (payload >= names.size()) {
                    error = "function value has no admitted source name";
                    return false;
                }
                const auto& source_name = names[static_cast<std::size_t>(payload)];
                name.assign(source_name.data(), source_name.size());
            }
        } else {
            name = "<fn>";
        }

        const auto result = heap.make_string(result_word, name, error);
        if (!result) return false;
        output = result->payload;
        return true;
    }
};

}
