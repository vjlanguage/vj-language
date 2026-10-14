#include "workflow_artifact_internal.hpp" // NOLINT(misc-include-cleaner): private artifact layout
#include "vj/workflow_compiler.hpp"
#include "vj/workflow.hpp"
#include "vj/workflow_artifact.hpp"
#include <cstdint>
#include "vj/ast.hpp"
#include "vj/workflow_digest.hpp"

#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"

#include "vj/parser/parser_session.hpp"

#include <cstring>
#include <new>
#include <unordered_set>
#include <vector>

namespace {

VjWorkflowCompileResult invalid_compile_result() {
    return VjWorkflowCompileResult{VJ_WORKFLOW_COMPILE_INVALID_ARGUMENT,
                                   VJ_WORKFLOW_IR_OK, 0};
}

VjWorkflowArtifactResult artifact_result(VjWorkflowArtifactPhase phase,
                                          VjWorkflowCompileResult compile_result,
                                          size_t semantic_error_count = 0) {
    return VjWorkflowArtifactResult{phase, compile_result, semantic_error_count};
}

bool valid_input(const VjWorkflowArtifactInput* input) {
    return input != nullptr && input->source != nullptr && input->source_length > 0 &&
           input->entry_name != nullptr && input->entry_name_length > 0 &&
           std::memchr(input->source, '\0', input->source_length) == nullptr &&
           std::memchr(input->entry_name, '\0', input->entry_name_length) == nullptr;
}

char* copy_text(const char* source, size_t length) {
    char* copy = new (std::nothrow) char[length + 1];
    if (copy == nullptr) return nullptr;
    std::memcpy(copy, source, length);
    copy[length] = '\0';
    return copy;
}

uint32_t rotate_right(uint32_t value, uint32_t count) {
    return (value >> count) | (value << (32 - count));
}

uint32_t read_big_endian_u32(const uint8_t* data) {
    return (static_cast<uint32_t>(data[0]) << 24) |
           (static_cast<uint32_t>(data[1]) << 16) |
           (static_cast<uint32_t>(data[2]) << 8) |
           static_cast<uint32_t>(data[3]);
}

void write_big_endian_u32(uint32_t value, uint8_t* out) {
    out[0] = static_cast<uint8_t>(value >> 24);
    out[1] = static_cast<uint8_t>(value >> 16);
    out[2] = static_cast<uint8_t>(value >> 8);
    out[3] = static_cast<uint8_t>(value);
}

bool workflow_source_sha256(const uint8_t* source, size_t source_length, uint8_t digest[32]) {
    static constexpr uint32_t initial_state[8] = {
        0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
        0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U,
    };
    static constexpr uint32_t round_constants[64] = {
        0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U,
        0xab1c5ed5U, 0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU,
        0x9bdc06a7U, 0xc19bf174U, 0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU,
        0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU, 0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
        0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U, 0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU,
        0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U, 0xa2bfe8a1U, 0xa81a664bU,
        0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U, 0x19a4c116U,
        0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
        0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U,
        0xc67178f2U,
    };
    uint32_t state[8];
    std::memcpy(state, initial_state, sizeof(state));
    const uint64_t source_bits = static_cast<uint64_t>(source_length) * 8U;
    const size_t padded_length = ((source_length + 9 + 63) / 64) * 64;
    uint8_t* padded = new (std::nothrow) uint8_t[padded_length];
    if (padded == nullptr) {
        std::memset(digest, 0, 32);
        return false;
    }
    std::memset(padded, 0, padded_length);
    std::memcpy(padded, source, source_length);
    padded[source_length] = 0x80U;
    for (size_t index = 0; index < 8; ++index) {
        padded[padded_length - 1 - index] = static_cast<uint8_t>(source_bits >> (index * 8));
    }
    for (size_t offset = 0; offset < padded_length; offset += 64) {
        uint32_t words[64]{};
        for (size_t index = 0; index < 16; ++index) {
            words[index] = read_big_endian_u32(padded + offset + (index * 4));
        }
        for (size_t index = 16; index < 64; ++index) {
            const uint32_t sigma0 = rotate_right(words[index - 15], 7) ^
                                    rotate_right(words[index - 15], 18) ^ (words[index - 15] >> 3);
            const uint32_t sigma1 = rotate_right(words[index - 2], 17) ^
                                    rotate_right(words[index - 2], 19) ^ (words[index - 2] >> 10);
            words[index] = words[index - 16] + sigma0 + words[index - 7] + sigma1;
        }
        uint32_t a = state[0];
        uint32_t b = state[1];
        uint32_t c = state[2];
        uint32_t d = state[3];
        uint32_t e = state[4];
        uint32_t f = state[5];
        uint32_t g = state[6];
        uint32_t h = state[7];
        for (size_t index = 0; index < 64; ++index) {
            const uint32_t sigma1 = rotate_right(e, 6) ^ rotate_right(e, 11) ^ rotate_right(e, 25);
            const uint32_t choose = (e & f) ^ (~e & g);
            const uint32_t temporary1 = h + sigma1 + choose + round_constants[index] + words[index];
            const uint32_t sigma0 = rotate_right(a, 2) ^ rotate_right(a, 13) ^ rotate_right(a, 22);
            const uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t temporary2 = sigma0 + majority;
            h = g; g = f; f = e; e = d + temporary1;
            d = c; c = b; b = a; a = temporary1 + temporary2;
        }
        state[0] += a; state[1] += b; state[2] += c; state[3] += d;
        state[4] += e; state[5] += f; state[6] += g; state[7] += h;
    }
    delete[] padded;
    for (size_t index = 0; index < 8; ++index) {
        write_big_endian_u32(state[index], digest + (index * 4));
    }
    return true;
}

void append_u32(std::vector<uint8_t>* bytes, uint32_t value) {
    for (size_t index = 0; index < 4; ++index) {
        bytes->push_back(static_cast<uint8_t>(value >> (index * 8)));
    }
}

void append_u64(std::vector<uint8_t>* bytes, uint64_t value) {
    for (size_t index = 0; index < 8; ++index) {
        bytes->push_back(static_cast<uint8_t>(value >> (index * 8)));
    }
}

void append_bytes(std::vector<uint8_t>* bytes, const void* data, size_t length) {
    if (length == 0) return;
    const auto* raw = static_cast<const uint8_t*>(data);
    bytes->insert(bytes->end(), raw, raw + length);
}

void append_text(std::vector<uint8_t>* bytes, const char* text, size_t length) {
    append_u64(bytes, static_cast<uint64_t>(length));
    append_bytes(bytes, text, length);
}

void append_location(std::vector<uint8_t>* bytes, const VjWorkflowSourceLocation& location) {
    append_u32(bytes, location.line);
    append_u32(bytes, location.column);
    append_u32(bytes, location.end_line);
    append_u32(bytes, location.end_column);
}

void append_argument(std::vector<uint8_t>* bytes, const VjWorkflowArgumentSpec& argument) {
    append_u32(bytes, static_cast<uint32_t>(argument.kind));
    append_u64(bytes, static_cast<uint64_t>(argument.integer_value));
    uint64_t float_bits = 0;
    static_assert(sizeof(float_bits) == sizeof(argument.float_value));
    std::memcpy(&float_bits, &argument.float_value, sizeof(float_bits));
    append_u64(bytes, float_bits);
    bytes->push_back(argument.boolean_value ? 1U : 0U);
    append_text(bytes, argument.string_value, argument.string_length);
    append_text(bytes, argument.input_type_name, argument.input_type_name_length);
    append_text(bytes, argument.canonical_input_type_name,
                argument.canonical_input_type_name_length);
    append_text(bytes, argument.member_path, argument.member_path_length);
    append_text(bytes, argument.dynamic_member_suffix_path,
                argument.dynamic_member_suffix_path_length);
    append_text(bytes, argument.member_type_name, argument.member_type_name_length);
    append_u64(bytes, argument.dynamic_input_selector_count);
    for (size_t index = 0; index < argument.dynamic_input_selector_count; ++index) {
        const VjWorkflowDynamicSelectorSpec& selector = argument.dynamic_input_selectors[index];
        append_u32(bytes, static_cast<uint32_t>(selector.kind));
        append_text(bytes, selector.input_name, selector.input_name_length);
        append_text(bytes, selector.member_path, selector.member_path_length);
    }
    append_u64(bytes, argument.dynamic_result_selector_count);
    for (size_t index = 0; index < argument.dynamic_result_selector_count; ++index) {
        const VjWorkflowDynamicSelectorSpec& selector = argument.dynamic_result_selectors[index];
        append_u32(bytes, static_cast<uint32_t>(selector.kind));
        append_text(bytes, selector.input_name, selector.input_name_length);
        append_text(bytes, selector.member_path, selector.member_path_length);
    }
}

bool append_ir_block(const VjWorkflowIr* workflow, VjWorkflowBlockId block_id,
                     std::vector<uint8_t>* bytes,
                     std::unordered_set<VjWorkflowBlockId>* visited) {
    if (workflow == nullptr || bytes == nullptr || visited == nullptr ||
        !visited->insert(block_id).second) {
        return false;
    }
    append_u64(bytes, block_id);
    const size_t operation_count = vj_workflow_ir_block_operation_count(workflow, block_id);
    append_u64(bytes, operation_count);
    for (size_t index = 0; index < operation_count; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(workflow, block_id, index);
        VjWorkflowOperationSpec operation{};
        if (operation_id == VJ_WORKFLOW_INVALID_ID ||
            vj_workflow_ir_get_operation_spec(workflow, operation_id, &operation) !=
                VJ_WORKFLOW_IR_OK) {
            return false;
        }
        append_u64(bytes, operation.id);
        append_u32(bytes, static_cast<uint32_t>(operation.kind));
        append_location(bytes, operation.source);
        append_text(bytes, operation.binding, operation.binding_length);
        append_u64(bytes, operation.numeric_value);
        append_u64(bytes, operation.retry_backoff_ms);
        append_u32(bytes, static_cast<uint32_t>(operation.retry_backoff_kind));
        append_u64(bytes, operation.argument_count);
        for (size_t argument_index = 0; argument_index < operation.argument_count;
             ++argument_index) {
            append_argument(bytes, operation.arguments[argument_index]);
        }
        const size_t child_count = vj_workflow_ir_operation_child_count(workflow, operation.id);
        append_u64(bytes, child_count);
        for (size_t child_index = 0; child_index < child_count; ++child_index) {
            VjWorkflowChildBlock child{};
            if (vj_workflow_ir_operation_child_at(workflow, operation.id, child_index, &child) !=
                    VJ_WORKFLOW_IR_OK ||
                child.block_id == VJ_WORKFLOW_INVALID_ID) {
                return false;
            }
            append_u32(bytes, static_cast<uint32_t>(child.role));
            append_u64(bytes, child.block_id);
            if (!append_ir_block(workflow, child.block_id, bytes, visited)) return false;
        }
        const size_t arm_count = vj_workflow_ir_choice_arm_count(workflow, operation.id);
        append_u64(bytes, arm_count);
        for (size_t arm_index = 0; arm_index < arm_count; ++arm_index) {
            VjWorkflowChoiceArm arm{};
            if (vj_workflow_ir_choice_arm_at(workflow, operation.id, arm_index, &arm) !=
                    VJ_WORKFLOW_IR_OK ||
                arm.block_id == VJ_WORKFLOW_INVALID_ID) {
                return false;
            }
            append_u32(bytes, arm.arm_index);
            bytes->push_back(arm.is_else ? 1U : 0U);
            append_text(bytes, arm.binding, arm.binding_length);
            append_u64(bytes, arm.block_id);
            append_u64(bytes, arm.condition_operation_id);
            if (!append_ir_block(workflow, arm.block_id, bytes, visited)) return false;
        }
        if (operation.kind == VJ_WORKFLOW_OPERATION_TASK) {
            VjWorkflowActivitySpec activity{};
            const VjWorkflowIrError activity_error =
                vj_workflow_ir_get_activity_spec(workflow, operation.id, &activity);
            if (activity_error == VJ_WORKFLOW_IR_OK) {
                bytes->push_back(1U);
                append_text(bytes, activity.effect, activity.effect_length);
                append_text(bytes, activity.result_type_name, activity.result_type_name_length);
                bytes->push_back(activity.host_bound ? 1U : 0U);
                append_u64(bytes, activity.parameter_count);
                for (size_t parameter_index = 0;
                     parameter_index < activity.parameter_count; ++parameter_index) {
                    append_text(bytes, activity.parameter_type_names[parameter_index],
                                activity.parameter_type_name_lengths[parameter_index]);
                    append_text(bytes, activity.canonical_parameter_type_names[parameter_index],
                                activity.canonical_parameter_type_name_lengths[parameter_index]);
                }
                append_text(bytes, activity.canonical_result_type_name,
                            activity.canonical_result_type_name_length);
            } else if (activity_error == VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE) {
                bytes->push_back(0U);
            } else {
                return false;
            }
        } else if (operation.kind == VJ_WORKFLOW_OPERATION_MAP) {
            VjWorkflowMapSpec map{};
            if (vj_workflow_ir_get_map_spec(workflow, operation.id, &map) != VJ_WORKFLOW_IR_OK) {
                return false;
            }
            append_text(bytes, map.result_binding, map.result_binding_length);
        } else if (operation.kind == VJ_WORKFLOW_OPERATION_REDUCE) {
            VjWorkflowReduceSpec reduce{};
            if (vj_workflow_ir_get_reduce_spec(workflow, operation.id, &reduce) !=
                VJ_WORKFLOW_IR_OK) {
                return false;
            }
            append_text(bytes, reduce.reducer_binding, reduce.reducer_binding_length);
            append_text(bytes, reduce.result_binding, reduce.result_binding_length);
        }
    }
    return true;
}

bool workflow_ir_sha256(const VjWorkflowIr* workflow, uint8_t digest[32]) {
    if (workflow == nullptr || digest == nullptr ||
        vj_workflow_ir_validate(workflow).error != VJ_WORKFLOW_IR_OK) {
        return false;
    }
    std::vector<uint8_t> canonical;
    static constexpr char format[] = "VJ-WORKFLOW-IR-DIGEST-V2";
    append_text(&canonical, format, sizeof(format) - 1);
    append_u32(&canonical, VJ_WORKFLOW_IR_ABI_VERSION);
    const size_t schema_count = vj_workflow_ir_schema_count(workflow);
    append_u64(&canonical, schema_count);
    for (size_t schema_index = 0; schema_index < schema_count; ++schema_index) {
        VjWorkflowSchemaSpec schema{};
        if (vj_workflow_ir_schema_at(workflow, schema_index, &schema) != VJ_WORKFLOW_IR_OK) {
            return false;
        }
        append_text(&canonical, schema.name, schema.name_length);
        append_u64(&canonical, schema.field_count);
        for (size_t field_index = 0; field_index < schema.field_count; ++field_index) {
            append_text(&canonical, schema.fields[field_index].name,
                        schema.fields[field_index].name_length);
            append_text(&canonical, schema.fields[field_index].type_name,
                        schema.fields[field_index].type_name_length);
        }
    }
    std::unordered_set<VjWorkflowBlockId> visited;
    if (!append_ir_block(workflow, vj_workflow_ir_root_block(workflow), &canonical, &visited)) {
        return false;
    }
    return workflow_source_sha256(canonical.data(), canonical.size(), digest);
}

void destroy_artifact(VjWorkflowArtifact* artifact) {
    if (artifact == nullptr) return;
    if (artifact->workflow) vj_workflow_ir_destroy(artifact->workflow);
    if (artifact->arena) arena_destroy(artifact->arena);
    delete[] artifact->source;
    delete[] artifact->entry_name;
    delete artifact;
}

} // namespace

bool vj_workflow_digest_sha256(const uint8_t* data, size_t data_size,
                               uint8_t out_digest[32]) {
    if (out_digest == nullptr || (data_size != 0 && data == nullptr) ||
        data_size > UINT64_MAX / 8U) {
        return false;
    }
    static constexpr uint8_t empty = 0;
    return workflow_source_sha256(data_size == 0 ? &empty : data, data_size, out_digest);
}

VjWorkflowArtifact* vj_workflow_artifact_compile_source(
    const VjWorkflowArtifactInput* input, VjWorkflowArtifactResult* out_result) {
    const VjWorkflowCompileResult invalid_result = invalid_compile_result();
    if (out_result != nullptr) {
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_INVALID_ARGUMENT, invalid_result);
    }
    if (out_result == nullptr || !valid_input(input)) return nullptr;

    VjWorkflowArtifact* artifact = new (std::nothrow) VjWorkflowArtifact{};
    if (artifact == nullptr) {
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_ALLOCATION, invalid_result);
        return nullptr;
    }
    artifact->arena = nullptr;
    artifact->workflow = nullptr;
    artifact->source = nullptr;
    artifact->entry_name = nullptr;
    artifact->source = copy_text(input->source, input->source_length);
    artifact->entry_name = copy_text(input->entry_name, input->entry_name_length);
    artifact->source_length = input->source_length;
    artifact->entry_name_length = input->entry_name_length;
    artifact->arena = arena_create(size_t{64} * 1024U);
    if (artifact->source == nullptr || artifact->entry_name == nullptr || artifact->arena == nullptr) {
        destroy_artifact(artifact);
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_ALLOCATION, invalid_result);
        return nullptr;
    }

    if (!vj_workflow_digest_sha256(reinterpret_cast<const uint8_t*>(artifact->source), artifact->source_length,
                                   artifact->identity.source_hash)) {
        destroy_artifact(artifact);
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_ALLOCATION, invalid_result);
        return nullptr;
    }
    artifact->identity.artifact_abi_version = VJ_WORKFLOW_ARTIFACT_ABI_VERSION;
    artifact->identity.workflow_profile_version = VJ_WORKFLOW_PROFILE_VERSION;
    artifact->identity.workflow_ir_abi_version = VJ_WORKFLOW_IR_ABI_VERSION;
    artifact->identity.bytecode_version_major = BC_VERSION_MAJOR;
    artifact->identity.bytecode_version_minor = BC_VERSION_MINOR;
    artifact->identity.bytecode_version_patch = BC_VERSION_PATCH;

    vj::parser::ParserSession* parser =
        vj::parser::ParserSession::create(artifact->source, artifact->arena);
    if (parser == nullptr) {
        destroy_artifact(artifact);
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_ALLOCATION, invalid_result);
        return nullptr;
    }
    ASTProgram* program = parser->parse_program();
    const bool parse_failed = program == nullptr || parser->has_errors();
    vj::parser::ParserSession::destroy(parser);
    if (parse_failed) {
        destroy_artifact(artifact);
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_PARSE, invalid_result);
        return nullptr;
    }

    TypeContext* types = static_cast<TypeContext*>(arena_alloc(artifact->arena, sizeof(TypeContext)));
    if (types == nullptr || !type_context_init(types, artifact->arena)) {
        destroy_artifact(artifact);
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_ALLOCATION, invalid_result);
        return nullptr;
    }
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, artifact->arena);
    if (analyzer == nullptr || !semantic_register_builtins(analyzer)) {
        semantic_analyzer_destroy(analyzer);
        destroy_artifact(artifact);
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_ALLOCATION, invalid_result);
        return nullptr;
    }
    const bool semantic_ok = semantic_analyze(analyzer, program) && !analyzer->has_errors;
    const size_t semantic_error_count = semantic_analyzer_error_count(analyzer);
    semantic_analyzer_destroy(analyzer);
    if (!semantic_ok) {
        destroy_artifact(artifact);
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_SEMANTIC, invalid_result,
                                      semantic_error_count);
        return nullptr;
    }

    VjWorkflowCompileResult compile_result{};
    artifact->workflow = vj_workflow_compile_program(program, artifact->entry_name,
                                                      artifact->entry_name_length, &compile_result);
    if (artifact->workflow == nullptr || !workflow_ir_sha256(artifact->workflow,
                                                               artifact->identity.ir_hash)) {
        destroy_artifact(artifact);
        *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_LOWERING, compile_result);
        return nullptr;
    }
    *out_result = artifact_result(VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_OK, compile_result);
    return artifact;
}

void vj_workflow_artifact_destroy(VjWorkflowArtifact* artifact) {
    destroy_artifact(artifact);
}
