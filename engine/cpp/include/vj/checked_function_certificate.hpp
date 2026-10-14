#ifndef VJ_CPP_CHECKED_FUNCTION_CERTIFICATE_HPP
#define VJ_CPP_CHECKED_FUNCTION_CERTIFICATE_HPP

#include "vj/component_execution_types.hpp"
#include "vj/checked_program_tables_codec.hpp"

#include <limits>
#include <cstring>
#include <bit>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace vj::engine::cpp {

// Pointer-free transport for the already admitted semantic Function graph.
// This codec only bounds and reconstructs data. The owning admission boundary
// remains responsible for comparing it with the canonical program tables.
class CheckedFunctionCertificateCodec final {
    static constexpr std::uint32_t magic = 0x31434e46; // FNC1

    static void append(std::vector<std::uint8_t>& out, std::uint64_t value, unsigned width) {
        for (unsigned index = 0; index < width; ++index)
            out.push_back(static_cast<std::uint8_t>(value >> (index * 8)));
    }
    static std::uint64_t read(std::span<const std::uint8_t> bytes, std::size_t offset, unsigned width) {
        std::uint64_t value = 0;
        // The wire format is little-endian. All supported release targets are
        // little-endian, so copy complete words instead of reconstructing them
        // byte by byte in the hot decode loop.
        if constexpr (std::endian::native == std::endian::little) {
            if (width == 4 || width == 8) {
            std::memcpy(&value, bytes.data() + offset, width);
                return value;
            }
        }
        for (unsigned index = 0; index < width; ++index)
            value |= std::uint64_t(bytes[offset + index]) << (index * 8);
        return value;
    }
    static bool add_rows(std::size_t& rows, std::size_t count,
        const CheckedProgramTablesCodec::Limits& limits) {
        return count <= limits.rows && rows <= limits.rows - count && (rows += count, true);
    }
    static bool valid_scalar(std::uint32_t value) noexcept {
        return value <= static_cast<std::uint32_t>(ScalarType::NullableHandle);
    }
    static bool valid_opcode(std::uint32_t value) noexcept {
        return value <= static_cast<std::uint32_t>(Opcode::EqualFloat);
    }
    static bool valid_terminator(std::uint32_t value) noexcept {
        return value <= static_cast<std::uint32_t>(TerminatorKind::Failure);
    }
    static bool valid_capture_mode(std::uint32_t value) noexcept {
        return value <= static_cast<std::uint32_t>(CaptureMode::SharedCell);
    }
    static bool count_ok(std::span<const std::uint8_t> bytes, std::size_t& offset,
        std::size_t count, std::size_t maximum, std::size_t& rows,
        const CheckedProgramTablesCodec::Limits& limits) {
        if (count > maximum || !add_rows(rows, count, limits) ||
            offset > bytes.size() || count > bytes.size() - offset) return false;
        return true;
    }
public:
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> encode(
        std::span<const Function> functions,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        error.clear();
        if (functions.size() > limits.functions) {
            error = "checked function certificate exceeds function limit";
            return std::nullopt;
        }
        std::vector<std::uint8_t> bytes;
        bytes.reserve(16);
        append(bytes, magic, 4);
        append(bytes, functions.size(), 4);
        std::size_t rows = 0;
        const auto append_vector_count = [&](std::size_t count, std::size_t maximum) {
            if (count > maximum || !add_rows(rows, count, limits)) return false;
            append(bytes, count, 4);
            return true;
        };
        const auto append_instruction = [&](const Instruction& instruction) {
            append(bytes, static_cast<std::uint32_t>(instruction.opcode), 4);
            append(bytes, instruction.result, 4);
            append(bytes, static_cast<std::uint32_t>(instruction.result_type), 4);
            append(bytes, instruction.left, 4); append(bytes, instruction.right, 4);
            append(bytes, instruction.local_slot, 4); append(bytes, instruction.global_slot, 4);
            append(bytes, static_cast<std::uint64_t>(instruction.immediate), 8);
            append(bytes, instruction.target_function, 4);
            append(bytes, instruction.host_module_index, 4);
            append(bytes, instruction.host_function_ordinal, 4);
            append(bytes, instruction.host_result_type_index, 4);
            append(bytes, instruction.source_module_index, 4);
            append(bytes, instruction.source_start, 4); append(bytes, instruction.source_end, 4);
            if (!append_vector_count(instruction.call_arguments.size(), limits.values)) return false;
            for (const auto value : instruction.call_arguments) append(bytes, value, 4);
            if (!append_vector_count(instruction.captures.size(), limits.locals)) return false;
            for (const auto& capture : instruction.captures) {
                append(bytes, capture.source_local_slot, 4); append(bytes, capture.target_local_slot, 4);
                append(bytes, static_cast<std::uint32_t>(capture.type), 4);
                append(bytes, static_cast<std::uint32_t>(capture.mode), 4);
            }
            if (!append_vector_count(instruction.incoming.size(), limits.rows)) return false;
            for (const auto& incoming : instruction.incoming) {
                append(bytes, incoming.predecessor, 4); append(bytes, incoming.value, 4);
            }
            return true;
        };
        for (const auto& function : functions) {
            append(bytes, function.value_count, 4); append(bytes, function.local_count, 4);
            append(bytes, function.entry_block, 4); append(bytes, static_cast<std::uint32_t>(function.result_type), 4);
            append(bytes, function.asynchronous ? 1 : 0, 4); append(bytes, function.closure_code ? 1 : 0, 4);
            append(bytes, function.body_materialized ? 1 : 0, 4);
            if (!append_vector_count(function.parameters.size(), limits.rows)) return std::nullopt;
            for (const auto& parameter : function.parameters) {
                append(bytes, parameter.value, 4); append(bytes, static_cast<std::uint32_t>(parameter.type), 4);
                append(bytes, parameter.local_slot, 4);
            }
            if (!append_vector_count(function.captures.size(), limits.locals)) return std::nullopt;
            for (const auto& capture : function.captures) {
                append(bytes, capture.local_slot, 4); append(bytes, static_cast<std::uint32_t>(capture.type), 4);
                append(bytes, static_cast<std::uint32_t>(capture.mode), 4);
            }
            if (!append_vector_count(function.blocks.size(), limits.rows)) return std::nullopt;
            for (const auto& block : function.blocks) {
                append(bytes, block.id, 4);
                if (!append_vector_count(block.instructions.size(), limits.rows)) return std::nullopt;
                append(bytes, static_cast<std::uint32_t>(block.terminator.kind), 4);
                append(bytes, block.terminator.value, 4); append(bytes, block.terminator.first_block, 4);
                append(bytes, block.terminator.second_block, 4);
                append(bytes, static_cast<std::uint32_t>(block.terminator.result_type), 4);
                append(bytes, block.terminator.result_type_index, 4);
                for (const auto& instruction : block.instructions)
                    if (!append_instruction(instruction)) return std::nullopt;
            }
            if (!append_vector_count(function.value_types.size(), limits.values)) return std::nullopt;
            for (const auto type : function.value_types) append(bytes, static_cast<std::uint32_t>(type), 4);
            if (!append_vector_count(function.local_types.size(), limits.locals)) return std::nullopt;
            for (const auto& type : function.local_types) {
                append(bytes, type.has_value() ? 1 : 0, 4);
                append(bytes, type ? static_cast<std::uint32_t>(*type) : 0, 4);
            }
        }
        if (bytes.size() > limits.bytes) {
            error = "checked function certificate exceeds byte limit";
            return std::nullopt;
        }
        return bytes;
    }

    [[nodiscard]] static std::optional<std::vector<Function>> decode(
        std::span<const std::uint8_t> bytes,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        error.clear();
        const auto fail = [&](const char* message) -> std::optional<std::vector<Function>> {
            error = message; return std::nullopt;
        };
        if (bytes.size() > limits.bytes || bytes.size() < 8 || read(bytes, 0, 4) != magic)
            return fail("checked function certificate header is invalid");
        const auto function_count = read(bytes, 4, 4);
        if (function_count > limits.functions) return fail("checked function certificate function count exceeds limit");
        std::size_t offset = 8, rows = 0;
        const auto need = [&](std::size_t count) { return count <= bytes.size() - offset; };
        const auto read_count = [&](std::size_t maximum) -> std::optional<std::size_t> {
            if (!need(4)) return std::nullopt;
            const auto count = static_cast<std::size_t>(read(bytes, offset, 4)); offset += 4;
            if (!count_ok(bytes, offset, count, maximum, rows, limits)) return std::nullopt;
            return count;
        };
        const auto read_u32 = [&](std::uint32_t& value) {
            if (!need(4)) return false; value = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4; return true;
        };
        const auto read_i64 = [&](std::int64_t& value) {
            if (!need(8)) return false; value = static_cast<std::int64_t>(read(bytes, offset, 8)); offset += 8; return true;
        };
        const auto read_instruction = [&](Instruction& instruction) {
            std::uint32_t opcode=0, result_type=0;
            if (!read_u32(opcode) || !read_u32(instruction.result) || !read_u32(result_type) ||
                !read_u32(instruction.left) || !read_u32(instruction.right) || !read_u32(instruction.local_slot) ||
                !read_u32(instruction.global_slot) || !read_i64(instruction.immediate) ||
                !read_u32(instruction.target_function) || !read_u32(instruction.host_module_index) ||
                !read_u32(instruction.host_function_ordinal) || !read_u32(instruction.host_result_type_index) ||
                !read_u32(instruction.source_module_index) || !read_u32(instruction.source_start) ||
                !read_u32(instruction.source_end) || !valid_opcode(opcode) || !valid_scalar(result_type)) return false;
            instruction.opcode = static_cast<Opcode>(opcode); instruction.result_type = static_cast<ScalarType>(result_type);
            const auto arguments = read_count(limits.values); if (!arguments || !need(*arguments * 4)) return false;
            instruction.call_arguments.resize(*arguments);
            for (auto& value : instruction.call_arguments) if (!read_u32(value)) return false;
            const auto captures = read_count(limits.locals); if (!captures) return false;
            instruction.captures.resize(*captures);
            for (auto& capture : instruction.captures) {
                std::uint32_t type=0, mode=0;
                if (!read_u32(capture.source_local_slot) || !read_u32(capture.target_local_slot) ||
                    !read_u32(type) || !read_u32(mode) || !valid_scalar(type) || !valid_capture_mode(mode)) return false;
                capture.type=static_cast<ScalarType>(type); capture.mode=static_cast<CaptureMode>(mode);
            }
            const auto incoming = read_count(limits.rows); if (!incoming) return false;
            instruction.incoming.resize(*incoming);
            for (auto& item : instruction.incoming) if (!read_u32(item.predecessor) || !read_u32(item.value)) return false;
            return true;
        };
        std::vector<Function> functions; functions.resize(function_count);
        for (auto& function : functions) {
            std::uint32_t result_type=0, asynchronous=0, closure=0, materialized=0;
            if (!read_u32(function.value_count) || !read_u32(function.local_count) || !read_u32(function.entry_block) ||
                !read_u32(result_type) || !read_u32(asynchronous) || !read_u32(closure) || !read_u32(materialized) ||
                !valid_scalar(result_type) || asynchronous > 1 || closure > 1 || materialized > 1) return fail("checked function certificate scalar fields are invalid");
            function.result_type=static_cast<ScalarType>(result_type); function.asynchronous=asynchronous != 0;
            function.closure_code=closure != 0; function.body_materialized=materialized != 0;
            const auto parameters=read_count(limits.rows); if (!parameters) return fail("checked function certificate parameters are invalid");
            function.parameters.resize(*parameters);
            for (auto& parameter : function.parameters) { std::uint32_t type=0; if (!read_u32(parameter.value)||!read_u32(type)||!read_u32(parameter.local_slot)||!valid_scalar(type)) return fail("checked function certificate parameter is invalid"); parameter.type=static_cast<ScalarType>(type); }
            const auto captures=read_count(limits.locals); if (!captures) return fail("checked function certificate captures are invalid");
            function.captures.resize(*captures);
            for (auto& capture : function.captures) { std::uint32_t type=0,mode=0; if(!read_u32(capture.local_slot)||!read_u32(type)||!read_u32(mode)||!valid_scalar(type)||!valid_capture_mode(mode)) return fail("checked function certificate capture is invalid"); capture.type=static_cast<ScalarType>(type); capture.mode=static_cast<CaptureMode>(mode); }
            const auto blocks=read_count(limits.rows); if (!blocks) return fail("checked function certificate blocks are invalid");
            function.blocks.resize(*blocks);
            for (auto& block : function.blocks) {
                std::uint32_t kind=0,result=0,result_type_index=0;
                if(!read_u32(block.id)) return fail("checked function certificate block is truncated");
                const auto instruction_count=read_count(limits.rows); if(!instruction_count||!read_u32(kind)||!read_u32(result)||!read_u32(block.terminator.first_block)||!read_u32(block.terminator.second_block)||!read_u32(result_type)||!read_u32(result_type_index)||!valid_terminator(kind)||!valid_scalar(result_type)) return fail("checked function certificate terminator is invalid");
                block.terminator.kind=static_cast<TerminatorKind>(kind); block.terminator.value=result; block.terminator.result_type=static_cast<ScalarType>(result_type); block.terminator.result_type_index=result_type_index;
                block.instructions.resize(*instruction_count); for(auto& instruction:block.instructions) if(!read_instruction(instruction)) return fail("checked function certificate instruction is invalid");
            }
            const auto values=read_count(limits.values); if(!values)return fail("checked function certificate value types are invalid"); function.value_types.resize(*values); for(auto& type:function.value_types){std::uint32_t value=0;if(!read_u32(value)||!valid_scalar(value))return fail("checked function certificate value type is invalid");type=static_cast<ScalarType>(value);}
            const auto locals=read_count(limits.locals); if(!locals)return fail("checked function certificate local types are invalid"); function.local_types.resize(*locals); for(auto& type:function.local_types){std::uint32_t present=0,value=0;if(!read_u32(present)||!read_u32(value)||present>1|| (present&&!valid_scalar(value)))return fail("checked function certificate local type is invalid"); if(present)type=static_cast<ScalarType>(value);}
        }
        if (offset != bytes.size()) return fail("checked function certificate has trailing bytes");
        return functions;
    }
};
} // namespace vj::engine::cpp
#endif
