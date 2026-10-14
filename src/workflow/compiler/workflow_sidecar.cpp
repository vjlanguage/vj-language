#include "vj/workflow_sidecar.hpp"
#include "vj/workflow.hpp"
#include "vj/workflow_artifact.hpp"

#include "vj/json.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

struct OperationMapping {
    VjWorkflowOperationId id;
    VjWorkflowSourceLocation source;
};

bool identity_equal(const VjWorkflowArtifactIdentity& left,
                    const VjWorkflowArtifactIdentity& right) {
    return left.artifact_abi_version == right.artifact_abi_version &&
           left.workflow_profile_version == right.workflow_profile_version &&
           left.workflow_ir_abi_version == right.workflow_ir_abi_version &&
           left.bytecode_version_major == right.bytecode_version_major &&
           left.bytecode_version_minor == right.bytecode_version_minor &&
           left.bytecode_version_patch == right.bytecode_version_patch &&
           std::memcmp(left.source_hash, right.source_hash,
                       VJ_WORKFLOW_ARTIFACT_SOURCE_HASH_SIZE) == 0 &&
           std::memcmp(left.ir_hash, right.ir_hash,
                       VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE) == 0;
}

bool append_block_mappings(const VjWorkflowIr* workflow, VjWorkflowBlockId block_id,
                           std::vector<OperationMapping>* mappings) {
    if (workflow == nullptr || mappings == nullptr) return false;
    const size_t operation_count = vj_workflow_ir_block_operation_count(workflow, block_id);
    for (size_t index = 0; index < operation_count; ++index) {
        VjWorkflowOperationSpec operation{};
        if (vj_workflow_ir_get_operation_spec(
                workflow, vj_workflow_ir_block_operation_at(workflow, block_id, index),
                &operation) != VJ_WORKFLOW_IR_OK) {
            return false;
        }
        mappings->push_back(OperationMapping{operation.id, operation.source});
        const size_t child_count = vj_workflow_ir_operation_child_count(workflow, operation.id);
        for (size_t child_index = 0; child_index < child_count; ++child_index) {
            VjWorkflowChildBlock child{};
            if (vj_workflow_ir_operation_child_at(workflow, operation.id, child_index, &child) !=
                    VJ_WORKFLOW_IR_OK ||
                !append_block_mappings(workflow, child.block_id, mappings)) {
                return false;
            }
        }
    }
    return true;
}

bool source_location_valid(const VjWorkflowSourceLocation& source) {
    return source.line > 0 && source.column > 0 && source.end_line > 0 && source.end_column > 0;
}

bool number_to_u32(const VjJsonValue* value, uint32_t* out) {
    if (!vj_json_is_number(value)) return false;
    const double number = vj_json_get_number(value);
    if (!std::isfinite(number) || number < 0 || number > UINT32_MAX || std::floor(number) != number) {
        return false;
    }
    *out = static_cast<uint32_t>(number);
    return true;
}

bool number_to_u64(const VjJsonValue* value, uint64_t* out) {
    if (!vj_json_is_number(value)) return false;
    const double number = vj_json_get_number(value);
    if (!std::isfinite(number) || number <= 0 || number > static_cast<double>(UINT64_MAX) ||
        std::floor(number) != number) {
        return false;
    }
    *out = static_cast<uint64_t>(number);
    return true;
}

bool json_object_to_text(const char* input, std::string* out) {
    if (out == nullptr) return false;
    if (input == nullptr) {
        *out = "{}";
        return true;
    }
    VjJsonResult parsed = vj_json_parse(input);
    if (parsed.value == nullptr || !vj_json_is_object(parsed.value)) {
        vj_json_result_free(&parsed);
        return false;
    }
    char* text = vj_json_stringify(parsed.value);
    vj_json_result_free(&parsed);
    if (text == nullptr) return false;
    *out = text;
    std::free(text);
    return true;
}

VjJsonValue* parse_json_object_text(const std::string& text) {
    VjJsonResult parsed = vj_json_parse_n(text.data(), text.size());
    if (parsed.value == nullptr || !vj_json_is_object(parsed.value)) {
        vj_json_result_free(&parsed);
        return nullptr;
    }
    return parsed.value;
}

int hex_value(char value) {
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    return -1;
}

bool read_source_hash(const VjJsonValue* value, uint8_t out_hash[32]) {
    if (value == nullptr || !vj_json_is_string(value) || vj_json_get_string_length(value) != 64) return false;
    const char* text = vj_json_get_string(value);
    for (size_t index = 0; index < 32; ++index) {
        const int high = hex_value(text[index * 2]);
        const int low = hex_value(text[(index * 2) + 1]);
        if (high < 0 || low < 0) return false;
        out_hash[index] = static_cast<uint8_t>((high << 4) | low);
    }
    return true;
}

std::string source_hash_hex(const uint8_t hash[32]) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string text(64, '0');
    for (size_t index = 0; index < 32; ++index) {
        text[index * 2] = digits[hash[index] >> 4];
        text[(index * 2) + 1] = digits[hash[index] & 0x0f];
    }
    return text;
}

bool known_root_field(const char* key) {
    return std::strcmp(key, "schemaVersion") == 0 || std::strcmp(key, "artifact") == 0 ||
           std::strcmp(key, "operations") == 0 || std::strcmp(key, "layout") == 0 ||
           std::strcmp(key, "viewport") == 0 || std::strcmp(key, "comments") == 0 ||
           std::strcmp(key, "groups") == 0 || std::strcmp(key, "collapsed") == 0 ||
           std::strcmp(key, "provenance") == 0 || std::strcmp(key, "extensions") == 0;
}

bool only_known_root_fields(const VjJsonValue* root) {
    for (size_t index = 0; index < vj_json_object_size(root); ++index) {
        VjJsonValue* key = vj_json_object_key_at(root, index);
        const bool known = key != nullptr && vj_json_is_string(key) &&
            known_root_field(vj_json_get_string(key));
        vj_json_free(key);
        if (!known) return false;
    }
    return true;
}

bool read_identity(const VjJsonValue* root, VjWorkflowArtifactIdentity* identity) {
    VjJsonValue* artifact = vj_json_object_get(root, "artifact");
    if (artifact == nullptr || !vj_json_is_object(artifact)) {
        vj_json_free(artifact);
        return false;
    }
    VjJsonValue* hash = vj_json_object_get(artifact, "sourceHash");
    VjJsonValue* ir_hash = vj_json_object_get(artifact, "irHash");
    VjJsonValue* artifact_abi = vj_json_object_get(artifact, "artifactAbiVersion");
    VjJsonValue* profile = vj_json_object_get(artifact, "workflowProfileVersion");
    VjJsonValue* ir_abi = vj_json_object_get(artifact, "workflowIrAbiVersion");
    VjJsonValue* bytecode_major = vj_json_object_get(artifact, "bytecodeVersionMajor");
    VjJsonValue* bytecode_minor = vj_json_object_get(artifact, "bytecodeVersionMinor");
    VjJsonValue* bytecode_patch = vj_json_object_get(artifact, "bytecodeVersionPatch");
    const bool valid = read_source_hash(hash, identity->source_hash) &&
        read_source_hash(ir_hash, identity->ir_hash) &&
        number_to_u32(artifact_abi, &identity->artifact_abi_version) &&
        number_to_u32(profile, &identity->workflow_profile_version) &&
        number_to_u32(ir_abi, &identity->workflow_ir_abi_version) &&
        number_to_u32(bytecode_major, &identity->bytecode_version_major) &&
        number_to_u32(bytecode_minor, &identity->bytecode_version_minor) &&
        number_to_u32(bytecode_patch, &identity->bytecode_version_patch);
    vj_json_free(hash); vj_json_free(ir_hash); vj_json_free(artifact_abi); vj_json_free(profile); vj_json_free(ir_abi);
    vj_json_free(bytecode_major); vj_json_free(bytecode_minor); vj_json_free(bytecode_patch);
    vj_json_free(artifact);
    return valid;
}

bool read_mappings(const VjJsonValue* root, std::vector<OperationMapping>* mappings) {
    VjJsonValue* operations = vj_json_object_get(root, "operations");
    if (operations == nullptr || !vj_json_is_array(operations)) {
        vj_json_free(operations);
        return false;
    }
    for (size_t index = 0; index < vj_json_array_length(operations); ++index) {
        VjJsonValue* mapping = vj_json_array_get(operations, index);
        VjJsonValue* id = mapping ? vj_json_object_get(mapping, "id") : nullptr;
        VjJsonValue* source = mapping ? vj_json_object_get(mapping, "source") : nullptr;
        VjJsonValue* line = source ? vj_json_object_get(source, "line") : nullptr;
        VjJsonValue* column = source ? vj_json_object_get(source, "column") : nullptr;
        VjJsonValue* end_line = source ? vj_json_object_get(source, "endLine") : nullptr;
        VjJsonValue* end_column = source ? vj_json_object_get(source, "endColumn") : nullptr;
        OperationMapping entry{};
        const bool valid = mapping != nullptr && vj_json_is_object(mapping) && source != nullptr &&
            vj_json_is_object(source) && number_to_u64(id, &entry.id) &&
            number_to_u32(line, &entry.source.line) && number_to_u32(column, &entry.source.column) &&
            number_to_u32(end_line, &entry.source.end_line) &&
            number_to_u32(end_column, &entry.source.end_column) && source_location_valid(entry.source);
        vj_json_free(id); vj_json_free(line); vj_json_free(column);
        vj_json_free(end_line); vj_json_free(end_column); vj_json_free(source); vj_json_free(mapping);
        if (!valid) {
            vj_json_free(operations);
            return false;
        }
        for (const OperationMapping& existing : *mappings) {
            if (existing.id == entry.id) {
                vj_json_free(operations);
                return false;
            }
        }
        mappings->push_back(entry);
    }
    vj_json_free(operations);
    return !mappings->empty();
}

bool read_presentation(const VjJsonValue* root, const char* key, std::string* output) {
    VjJsonValue* value = vj_json_object_get(root, key);
    if (value == nullptr || !vj_json_is_object(value)) {
        vj_json_free(value);
        return false;
    }
    char* text = vj_json_stringify(value);
    vj_json_free(value);
    if (text == nullptr) return false;
    *output = text;
    std::free(text);
    return true;
}

} // namespace

struct VjWorkflowSidecar {
    VjWorkflowArtifactIdentity identity;
    std::vector<OperationMapping> mappings;
    std::string layout;
    std::string viewport;
    std::string comments;
    std::string groups;
    std::string collapsed;
    std::string provenance;
    std::string extensions;
};

VjWorkflowSidecar* vj_workflow_sidecar_create(
    const VjWorkflowSidecarInput* input, VjWorkflowSidecarResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_WORKFLOW_SIDECAR_INVALID_ARGUMENT;
    if (out_result == nullptr || input == nullptr || input->artifact == nullptr) return nullptr;
    const VjWorkflowArtifactIdentity* identity = vj_workflow_artifact_identity(input->artifact);
    const VjWorkflowIr* workflow = vj_workflow_artifact_ir(input->artifact);
    if (identity == nullptr || workflow == nullptr) return nullptr;
    VjWorkflowSidecar* sidecar = new (std::nothrow) VjWorkflowSidecar{};
    if (sidecar == nullptr) {
        *out_result = VJ_WORKFLOW_SIDECAR_ALLOCATION_ERROR;
        return nullptr;
    }
    sidecar->identity = *identity;
    if (!append_block_mappings(workflow, vj_workflow_ir_root_block(workflow), &sidecar->mappings) ||
        sidecar->mappings.empty() ||
        !json_object_to_text(input->layout_json, &sidecar->layout) ||
        !json_object_to_text(input->viewport_json, &sidecar->viewport) ||
        !json_object_to_text(input->comments_json, &sidecar->comments) ||
        !json_object_to_text(input->groups_json, &sidecar->groups) ||
        !json_object_to_text(input->collapsed_json, &sidecar->collapsed) ||
        !json_object_to_text(input->provenance_json, &sidecar->provenance) ||
        !json_object_to_text(input->extensions_json, &sidecar->extensions)) {
        delete sidecar;
        *out_result = VJ_WORKFLOW_SIDECAR_INVALID_MAPPING;
        return nullptr;
    }
    *out_result = VJ_WORKFLOW_SIDECAR_OK;
    return sidecar;
}

void vj_workflow_sidecar_destroy(VjWorkflowSidecar* sidecar) {
    delete sidecar;
}

const VjWorkflowArtifactIdentity* vj_workflow_sidecar_artifact_identity(
    const VjWorkflowSidecar* sidecar) {
    return sidecar == nullptr ? nullptr : &sidecar->identity;
}

char* vj_workflow_sidecar_serialize(const VjWorkflowSidecar* sidecar) {
    if (sidecar == nullptr) return nullptr;
    VjJsonValue* root = vj_json_object();
    VjJsonValue* artifact = vj_json_object();
    VjJsonValue* operations = vj_json_array();
    if (root == nullptr || artifact == nullptr || operations == nullptr) {
        vj_json_free(root); vj_json_free(artifact); vj_json_free(operations);
        return nullptr;
    }
    const std::string hash = source_hash_hex(sidecar->identity.source_hash);
    const std::string ir_hash = source_hash_hex(sidecar->identity.ir_hash);
    const bool artifact_ok =
        vj_json_object_set(artifact, "sourceHash", vj_json_string_n(hash.data(), hash.size())) &&
        vj_json_object_set(artifact, "irHash", vj_json_string_n(ir_hash.data(), ir_hash.size())) &&
        vj_json_object_set(artifact, "artifactAbiVersion", vj_json_integer(sidecar->identity.artifact_abi_version)) &&
        vj_json_object_set(artifact, "workflowProfileVersion", vj_json_integer(sidecar->identity.workflow_profile_version)) &&
        vj_json_object_set(artifact, "workflowIrAbiVersion", vj_json_integer(sidecar->identity.workflow_ir_abi_version)) &&
        vj_json_object_set(artifact, "bytecodeVersionMajor", vj_json_integer(sidecar->identity.bytecode_version_major)) &&
        vj_json_object_set(artifact, "bytecodeVersionMinor", vj_json_integer(sidecar->identity.bytecode_version_minor)) &&
        vj_json_object_set(artifact, "bytecodeVersionPatch", vj_json_integer(sidecar->identity.bytecode_version_patch));
    bool mappings_ok = artifact_ok;
    for (const OperationMapping& mapping : sidecar->mappings) {
        VjJsonValue* item = vj_json_object();
        VjJsonValue* source = vj_json_object();
        mappings_ok = mappings_ok && item != nullptr && source != nullptr &&
            vj_json_object_set(source, "line", vj_json_integer(mapping.source.line)) &&
            vj_json_object_set(source, "column", vj_json_integer(mapping.source.column)) &&
            vj_json_object_set(source, "endLine", vj_json_integer(mapping.source.end_line)) &&
            vj_json_object_set(source, "endColumn", vj_json_integer(mapping.source.end_column)) &&
            vj_json_object_set(item, "id", vj_json_integer(static_cast<int64_t>(mapping.id))) &&
            vj_json_object_set(item, "source", source) && vj_json_array_push(operations, item);
        if (!mappings_ok) {
            vj_json_free(source); vj_json_free(item);
            break;
        }
    }
    VjJsonValue* layout = parse_json_object_text(sidecar->layout);
    VjJsonValue* viewport = parse_json_object_text(sidecar->viewport);
    VjJsonValue* comments = parse_json_object_text(sidecar->comments);
    VjJsonValue* groups = parse_json_object_text(sidecar->groups);
    VjJsonValue* collapsed = parse_json_object_text(sidecar->collapsed);
    VjJsonValue* provenance = parse_json_object_text(sidecar->provenance);
    VjJsonValue* extensions = parse_json_object_text(sidecar->extensions);
    const bool root_ok = mappings_ok && layout != nullptr && viewport != nullptr && comments != nullptr &&
        groups != nullptr && collapsed != nullptr && provenance != nullptr && extensions != nullptr &&
        vj_json_object_set(root, "schemaVersion", vj_json_integer(VJ_WORKFLOW_SIDECAR_SCHEMA_VERSION)) &&
        vj_json_object_set(root, "artifact", artifact) && vj_json_object_set(root, "operations", operations) &&
        vj_json_object_set(root, "layout", layout) && vj_json_object_set(root, "viewport", viewport) &&
        vj_json_object_set(root, "comments", comments) && vj_json_object_set(root, "groups", groups) &&
        vj_json_object_set(root, "collapsed", collapsed) && vj_json_object_set(root, "provenance", provenance) &&
        vj_json_object_set(root, "extensions", extensions);
    if (!root_ok) {
        // Every successful object_set transfers ownership to root. The failure
        // path deliberately frees only root to avoid releasing transferred
        // JSON values twice.
        vj_json_free(root);
        return nullptr;
    }
    char* text = vj_json_stringify(root);
    vj_json_free(root);
    return text;
}

VjWorkflowSidecar* vj_workflow_sidecar_deserialize(
    const char* json, size_t json_length, VjWorkflowSidecarResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_WORKFLOW_SIDECAR_INVALID_ARGUMENT;
    if (out_result == nullptr || json == nullptr || json_length == 0) return nullptr;
    VjJsonResult parsed = vj_json_parse_n(json, json_length);
    if (parsed.value == nullptr || !vj_json_is_object(parsed.value)) {
        vj_json_result_free(&parsed);
        *out_result = VJ_WORKFLOW_SIDECAR_INVALID_JSON;
        return nullptr;
    }
    if (!only_known_root_fields(parsed.value)) {
        vj_json_result_free(&parsed);
        *out_result = VJ_WORKFLOW_SIDECAR_UNKNOWN_FIELD;
        return nullptr;
    }
    VjJsonValue* schema = vj_json_object_get(parsed.value, "schemaVersion");
    uint32_t schema_version = 0;
    const bool schema_valid = number_to_u32(schema, &schema_version);
    vj_json_free(schema);
    if (!schema_valid || schema_version != VJ_WORKFLOW_SIDECAR_SCHEMA_VERSION) {
        vj_json_result_free(&parsed);
        *out_result = VJ_WORKFLOW_SIDECAR_UNSUPPORTED_SCHEMA;
        return nullptr;
    }
    VjWorkflowSidecar* sidecar = new (std::nothrow) VjWorkflowSidecar{};
    if (sidecar == nullptr) {
        vj_json_result_free(&parsed);
        *out_result = VJ_WORKFLOW_SIDECAR_ALLOCATION_ERROR;
        return nullptr;
    }
    const bool valid = read_identity(parsed.value, &sidecar->identity) &&
        read_mappings(parsed.value, &sidecar->mappings) &&
        read_presentation(parsed.value, "layout", &sidecar->layout) &&
        read_presentation(parsed.value, "viewport", &sidecar->viewport) &&
        read_presentation(parsed.value, "comments", &sidecar->comments) &&
        read_presentation(parsed.value, "groups", &sidecar->groups) &&
        read_presentation(parsed.value, "collapsed", &sidecar->collapsed) &&
        read_presentation(parsed.value, "provenance", &sidecar->provenance) &&
        read_presentation(parsed.value, "extensions", &sidecar->extensions);
    vj_json_result_free(&parsed);
    if (!valid) {
        delete sidecar;
        *out_result = VJ_WORKFLOW_SIDECAR_INVALID_MAPPING;
        return nullptr;
    }
    *out_result = VJ_WORKFLOW_SIDECAR_OK;
    return sidecar;
}

VjWorkflowSidecar* vj_workflow_sidecar_rebase(
    const VjWorkflowSidecar* sidecar, const VjWorkflowArtifact* artifact,
    VjWorkflowSidecarResult* out_result) {
    if (out_result != nullptr) *out_result = VJ_WORKFLOW_SIDECAR_INVALID_ARGUMENT;
    if (sidecar == nullptr || artifact == nullptr || out_result == nullptr) return nullptr;
    const VjWorkflowSidecarInput input{
        artifact, sidecar->layout.c_str(), sidecar->viewport.c_str(),
        sidecar->comments.c_str(), sidecar->groups.c_str(), sidecar->collapsed.c_str(),
        sidecar->provenance.c_str(), sidecar->extensions.c_str()};
    return vj_workflow_sidecar_create(&input, out_result);
}

VjWorkflowSidecarResult vj_workflow_sidecar_matches_artifact(
    const VjWorkflowSidecar* sidecar, const VjWorkflowArtifact* artifact) {
    if (sidecar == nullptr || artifact == nullptr) return VJ_WORKFLOW_SIDECAR_INVALID_ARGUMENT;
    const VjWorkflowArtifactIdentity* identity = vj_workflow_artifact_identity(artifact);
    const VjWorkflowIr* workflow = vj_workflow_artifact_ir(artifact);
    if (identity == nullptr || workflow == nullptr || !identity_equal(sidecar->identity, *identity)) {
        return VJ_WORKFLOW_SIDECAR_STALE_ARTIFACT;
    }
    std::vector<OperationMapping> mappings;
    if (!append_block_mappings(workflow, vj_workflow_ir_root_block(workflow), &mappings) ||
        mappings.size() != sidecar->mappings.size()) {
        return VJ_WORKFLOW_SIDECAR_STALE_ARTIFACT;
    }
    for (size_t index = 0; index < mappings.size(); ++index) {
        if (mappings[index].id != sidecar->mappings[index].id ||
            std::memcmp(&mappings[index].source, &sidecar->mappings[index].source,
                        sizeof(VjWorkflowSourceLocation)) != 0) {
            return VJ_WORKFLOW_SIDECAR_STALE_ARTIFACT;
        }
    }
    return VJ_WORKFLOW_SIDECAR_OK;
}
