#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace {

constexpr uint64_t kQnan = 0x7FF8000000000000ULL;
constexpr uint64_t kIntTag = 2ULL << 48;

void append_u64(std::vector<uint8_t>* bytes, uint64_t value) {
    for (unsigned shift = 0; shift < 64; shift += 8) {
        bytes->push_back(static_cast<uint8_t>(value >> shift));
    }
}

void append_field(std::vector<uint8_t>* bytes, const char* name, uint8_t kind,
                  const std::vector<uint8_t>& payload) {
    const size_t name_length = std::strlen(name);
    append_u64(bytes, name_length);
    bytes->insert(bytes->end(), name, name + name_length);
    bytes->push_back(kind);
    bytes->insert(bytes->end(), 7, 0);
    append_u64(bytes, payload.size());
    bytes->insert(bytes->end(), payload.begin(), payload.end());
}

bool write_result(const char* path, uint8_t kind, uint64_t instructions,
                  const std::vector<uint8_t>& payload) {
    std::ofstream result(path, std::ios::binary | std::ios::trunc);
    if (!result) return false;
    result.write("VJL5RES2", 8);
    result.put(static_cast<char>(kind));
    const char padding[7] = {};
    result.write(padding, sizeof(padding));
    for (unsigned shift = 0; shift < 64; shift += 8) {
        result.put(static_cast<char>(instructions >> shift));
    }
    for (unsigned shift = 0; shift < 64; shift += 8) {
        result.put(static_cast<char>(payload.size() >> shift));
    }
    result.write(reinterpret_cast<const char*>(payload.data()),
                 static_cast<std::streamsize>(payload.size()));
    return result.good();
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 10 || !argv[9]) return 64;
    const char* mode = std::getenv("VJ_L5_MALFORMED_WORKER_MODE");
    if (!mode) return 64;

    if (std::strcmp(mode, "scalar") == 0) {
        std::vector<uint8_t> payload;
        append_u64(&payload, 0x7FFC000000000001ULL);
        return write_result(argv[9], 0, 1, payload) ? 0 : 73;
    }
    if (std::strcmp(mode, "usage") == 0) {
        std::vector<uint8_t> payload;
        append_u64(&payload, kQnan | kIntTag | 7);
        return write_result(argv[9], 0, UINT64_MAX, payload) ? 0 : 73;
    }
    if (std::strcmp(mode, "struct") == 0) {
        const char* type_id_text = std::getenv("VJ_L5_FORGED_STRUCT_TYPE_ID");
        if (!type_id_text) return 64;
        char* end = nullptr;
        const uint64_t type_id = std::strtoull(type_id_text, &end, 10);
        if (end == type_id_text || *end != '\0') return 64;
        std::vector<uint8_t> integer_payload;
        append_u64(&integer_payload, kQnan | kIntTag | 29);
        const std::vector<uint8_t> string_payload{'t', 'y', 'p', 'e', 'd'};
        std::vector<uint8_t> payload;
        append_u64(&payload, type_id);
        append_u64(&payload, 2);
        append_field(&payload, "x", 0, integer_payload);
        append_field(&payload, "unexpected", 1, string_payload);
        return write_result(argv[9], 3, 1, payload) ? 0 : 73;
    }
    return 64;
}
