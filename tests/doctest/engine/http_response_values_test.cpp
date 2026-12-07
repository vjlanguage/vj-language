#include "doctest/doctest.h"
#include "vj/http_response_values.hpp"
using namespace vj::engine::cpp;
TEST_CASE("HTTP response values enforce checked owner schemas") {
    IRType text{}, integer{}, boolean{}, bytes{}, nullable_bytes{}, header{}, headers{}, response{};
    text.kind = IR_TYPE_STRING;
    integer.kind = IR_TYPE_I64;
    boolean.kind = IR_TYPE_I1;
    bytes.kind = IR_TYPE_BYTES;
    nullable_bytes.kind = IR_TYPE_NULLABLE; nullable_bytes.nullable_inner = &bytes;
    header.kind = response.kind = IR_TYPE_STRUCT;
    header.name = const_cast<char*>("Header"); header.name_length = 6;
    response.name = const_cast<char*>("Response"); response.name_length = 8;
    header.defining_module_path = response.defining_module_path = const_cast<char*>("/checked/std/httpTypes.vj");
    header.has_declaration_offset = response.has_declaration_offset = true;
    header.declaration_offset = 12; response.declaration_offset = 99;
    char* header_names[] = {const_cast<char*>("value"), const_cast<char*>("name")};
    IRType* header_types[] = {&text, &text};
    header.struct_type.field_names = header_names;
    header.struct_type.field_types = header_types;
    header.struct_type.field_count = 2;
    headers.kind = IR_TYPE_ARRAY; headers.array.element_type = &header;
    char* response_names[] = {const_cast<char*>("body"), const_cast<char*>("headers"), const_cast<char*>("status"),
        const_cast<char*>("filePath"), const_cast<char*>("removeFileAfterOpen"), const_cast<char*>("bodyBytes")};
    IRType* response_types[] = {&text, &headers, &integer, &text, &boolean, &nullable_bytes};
    response.struct_type.field_names = response_names;
    response.struct_type.field_types = response_types;
    response.struct_type.field_count = 6;
    IRCompilerHostNominal anchor{static_cast<std::uint32_t>(VJCompilerHostType::HttpResponse), &response};
    IRModule module{};
    module.compiler_host_nominals = &anchor;
    module.compiler_host_nominal_count = 1;
    const IRType* roots[] = {&response};
    std::unordered_map<const IRType*, std::uint32_t> ids;
    std::string error;
    auto graph = CheckedTypeGraph::capture(roots, error, &ids);
    REQUIRE((graph));
    ValueStore values;
    auto layouts = CheckedAggregateLayouts::bind(*graph, values, error);
    REQUIRE((layouts));
    auto contract = HttpResponseValues::bind(module, *graph, *layouts, values, error);
    REQUIRE((contract));
    IRModule unanchored{};
    REQUIRE((!HttpResponseValues::bind(unanchored, *graph, *layouts, values, error)));
    ++response.declaration_offset;
    REQUIRE((!HttpResponseValues::bind(module, *graph, *layouts, values, error)));
    --response.declaration_offset;
    ++header.declaration_offset;
    REQUIRE((!HttpResponseValues::bind(module, *graph, *layouts, values, error)));
    --header.declaration_offset;
    const auto response_layout = *layouts->layout(ids.at(&response), values);
    const auto header_layout = *layouts->layout(ids.at(&header), values);
    const auto headers_layout = *layouts->layout(ids.at(&headers), values);
    const auto name = *values.make_string("X-Example", error);
    const auto value = *values.make_string("one", error);
    const VjValue header_fields[] = {value, name};
    const auto field = *values.make_record(header_layout, header_fields, error);
    const VjValue duplicate_fields[] = {field, field};
    const auto list = *values.make_typed_array(headers_layout, duplicate_fields, error);
    const auto body = *values.make_string(std::string("a\0b", 3), error);
    const VjValue fields[] = {body, list, {VJ_VALUE_INT, 0, 201}, *values.make_string("", error),
        {VJ_VALUE_BOOL, 0, 0}, {VJ_VALUE_NULL, 0, 0}};
    auto source = *values.make_record(response_layout, fields, error);
    const auto allocations = values.allocation_count();
    const auto output = contract->read(values, source, error);
    REQUIRE((output && output->status == 201 && output->body == std::string("a\0b", 3)));
    REQUIRE((output->file_path.empty() && !output->remove_file_after_open));
    REQUIRE((output->headers.size() == 2 && output->headers[0].first == "X-Example"));
    REQUIRE((values.allocation_count() == allocations));
    const std::uint8_t binary_data[]{0, 255, 'V', 'J'};
    const auto binary_value = *values.make_bytes(binary_data, error);
    const auto empty_text = *values.make_string("", error);
    const VjValue binary_fields[]{empty_text, list, {VJ_VALUE_INT, 0, 200}, empty_text,
        {VJ_VALUE_BOOL, 0, 0}, binary_value};
    const auto binary_source = *values.make_record(response_layout, binary_fields, error);
    const auto binary_output = contract->read(values, binary_source, error);
    REQUIRE((binary_output && binary_output->body.view() == std::string_view(reinterpret_cast<const char*>(binary_data), sizeof(binary_data))));
    REQUIRE((!values.inspect_array_element(list, 2, error)));
    REQUIRE((!values.inspect_record_field(source, response_layout, 5, error)));
    auto copied = *values.record_get(source, response_layout, 1, error);
    REQUIRE((copied.payload == list.payload));
    REQUIRE((values.array_append(copied, field, error)));
    REQUIRE((*values.array_length(list, error) == 2));
    ValueStore foreign;
    REQUIRE((!contract->read(foreign, source, error)));
    const ValueType same_shape[] = {{ValueKind::String}, {ValueKind::Array, headers_layout}, {ValueKind::Int},
        {ValueKind::String}, {ValueKind::Bool}, {ValueKind::NullableBytes}};
    const auto wrong_layout = *values.register_record_layout(same_shape, error);
    const auto wrong_record = *values.make_record(wrong_layout, fields, error);
    REQUIRE((!contract->read(values, wrong_record, error)));
    for (const auto status : {600u, 799u, 999u}) {
        REQUIRE((values.record_set(source, response_layout, 2, {VJ_VALUE_INT, 0, status}, error)));
        const auto prepared = contract->read(values, source, error);
        REQUIRE((prepared && prepared->status == status));
    }
    for (const auto status : {199u, 1000u}) {
        REQUIRE((values.record_set(source, response_layout, 2, {VJ_VALUE_INT, 0, status}, error)));
        REQUIRE((!contract->read(values, source, error)));
    }
    REQUIRE((values.collect({}, error)));
    REQUIRE((!contract->read(values, source, error)));
}
