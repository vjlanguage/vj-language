#pragma once

#include "vj/checked_component_program.hpp"
#include "require.hpp"
#include <iostream>
#include <limits>

namespace vj::engine::cpp::test {

inline CheckedTypeNode http_node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode node;
    node.kind = kind;
    node.children.assign(children.begin(), children.end());
    return node;
}

inline CheckedTypeNode http_record(std::vector<std::uint32_t> children,
    std::initializer_list<const char*> names) {
    auto node = http_node(IR_TYPE_STRUCT, std::move(children));
    for (const auto* name : names) node.field_names.emplace_back(name);
    return node;
}

inline std::shared_ptr<const CheckedComponentProgram> component_http_program(
    std::string fifo = {}, unsigned status = 201, bool source_entry = false,
    bool indirect = false, bool initializer_service = false, unsigned port = 0,
    bool optimized_helper = false, bool checked_host_fallback_helper = false,
    std::string listen_host = "127.0.0.1") {
    (void)fifo;
    (void)indirect;
    (void)initializer_service;
    std::string error;

    // One canonical host graph. Identity numbers are graph-local and are
    // published only after every host nominal and callable shape is present.
    // 0..19 are stable protocol/scalar/function shapes; 20 is the clock
    // sleep signature used by the checked fallback fixture.
    std::vector<CheckedTypeNode> nodes{
        http_node(IR_TYPE_VOID),                                      // 0
        http_node(IR_TYPE_I1),                                       // 1
        http_node(IR_TYPE_I64),                                      // 2
        http_node(IR_TYPE_STRING),                                   // 3
        http_node(IR_TYPE_BYTES),                                    // 4
        http_node(IR_TYPE_NULLABLE, {3}),                            // 5 NullableString
        http_node(IR_TYPE_ARRAY, {7}),                              // 6 Header[]
        http_record({3, 3}, {"name", "value"}),                    // 7 Header
        http_node(IR_TYPE_ARRAY, {12}),                             // 8 Part[]
        http_record({3, 3, 3, 6, 3, 4, 8, 5, 3, 1, 3, 21, 21, 3, 2, 2, 2, 24}, // 9 Request
            {"method", "path", "query", "headers", "body", "bodyBytes",
             "multipartParts", "multipartError", "remoteAddress", "isSecure", "url", "rawHeaders",
             "rawTrailers", "httpVersion", "httpVersionMajor", "httpVersionMinor", "bodyStreamToken",
             "nodeRequest"}),
        http_record({2, 6, 3, 3, 1, 22},
            {"status", "headers", "body", "filePath", "removeFileAfterOpen", "bodyBytes"}), // 10 Response
        http_record({3, 2, 2, 2, 2}, {"host", "port", "maxRequestBodyBytes",
            "keepAliveTimeout", "keepAliveTimeoutBuffer"}), // 11 Config
        http_record({3, 5, 5, 5, 4},                                 // 12 Part
            {"fieldName", "fileName", "contentType", "text", "bytes"}),
        http_node(IR_TYPE_TASK, {0}),                               // 13 Task<Void>
        http_node(IR_TYPE_TASK, {10}),                              // 14 Task<Response>
        http_node(IR_TYPE_FUNCTION, {14, 9}),                       // 15 Handler
        http_node(IR_TYPE_FUNCTION, {13, 11, 15}),                  // 16 HttpServe
        http_node(IR_TYPE_TASK, {2}),                               // 17 Task<Int>
        http_node(IR_TYPE_FUNCTION, {17}),                          // 18 Entry
        http_node(IR_TYPE_FUNCTION, {2}),                           // 19 synchronous Entry
        http_node(IR_TYPE_FUNCTION, {13, 2}),                      // 20 ClockSleep
        http_node(IR_TYPE_ARRAY, {3}),                             // 21 String[]
        http_node(IR_TYPE_NULLABLE, {4}),                          // 22 NullableBytes
        http_record({2}, {"token"}),                               // 23 NodeValue
        http_node(IR_TYPE_NULLABLE, {23}),                          // 24 NullableNodeValue
    };
    nodes[23].name = "Value";
    nodes[23].defining_module = "std.nodeTypesTypes";
    nodes[23].has_declaration_offset = true;
    auto graph = CheckedTypeGraph::admit_owned(std::move(nodes),
        {9, 10, 11, 13, 14, 15, 16, 17, 18, 19, 20, 23}, error);
    VJ_TEST_REQUIRE(graph);

    CheckedProgramTables tables;
    tables.checked_types_ = std::move(*graph);
    auto plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error);
    VJ_TEST_REQUIRE(plan);
    tables.host_nominals_ = {
        {static_cast<unsigned>(VJCompilerHostType::HttpRequest), 9},
        {static_cast<unsigned>(VJCompilerHostType::HttpHeader), 7},
        {static_cast<unsigned>(VJCompilerHostType::HttpMultipartPart), 12},
        {static_cast<unsigned>(VJCompilerHostType::HttpResponse), 10},
        {static_cast<unsigned>(VJCompilerHostType::HttpServerConfig), 11},
        {static_cast<unsigned>(VJCompilerHostType::NodeValue), 23},
    };
    tables.host_signatures_ = {
        {static_cast<unsigned>(VJCompilerHostIdentity::HttpServe), 16},
    };
    if (checked_host_fallback_helper)
        tables.host_signatures_.emplace(
            static_cast<unsigned>(VJCompilerHostIdentity::ClockSleep), 20);
    tables.function_names_ = {"entry", "handler"};
    const bool has_helper = optimized_helper || checked_host_fallback_helper;
    if (optimized_helper) tables.function_names_.emplace_back("optimizedHandlerStatus");
    else if (checked_host_fallback_helper) tables.function_names_.emplace_back("checkedTaskCloseFallbackStatus");
    tables.functions_.resize(has_helper ? 3 : 2);
    tables.function_signatures_ = {
        *tables.checked_types_.identity(source_entry ? 18 : 19),
        *tables.checked_types_.identity(15)};
    tables.function_results_ = {
        *tables.checked_types_.identity(2), *tables.checked_types_.identity(10)};
    if (has_helper) {
        tables.function_signatures_.push_back(*tables.checked_types_.identity(19));
        tables.function_results_.push_back(*tables.checked_types_.identity(2));
    }
    VJ_TEST_REQUIRE(tables.literals_.append("ok", error) == 0);

    auto& handler = tables.functions_[1];
    handler.descriptor.value_count = has_helper ? 11 : 9;
    handler.descriptor.local_count = 1;
    handler.descriptor.result_type = VJ_CPP_SCALAR_HANDLE;
    handler.descriptor.asynchronous = 1;
    handler.parameters = {{0, VJ_CPP_SCALAR_HANDLE, 0}};
    handler.instructions = {
        {.opcode = VJ_CPP_OPCODE_ARRAY_PRIMITIVE, .result = 1,
            .result_type = VJ_CPP_SCALAR_HANDLE,
            .local_slot = *plan->layout(6), .immediate = 1},
        {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 5,
            .result_type = VJ_CPP_SCALAR_INT, .immediate = 4},
        {.opcode = VJ_CPP_OPCODE_RECORD_PRIMITIVE, .result = 2,
            .result_type = VJ_CPP_SCALAR_STRING,
            .local_slot = *plan->layout(9), .immediate = 2,
            .first_call_argument = 0, .call_argument_count = 2},
        {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 3,
            .result_type = VJ_CPP_SCALAR_INT, .immediate = static_cast<std::int64_t>(status)},
    };
    if (has_helper) {
        handler.instructions.push_back({.opcode = VJ_CPP_OPCODE_FUNCTION_ID, .result = 6,
            .result_type = VJ_CPP_SCALAR_FUNCTION, .immediate = 2, .target_function = 2});
        handler.instructions.push_back({.opcode = VJ_CPP_OPCODE_CALL_DIRECT, .result = 7,
            .result_type = VJ_CPP_SCALAR_INT, .left = 6, .target_function = 2});
    }
    const auto response_body_slot = has_helper ? 8u : 6u;
    const auto response_file_flag_slot = has_helper ? 9u : 7u;
    const auto response_bytes_slot = has_helper ? 10u : 8u;
    handler.instructions.push_back({.opcode = VJ_CPP_OPCODE_STRING_CONSTANT, .result = response_body_slot,
        .result_type = VJ_CPP_SCALAR_STRING, .immediate = *tables.literals_.append("", error)});
    handler.instructions.push_back({.opcode = VJ_CPP_OPCODE_BOOL_CONSTANT, .result = response_file_flag_slot,
        .result_type = VJ_CPP_SCALAR_BOOL, .immediate = 0});
    handler.instructions.push_back({.opcode = VJ_CPP_OPCODE_CALL_HOST, .result = response_bytes_slot,
        .result_type = VJ_CPP_SCALAR_NULLABLE_HANDLE,
        .host_module_index = optional_runtime_module,
        .host_function_ordinal = static_cast<unsigned>(OptionalOperation::None),
        .host_result_type_index = 0,
        .call_argument_count = 0});
    handler.instructions.push_back({.opcode = VJ_CPP_OPCODE_RECORD_PRIMITIVE, .result = 4,
            .result_type = VJ_CPP_SCALAR_HANDLE,
            .local_slot = *plan->layout(10), .immediate = 1,
            .first_call_argument = 2, .call_argument_count = 6});
    handler.call_arguments = {{0}, {5}, {has_helper ? 7u : 3u}, {1}, {2},
        {response_body_slot}, {response_file_flag_slot}, {response_bytes_slot}};
    handler.blocks = {{.instruction_count = static_cast<std::uint32_t>(handler.instructions.size()),
        .terminator = {.kind = VJ_CPP_TERMINATOR_RETURN, .value = 4,
            .result_type = VJ_CPP_SCALAR_HANDLE}}};

    if (has_helper) {
        auto& helper = tables.functions_[2];
        helper.descriptor.value_count = 4;
        helper.descriptor.result_type = VJ_CPP_SCALAR_INT;
        if (checked_host_fallback_helper) {
            helper.instructions = {
                {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 0,
                    .result_type = VJ_CPP_SCALAR_INT, .immediate = 0},
                {.opcode = VJ_CPP_OPCODE_CALL_HOST, .result = 1,
                    .result_type = VJ_CPP_SCALAR_TASK,
                    .host_module_index = vj_clock_host_module,
                    .host_function_ordinal = static_cast<unsigned>(VJCompilerHostIdentity::ClockSleep),
                    .host_result_type_index = static_cast<unsigned>(VJCompilerHostType::VoidTask),
                    .first_call_argument = 0, .call_argument_count = 1},
                {.opcode = VJ_CPP_OPCODE_TASK_CLOSE, .result = 2,
                    .result_type = VJ_CPP_SCALAR_BOOL, .left = 1},
                {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 3,
                    .result_type = VJ_CPP_SCALAR_INT, .immediate = static_cast<std::int64_t>(status)},
            };
            helper.call_arguments = {{0}};
        } else {
            helper.instructions = {
                {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 0,
                    .result_type = VJ_CPP_SCALAR_INT, .immediate = static_cast<std::int64_t>(status)},
                {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 1,
                    .result_type = VJ_CPP_SCALAR_INT, .immediate = 0},
                {.opcode = VJ_CPP_OPCODE_ADD_INT, .result = 2,
                    .result_type = VJ_CPP_SCALAR_INT, .left = 0, .right = 1},
                {.opcode = VJ_CPP_OPCODE_ADD_INT, .result = 3,
                    .result_type = VJ_CPP_SCALAR_INT, .left = 2, .right = 1},
            };
        }
        helper.blocks = {{.instruction_count = 4,
            .terminator = {.kind = VJ_CPP_TERMINATOR_RETURN, .value = 3,
                .result_type = VJ_CPP_SCALAR_INT}}};
    }

    auto& entry = tables.functions_[0];
    if (!source_entry) {
        entry.descriptor.value_count = 1;
        entry.descriptor.result_type = VJ_CPP_SCALAR_INT;
        entry.instructions = {{.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 0,
            .result_type = VJ_CPP_SCALAR_INT, .immediate = 0}};
        entry.blocks = {{.instruction_count = 1,
            .terminator = {.kind = VJ_CPP_TERMINATOR_RETURN, .value = 0,
                .result_type = VJ_CPP_SCALAR_INT}}};
    } else {
        entry.descriptor.value_count = 9;
        entry.descriptor.result_type = VJ_CPP_SCALAR_INT;
        entry.descriptor.asynchronous = 1;
        const auto host = static_cast<unsigned>(VJCompilerHostIdentity::HttpServe);
        entry.instructions = {
            {.opcode = VJ_CPP_OPCODE_STRING_CONSTANT, .result = 0,
                .result_type = VJ_CPP_SCALAR_STRING,
                .immediate = *tables.literals_.append(listen_host, error)},
            {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 1,
                .result_type = VJ_CPP_SCALAR_INT, .immediate = static_cast<std::int64_t>(port)},
            {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 2,
                .result_type = VJ_CPP_SCALAR_INT, .immediate = 16 * 1024 * 1024},
            {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 3,
                .result_type = VJ_CPP_SCALAR_INT, .immediate = 5000},
            {.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 4,
                .result_type = VJ_CPP_SCALAR_INT, .immediate = 1000},
            {.opcode = VJ_CPP_OPCODE_RECORD_PRIMITIVE, .result = 5,
                .result_type = VJ_CPP_SCALAR_HANDLE,
                .local_slot = *plan->layout(11), .immediate = 1,
                .first_call_argument = 0, .call_argument_count = 5},
            {.opcode = VJ_CPP_OPCODE_FUNCTION_ID, .result = 6,
                .result_type = VJ_CPP_SCALAR_FUNCTION, .immediate = 1,
                .target_function = 1},
            {.opcode = VJ_CPP_OPCODE_CALL_HOST, .result = 7,
                .result_type = VJ_CPP_SCALAR_TASK,
                .host_module_index = vj_http_host_module,
                .host_function_ordinal = host,
                .host_result_type_index = static_cast<unsigned>(VJCompilerHostType::VoidTask),
                .first_call_argument = 5, .call_argument_count = 2},
            {.opcode = VJ_CPP_OPCODE_RESUME_VALUE,
                .result = std::numeric_limits<std::uint32_t>::max(),
                .result_type = VJ_CPP_SCALAR_VOID},
        };
        entry.call_arguments = {{0}, {1}, {2}, {3}, {4}, {5}, {6}};
        entry.blocks = {{.instruction_count = 8,
                .terminator = {.kind = VJ_CPP_TERMINATOR_SUSPEND, .value = 7,
                .first_block = 1, .result_type = VJ_CPP_SCALAR_VOID,
                .result_type_index = *tables.checked_types_.identity(0)}},
            {.id = 1, .first_instruction = 8, .instruction_count = 2,
             .terminator = {.kind = VJ_CPP_TERMINATOR_RETURN, .value = 6,
                 .result_type = VJ_CPP_SCALAR_INT}}};
        // The source result is the ordinary integer 42 after service startup.
        entry.instructions.push_back({.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 8,
            .result_type = VJ_CPP_SCALAR_INT, .immediate = 42});
        entry.blocks[1].terminator.value = 8;
    }

    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
    if (!source) std::cerr << error << '\n';
    VJ_TEST_REQUIRE(source);
    auto program = CheckedComponentProgram::freeze(source, 4096, error);
    if (!program) std::cerr << error << '\n';
    VJ_TEST_REQUIRE(program);
    return program;
}

inline std::shared_ptr<const CheckedComponentProgram> component_http_program(
    unsigned optional_form) {
    (void)optional_form;
    return component_http_program();
}

} // namespace vj::engine::cpp::test
