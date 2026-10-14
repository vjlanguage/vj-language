#include "vj/route_artifact.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <vector>

namespace {

constexpr size_t kHeaderSize = 88;
constexpr uint8_t kLittleEndian = 1;
constexpr uint8_t kWordSize = sizeof(void*);
constexpr uint32_t kRoutePayloadMagic = 0x56525231U; // "VRR1"
constexpr size_t kMaxRouteString = 1024 * 1024;

uint32_t crc32(const uint8_t* data, size_t size) {
    uint32_t crc = 0xFFFFFFFFU;
    while (size-- != 0) {
        crc ^= *data++;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1U) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }
    return ~crc;
}

void put16(uint8_t* out, uint16_t value) {
    out[0] = static_cast<uint8_t>(value);
    out[1] = static_cast<uint8_t>(value >> 8U);
}

void put32(uint8_t* out, uint32_t value) {
    for (size_t i = 0; i < 4; ++i) out[i] = static_cast<uint8_t>(value >> (i * 8));
}

void put64(uint8_t* out, uint64_t value) {
    for (size_t i = 0; i < 8; ++i) out[i] = static_cast<uint8_t>(value >> (i * 8));
}

uint16_t get16(const uint8_t* in) { return static_cast<uint16_t>(in[0]) | (static_cast<uint16_t>(in[1]) << 8U); }
uint32_t get32(const uint8_t* in) {
    return static_cast<uint32_t>(in[0]) | (static_cast<uint32_t>(in[1]) << 8U) |
           (static_cast<uint32_t>(in[2]) << 16U) | (static_cast<uint32_t>(in[3]) << 24U);
}
uint64_t get64(const uint8_t* in) {
    uint64_t value = 0;
    for (size_t i = 0; i < 8; ++i) value |= static_cast<uint64_t>(in[i]) << (i * 8);
    return value;
}

bool read_payload_string(const uint8_t* payload, size_t payload_size,
                         size_t* cursor, const char** value, uint32_t* length) {
    if (!payload || !cursor || !value || !length || *cursor > payload_size ||
        payload_size - *cursor < 4) return false;
    const uint32_t size = get32(payload + *cursor);
    *cursor += 4;
    if (size > payload_size - *cursor) return false;
    *value = reinterpret_cast<const char*>(payload + *cursor);
    *length = size;
    *cursor += size;
    return true;
}

void encode_header(const VjRouteArtifactHeader& header, uint8_t out[kHeaderSize], bool include_crc) {
    std::memset(out, 0, kHeaderSize);
    put32(out + 0, header.magic); put16(out + 4, header.version); put16(out + 6, header.header_size);
    out[8] = header.endian; out[9] = header.word_size; put16(out + 10, header.reserved);
    put32(out + 12, header.runtime_abi); put32(out + 16, header.stdlib_abi);
    put64(out + 20, header.payload_size); put32(out + 28, header.payload_crc32);
    put32(out + 32, include_crc ? header.header_crc32 : 0); put16(out + 36, header.target_size);
    put16(out + 38, header.reserved_target); std::memcpy(out + 40, header.target, 32);
    std::memcpy(out + 72, header.graph_fingerprint, 16);
}

VjRouteArtifactStatus decode_header(const uint8_t in[kHeaderSize], VjRouteArtifactHeader* out) {
    if (!out) return VJ_ROUTE_ARTIFACT_INVALID_ARGUMENT;
    out->magic = get32(in); out->version = get16(in + 4); out->header_size = get16(in + 6);
    out->endian = in[8]; out->word_size = in[9]; out->reserved = get16(in + 10);
    out->runtime_abi = get32(in + 12); out->stdlib_abi = get32(in + 16);
    out->payload_size = get64(in + 20); out->payload_crc32 = get32(in + 28);
    out->header_crc32 = get32(in + 32); out->target_size = get16(in + 36);
    out->reserved_target = get16(in + 38); std::memcpy(out->target, in + 40, 32);
    std::memcpy(out->graph_fingerprint, in + 72, 16);
    return VJ_ROUTE_ARTIFACT_OK;
}

bool read_exact(FILE* file, void* buffer, size_t size) { return size == 0 || std::fread(buffer, 1, size, file) == size; }
bool write_exact(FILE* file, const void* buffer, size_t size) { return size == 0 || std::fwrite(buffer, 1, size, file) == size; }

bool append32(std::vector<uint8_t>* out, uint32_t value) {
    if (!out || out->size() > VJ_ROUTE_ARTIFACT_MAX_PAYLOAD - 4) return false;
    const size_t offset = out->size(); out->resize(offset + 4); put32(out->data() + offset, value); return true;
}
bool append64(std::vector<uint8_t>* out, uint64_t value) {
    if (!out || out->size() > VJ_ROUTE_ARTIFACT_MAX_PAYLOAD - 8) return false;
    const size_t offset = out->size(); out->resize(offset + 8); put64(out->data() + offset, value); return true;
}
bool append_string(std::vector<uint8_t>* out, const char* value) {
    if (!value) value = "";
    const size_t length = std::strlen(value);
    if (length > kMaxRouteString || length > UINT32_MAX || !append32(out, static_cast<uint32_t>(length)) ||
        out->size() > VJ_ROUTE_ARTIFACT_MAX_PAYLOAD - length) return false;
    out->insert(out->end(), value, value + length); return true;
}

} // namespace

VjRouteArtifactStatus vj_route_artifact_write_routes_file(
    const VjRouteArtifactRouteRecord* routes, size_t route_count, const char* artifact_path,
    uint32_t runtime_abi, uint32_t stdlib_abi, const char* target,
    const uint8_t graph_fingerprint[VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE]) {
    if ((!routes && route_count != 0) || route_count > UINT32_MAX) return VJ_ROUTE_ARTIFACT_INVALID_ARGUMENT;
    std::vector<uint8_t> payload;
    payload.reserve(16 + route_count * 32);
    if (!append32(&payload, kRoutePayloadMagic) || !append32(&payload, 1) ||
        !append32(&payload, static_cast<uint32_t>(route_count)) || !append32(&payload, 0)) {
        return VJ_ROUTE_ARTIFACT_PAYLOAD_INVALID;
    }
    for (size_t index = 0; index < route_count; ++index) {
        const auto& route = routes[index];
        if (!append_string(&payload, route.method) || !append_string(&payload, route.path) ||
            !append_string(&payload, route.base_url) || !append_string(&payload, route.handler_identity) ||
            !append64(&payload, route.middleware_fingerprint) ||
            !append64(&payload, static_cast<uint64_t>(route.registration_index))) {
            return VJ_ROUTE_ARTIFACT_PAYLOAD_INVALID;
        }
    }
    return vj_route_artifact_write_file(payload.data(), payload.size(), artifact_path,
                                        runtime_abi, stdlib_abi, target, graph_fingerprint);
}

VjRouteArtifactStatus vj_route_artifact_write_file(
    const uint8_t* payload, size_t payload_size, const char* artifact_path,
    uint32_t runtime_abi, uint32_t stdlib_abi, const char* target,
    const uint8_t graph_fingerprint[VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE]) {
    if ((!payload && payload_size != 0) || !artifact_path || !target || !graph_fingerprint ||
        payload_size > VJ_ROUTE_ARTIFACT_MAX_PAYLOAD || std::strlen(target) >= VJ_ROUTE_ARTIFACT_TARGET_SIZE) {
        return VJ_ROUTE_ARTIFACT_INVALID_ARGUMENT;
    }
    VjRouteArtifactHeader header{};
    header.magic = VJ_ROUTE_ARTIFACT_MAGIC; header.version = VJ_ROUTE_ARTIFACT_VERSION;
    header.header_size = kHeaderSize; header.endian = kLittleEndian; header.word_size = kWordSize;
    header.runtime_abi = runtime_abi; header.stdlib_abi = stdlib_abi;
    header.payload_size = payload_size; header.payload_crc32 = crc32(payload, payload_size);
    header.target_size = static_cast<uint16_t>(std::strlen(target));
    std::memcpy(header.target, target, header.target_size); std::memcpy(header.graph_fingerprint, graph_fingerprint, 16);
    std::array<uint8_t, kHeaderSize> bytes{}; encode_header(header, bytes.data(), false);
    header.header_crc32 = crc32(bytes.data(), bytes.size()); encode_header(header, bytes.data(), true);

    std::string temporary = std::string(artifact_path) + ".tmp";
    FILE* file = std::fopen(temporary.c_str(), "wb");
    if (!file) return VJ_ROUTE_ARTIFACT_IO_ERROR;
    const bool ok = write_exact(file, bytes.data(), bytes.size()) && write_exact(file, payload, payload_size) &&
                    std::fflush(file) == 0 && std::fclose(file) == 0;
    if (!ok) { std::remove(temporary.c_str()); return VJ_ROUTE_ARTIFACT_IO_ERROR; }
    if (std::rename(temporary.c_str(), artifact_path) != 0) { std::remove(temporary.c_str()); return VJ_ROUTE_ARTIFACT_IO_ERROR; }
    return VJ_ROUTE_ARTIFACT_OK;
}

VjRouteArtifactStatus vj_route_artifact_read_file(
    const char* artifact_path, uint8_t** payload_out, size_t* payload_size_out, VjRouteArtifactHeader* header_out,
    uint32_t expected_runtime_abi, uint32_t expected_stdlib_abi, const char* expected_target,
    const uint8_t expected_graph_fingerprint[VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE]) {
    if (!artifact_path || !payload_out || !payload_size_out || !header_out || !expected_target || !expected_graph_fingerprint) return VJ_ROUTE_ARTIFACT_INVALID_ARGUMENT;
    *payload_out = nullptr; *payload_size_out = 0;
    FILE* file = std::fopen(artifact_path, "rb"); if (!file) return VJ_ROUTE_ARTIFACT_IO_ERROR;
    std::array<uint8_t, kHeaderSize> bytes{};
    if (!read_exact(file, bytes.data(), bytes.size())) { std::fclose(file); return VJ_ROUTE_ARTIFACT_TRUNCATED; }
    VjRouteArtifactHeader header{}; decode_header(bytes.data(), &header);
    std::array<uint8_t, kHeaderSize> header_for_crc = bytes; std::memset(header_for_crc.data() + 32, 0, 4);
    if (header.magic != VJ_ROUTE_ARTIFACT_MAGIC) { std::fclose(file); return VJ_ROUTE_ARTIFACT_BAD_MAGIC; }
    if (header.version != VJ_ROUTE_ARTIFACT_VERSION || header.header_size != kHeaderSize || header.endian != kLittleEndian || header.word_size != kWordSize) { std::fclose(file); return VJ_ROUTE_ARTIFACT_UNSUPPORTED_VERSION; }
    if (header.header_crc32 != crc32(header_for_crc.data(), header_for_crc.size())) { std::fclose(file); return VJ_ROUTE_ARTIFACT_CHECKSUM_MISMATCH; }
    if (header.payload_size > VJ_ROUTE_ARTIFACT_MAX_PAYLOAD || header.payload_size > std::numeric_limits<size_t>::max()) { std::fclose(file); return VJ_ROUTE_ARTIFACT_SIZE_MISMATCH; }
    if (header.runtime_abi != expected_runtime_abi || header.stdlib_abi != expected_stdlib_abi) { std::fclose(file); return VJ_ROUTE_ARTIFACT_ABI_MISMATCH; }
    if (header.target_size >= VJ_ROUTE_ARTIFACT_TARGET_SIZE || std::strlen(expected_target) != header.target_size || std::memcmp(header.target, expected_target, header.target_size) != 0) { std::fclose(file); return VJ_ROUTE_ARTIFACT_TARGET_MISMATCH; }
    if (std::memcmp(header.graph_fingerprint, expected_graph_fingerprint, 16) != 0) { std::fclose(file); return VJ_ROUTE_ARTIFACT_FINGERPRINT_MISMATCH; }
    const size_t size = static_cast<size_t>(header.payload_size); uint8_t* payload = size == 0 ? nullptr : new (std::nothrow) uint8_t[size];
    if (size != 0 && !payload) { std::fclose(file); return VJ_ROUTE_ARTIFACT_IO_ERROR; }
    if (!read_exact(file, payload, size)) { delete[] payload; std::fclose(file); return VJ_ROUTE_ARTIFACT_TRUNCATED; }
    const int trailing = std::fgetc(file); std::fclose(file);
    if (trailing != EOF || crc32(payload, size) != header.payload_crc32) { delete[] payload; return trailing != EOF ? VJ_ROUTE_ARTIFACT_SIZE_MISMATCH : VJ_ROUTE_ARTIFACT_CHECKSUM_MISMATCH; }
    *payload_out = payload; *payload_size_out = size; *header_out = header; return VJ_ROUTE_ARTIFACT_OK;
}

void vj_route_artifact_free(uint8_t* payload) { delete[] payload; }

VjRouteArtifactStatus vj_route_artifact_decode_routes(
    const uint8_t* payload, size_t payload_size,
    VjRouteArtifactDecodedRoute* routes, size_t route_capacity,
    size_t* route_count_out) {
    if (!payload || !route_count_out) return VJ_ROUTE_ARTIFACT_INVALID_ARGUMENT;
    *route_count_out = 0;
    if (payload_size < 16 || get32(payload) != kRoutePayloadMagic ||
        get32(payload + 4) != 1) return VJ_ROUTE_ARTIFACT_PAYLOAD_INVALID;
    const uint32_t count = get32(payload + 8);
    if (count > VJ_ROUTE_ARTIFACT_MAX_PAYLOAD) return VJ_ROUTE_ARTIFACT_PAYLOAD_INVALID;
    if (count != 0 && (!routes || route_capacity < count)) {
        return VJ_ROUTE_ARTIFACT_INVALID_ARGUMENT;
    }
    size_t cursor = 16;
    for (uint32_t index = 0; index < count; ++index) {
        VjRouteArtifactDecodedRoute decoded{};
        if (!read_payload_string(payload, payload_size, &cursor,
                                 &decoded.method, &decoded.method_size) ||
            !read_payload_string(payload, payload_size, &cursor,
                                 &decoded.path, &decoded.path_size) ||
            !read_payload_string(payload, payload_size, &cursor,
                                 &decoded.base_url, &decoded.base_url_size) ||
            !read_payload_string(payload, payload_size, &cursor,
                                 &decoded.handler_identity,
                                 &decoded.handler_identity_size) ||
            payload_size - cursor < 16) {
            return VJ_ROUTE_ARTIFACT_PAYLOAD_INVALID;
        }
        decoded.middleware_fingerprint = get64(payload + cursor);
        decoded.registration_index = static_cast<int64_t>(get64(payload + cursor + 8));
        cursor += 16;
        if (routes) routes[index] = decoded;
    }
    if (cursor != payload_size) return VJ_ROUTE_ARTIFACT_SIZE_MISMATCH;
    *route_count_out = count;
    return VJ_ROUTE_ARTIFACT_OK;
}
