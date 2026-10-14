#include "vj/startup_image.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "vj/bytecode.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "utils/vj_alloc.hpp"

namespace {

// Bump whenever the VM/native runtime value or ownership contract changes.
// Startup images are executable runtime state; reusing one across a detached
// database-result ABI change would silently run the old ownership semantics.
constexpr uint32_t kRuntimeAbi = 2;
constexpr uint32_t kStdlibAbi = 1;
constexpr size_t kSerializedHeaderSize = VJ_STARTUP_IMAGE_HEADER_SIZE;
constexpr uint16_t kPreparedLegacyVersion = 2;
constexpr uint16_t kPreparedVersion = 3;
constexpr size_t kPreparedHeaderSize = 48;
constexpr uint32_t kPreparedFlags = VJ_STARTUP_IMAGE_FLAG_LINKED_BYTECODE |
                                     VJ_STARTUP_IMAGE_FLAG_PREPARED_STATE;

using Crc32Table = std::array<std::array<uint32_t, 256>, 8>;

constexpr Crc32Table make_crc32_table() {
    Crc32Table table{};
    for (uint32_t index = 0; index < table[0].size(); ++index) {
        uint32_t value = index;
        for (int bit = 0; bit < 8; ++bit) {
            value = (value >> 1U) ^ (0xEDB88320U & (0U - (value & 1U)));
        }
        table[0][index] = value;
    }
    for (size_t table_index = 1; table_index < table.size(); ++table_index) {
        for (size_t index = 0; index < table[table_index].size(); ++index) {
            const uint32_t value = table[table_index - 1][index];
            table[table_index][index] = table[0][value & 0xFFU] ^ (value >> 8U);
        }
    }
    return table;
}

constexpr Crc32Table kCrc32Table = make_crc32_table();

using StartupClock = std::chrono::steady_clock;

double startup_image_elapsed_ms(StartupClock::time_point started) {
    return std::chrono::duration<double, std::milli>(StartupClock::now() - started).count();
}

void startup_image_trace_phase(const char* phase, StartupClock::time_point started) {
    if (std::getenv("VJ_STARTUP_TRACE_FILE")) {
        // Prepared-image selection can run before the VM-owned startup trace
        // exists. Publish these loader phases through the process boundary so
        // the selector cannot silently hide the dominant cold-start cost.
        vj::runtime::startup_trace_process_event(phase, startup_image_elapsed_ms(started));
    }
}

#if defined(__APPLE__) && defined(__aarch64__) && defined(__clang__) && \
    __has_builtin(__builtin_arm_crc32b) && __has_builtin(__builtin_arm_crc32d)
__attribute__((target("crc")))
uint32_t crc32_hardware(const uint8_t* data, size_t size) {
    uint32_t crc = 0xFFFFFFFFU;
    while (size >= sizeof(uint64_t)) {
        uint64_t block = 0;
        std::memcpy(&block, data, sizeof(block));
        crc = __builtin_arm_crc32d(crc, block);
        data += sizeof(block);
        size -= sizeof(block);
    }
    while (size != 0) {
        crc = __builtin_arm_crc32b(crc, *data++);
        --size;
    }
    return ~crc;
}

#endif

const char* target_identity() {
#if defined(__APPLE__)
#if defined(__aarch64__)
    return "macos-aarch64";
#elif defined(__x86_64__)
    return "macos-x86_64";
#else
    return "macos-unknown";
#endif
#elif defined(__linux__)
#if defined(__aarch64__)
    return "linux-aarch64";
#elif defined(__x86_64__)
    return "linux-x86_64";
#else
    return "linux-unknown";
#endif
#else
    return "unknown";
#endif
}

const char* target_triple() {
#if defined(__APPLE__)
#if defined(__aarch64__)
    return "aarch64-apple-darwin";
#elif defined(__x86_64__)
    return "x86_64-apple-darwin";
#else
    return "unknown-apple-darwin";
#endif
#elif defined(__linux__)
#if defined(__aarch64__)
    return "aarch64-unknown-linux-gnu";
#elif defined(__x86_64__)
    return "x86_64-unknown-linux-gnu";
#else
    return "unknown-unknown-linux-gnu";
#endif
#else
    return "unknown-unknown-unknown";
#endif
}

uint32_t crc32(const uint8_t* data, size_t size) {
#if defined(__APPLE__) && defined(__aarch64__) && defined(__clang__) && \
    __has_builtin(__builtin_arm_crc32b) && __has_builtin(__builtin_arm_crc32d)
    return crc32_hardware(data, size);
#endif
    uint32_t crc = 0xFFFFFFFFU;
    while (size >= 8) {
        const uint32_t low = static_cast<uint32_t>(data[0]) |
                             (static_cast<uint32_t>(data[1]) << 8U) |
                             (static_cast<uint32_t>(data[2]) << 16U) |
                             (static_cast<uint32_t>(data[3]) << 24U);
        const uint32_t high = static_cast<uint32_t>(data[4]) |
                              (static_cast<uint32_t>(data[5]) << 8U) |
                              (static_cast<uint32_t>(data[6]) << 16U) |
                              (static_cast<uint32_t>(data[7]) << 24U);
        const uint32_t mixed = crc ^ low;
        crc = kCrc32Table[7][mixed & 0xFFU] ^
              kCrc32Table[6][(mixed >> 8U) & 0xFFU] ^
              kCrc32Table[5][(mixed >> 16U) & 0xFFU] ^
              kCrc32Table[4][(mixed >> 24U) & 0xFFU] ^
              kCrc32Table[3][high & 0xFFU] ^
              kCrc32Table[2][(high >> 8U) & 0xFFU] ^
              kCrc32Table[1][(high >> 16U) & 0xFFU] ^
              kCrc32Table[0][(high >> 24U) & 0xFFU];
        data += 8;
        size -= 8;
    }
    while (size != 0) {
        crc = kCrc32Table[0][(crc ^ *data++) & 0xFFU] ^ (crc >> 8U);
        --size;
    }
    return ~crc;
}

uint32_t crc32_matrix_times(const uint32_t* matrix, uint32_t vector) {
    uint32_t result = 0;
    while (vector != 0) {
        if ((vector & 1U) != 0) result ^= *matrix;
        vector >>= 1U;
        ++matrix;
    }
    return result;
}

void crc32_matrix_square(uint32_t* square, const uint32_t* matrix) {
    for (size_t index = 0; index < 32; ++index) {
        square[index] = crc32_matrix_times(matrix, matrix[index]);
    }
}

// Combine two finalized CRC-32 values without rereading either input.  The
// prepared writer stores one CRC for the contiguous bytecode+state payload,
// while the legacy v2 reader continues to authenticate its two old fields.
uint32_t crc32_combine(uint32_t first, uint32_t second, uint64_t second_size) {
    if (second_size == 0) return first;
    uint32_t odd[32] = {};
    uint32_t even[32] = {};
    odd[0] = 0xEDB88320U;
    uint32_t row = 1;
    for (size_t index = 1; index < 32; ++index) {
        odd[index] = row;
        row <<= 1U;
    }
    crc32_matrix_square(even, odd);
    crc32_matrix_square(odd, even);
    do {
        crc32_matrix_square(even, odd);
        if ((second_size & 1U) != 0) first = crc32_matrix_times(even, first);
        second_size >>= 1U;
        if (second_size == 0) break;
        crc32_matrix_square(odd, even);
        if ((second_size & 1U) != 0) first = crc32_matrix_times(odd, first);
        second_size >>= 1U;
    } while (second_size != 0);
    return first ^ second;
}

void put16(uint8_t* out, uint16_t value) {
    out[0] = static_cast<uint8_t>(value);
    out[1] = static_cast<uint8_t>(value >> 8U);
}

void put32(uint8_t* out, uint32_t value) {
    for (int i = 0; i < 4; ++i) out[i] = static_cast<uint8_t>(value >> (i * 8));
}

void put64(uint8_t* out, uint64_t value) {
    for (int i = 0; i < 8; ++i) out[i] = static_cast<uint8_t>(value >> (i * 8));
}

uint16_t get16(const uint8_t* in) {
    return static_cast<uint16_t>(in[0]) | static_cast<uint16_t>(in[1]) << 8U;
}

uint32_t get32(const uint8_t* in) {
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) value |= static_cast<uint32_t>(in[i]) << (i * 8);
    return value;
}

uint64_t get64(const uint8_t* in) {
    uint64_t value = 0;
    for (int i = 0; i < 8; ++i) value |= static_cast<uint64_t>(in[i]) << (i * 8);
    return value;
}

uint64_t fingerprint64(const uint8_t* data, size_t size, uint64_t seed) {
    uint64_t hash = seed;
    for (size_t index = 0; index < size; ++index) {
        hash ^= data[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

void compute_module_fingerprint(const uint8_t* payload, size_t payload_size,
                                uint8_t out[VJ_STARTUP_IMAGE_MODULE_FINGERPRINT_SIZE]) {
    put64(out, fingerprint64(payload, payload_size, 14695981039346656037ULL));
    put64(out + 8, fingerprint64(payload, payload_size, 1099511628211ULL));
}

bool verify_payload(const uint8_t* data, size_t size, uint32_t expected_crc,
                    const uint8_t expected_fingerprint[
                        VJ_STARTUP_IMAGE_MODULE_FINGERPRINT_SIZE]) {
    // The outer CRC is the image-integrity check for the immutable payload.
    // The payload fingerprint is part of the authenticated artifact identity,
    // not advisory metadata. CRC catches accidental corruption; the two
    // independent FNV streams bind the payload to the published module
    // identity and must reject a header-only identity rewrite.
    if (!expected_fingerprint) return false;
    uint8_t actual_fingerprint[VJ_STARTUP_IMAGE_MODULE_FINGERPRINT_SIZE];
    compute_module_fingerprint(data, size, actual_fingerprint);
    if (std::memcmp(actual_fingerprint, expected_fingerprint,
                    VJ_STARTUP_IMAGE_MODULE_FINGERPRINT_SIZE) != 0) {
        return false;
    }
    uint32_t crc = 0xFFFFFFFFU;
#if defined(__APPLE__) && defined(__aarch64__) && defined(__clang__) && \
    __has_builtin(__builtin_arm_crc32b) && __has_builtin(__builtin_arm_crc32d)
    while (size >= sizeof(uint64_t)) {
        uint64_t block = 0;
        std::memcpy(&block, data, sizeof(block));
        crc = __builtin_arm_crc32d(crc, block);
        data += sizeof(block);
        size -= sizeof(block);
    }
#endif
    while (size != 0) {
        const uint8_t value = *data++;
#if defined(__APPLE__) && defined(__aarch64__) && defined(__clang__) && \
    __has_builtin(__builtin_arm_crc32b) && __has_builtin(__builtin_arm_crc32d)
        crc = __builtin_arm_crc32b(crc, value);
#else
        crc = kCrc32Table[0][(crc ^ value) & 0xFFU] ^ (crc >> 8U);
#endif
        --size;
    }
    return ~crc == expected_crc;
}

bool read_file(const char* path, std::vector<uint8_t>* bytes) {
    FILE* file = std::fopen(path, "rb");
    if (!file) return false;
    if (std::fseek(file, 0, SEEK_END) != 0) { std::fclose(file); return false; }
    const long size = std::ftell(file);
    if (size <= 0 || static_cast<uint64_t>(size) > VJ_STARTUP_IMAGE_MAX_SIZE ||
        std::fseek(file, 0, SEEK_SET) != 0) {
        std::fclose(file);
        return false;
    }
    bytes->resize(static_cast<size_t>(size));
    const size_t read = std::fread(bytes->data(), 1, bytes->size(), file);
    std::fclose(file);
    return read == bytes->size();
}

bool image_body_fits_budget(size_t header_size, size_t body_size) {
    return header_size <= VJ_STARTUP_IMAGE_MAX_SIZE &&
           body_size <= VJ_STARTUP_IMAGE_MAX_SIZE - header_size;
}

void encode_header(const VjStartupImageHeader& header, uint8_t out[kSerializedHeaderSize],
                   bool include_crc) {
    std::memset(out, 0, kSerializedHeaderSize);
    put32(out + 0, header.magic);
    put16(out + 4, header.version);
    put16(out + 6, header.header_size);
    out[8] = header.endian;
    out[9] = header.word_size;
    put16(out + 10, header.reserved_header);
    put32(out + 12, header.runtime_abi);
    put32(out + 16, header.stdlib_abi);
    put64(out + 20, header.capability_mask);
    put16(out + 28, header.target_size);
    put16(out + 30, header.module_count);
    std::memcpy(out + 32, header.target, VJ_STARTUP_IMAGE_TARGET_SIZE);
    std::memcpy(out + 64, header.module_fingerprint,
                VJ_STARTUP_IMAGE_MODULE_FINGERPRINT_SIZE);
    put64(out + 80, header.payload_size);
    put32(out + 88, header.payload_crc32);
    put32(out + 92, include_crc ? header.header_crc32 : 0);
    put32(out + 96, header.flags);
    put32(out + 100, header.reserved);
}

VjStartupImageHeader make_header(const uint8_t* payload, size_t payload_size,
                                 uint16_t module_count) {
    VjStartupImageHeader header{};
    header.magic = VJ_STARTUP_IMAGE_MAGIC;
    header.version = VJ_STARTUP_IMAGE_VERSION;
    header.header_size = kSerializedHeaderSize;
    header.endian = VJ_STARTUP_IMAGE_ENDIAN_LITTLE;
    header.word_size = sizeof(void*);
    header.runtime_abi = kRuntimeAbi;
    header.stdlib_abi = kStdlibAbi;
    header.capability_mask = 0;
    header.target_size = static_cast<uint16_t>(std::min(
        std::strlen(target_triple()), static_cast<size_t>(VJ_STARTUP_IMAGE_TARGET_SIZE)));
    header.module_count = module_count;
    std::memcpy(header.target, target_triple(), header.target_size);
    compute_module_fingerprint(payload, payload_size, header.module_fingerprint);
    header.payload_size = payload_size;
    header.payload_crc32 = crc32(payload, payload_size);
    header.flags = VJ_STARTUP_IMAGE_FLAG_LINKED_BYTECODE;
    return header;
}

void encode_prepared_header(uint64_t bytecode_size, uint64_t state_size,
                            uint32_t payload_crc, uint32_t reserved_crc,
                            uint32_t target_crc, uint32_t header_crc,
                            uint8_t out[kPreparedHeaderSize],
                            bool include_crc) {
    std::memset(out, 0, kPreparedHeaderSize);
    put32(out + 0, VJ_STARTUP_IMAGE_MAGIC);
    put16(out + 4, kPreparedVersion);
    put16(out + 6, kPreparedHeaderSize);
    put32(out + 8, kRuntimeAbi);
    put64(out + 12, bytecode_size);
    put64(out + 20, state_size);
    put32(out + 28, payload_crc);
    put32(out + 32, reserved_crc);
    put32(out + 36, include_crc ? header_crc : 0);
    put32(out + 40, kPreparedFlags);
    put32(out + 44, target_crc);
}

VjStartupImageStatus validate(const uint8_t* bytes, size_t image_size,
                              const uint8_t** payload_out,
                              size_t* payload_size_out,
                              bool verify_image_payload = true) {
    if (!bytes || image_size < kSerializedHeaderSize) return VJ_STARTUP_IMAGE_TRUNCATED;
    if (get32(bytes) != VJ_STARTUP_IMAGE_MAGIC) return VJ_STARTUP_IMAGE_BAD_MAGIC;
    if (get16(bytes + 4) != VJ_STARTUP_IMAGE_VERSION ||
        get16(bytes + 6) != kSerializedHeaderSize || bytes[8] != VJ_STARTUP_IMAGE_ENDIAN_LITTLE ||
        bytes[9] != sizeof(void*) || get32(bytes + 12) != kRuntimeAbi ||
        get32(bytes + 16) != kStdlibAbi || get64(bytes + 20) != 0) {
        return VJ_STARTUP_IMAGE_UNSUPPORTED_VERSION;
    }
    const uint16_t target_size = get16(bytes + 28);
    if (target_size == 0 || target_size > VJ_STARTUP_IMAGE_TARGET_SIZE ||
        target_size != std::strlen(target_triple()) ||
        std::memcmp(bytes + 32, target_triple(), target_size) != 0 ||
        get16(bytes + 30) == 0) {
        return VJ_STARTUP_IMAGE_UNSUPPORTED_TARGET;
    }
    const uint32_t flags = get32(bytes + 96);
    if ((flags & VJ_STARTUP_IMAGE_FLAG_PREPARED_STATE) != 0 ||
        (flags & ~VJ_STARTUP_IMAGE_FLAG_LINKED_BYTECODE) != 0 ||
        (flags & VJ_STARTUP_IMAGE_FLAG_LINKED_BYTECODE) == 0) {
        // Do not silently treat a future prepared-state payload as bytecode.
        // A v2 reader must implement relocation and restore before accepting
        // VJ_STARTUP_IMAGE_FLAG_PREPARED_STATE.
        return VJ_STARTUP_IMAGE_UNSUPPORTED_PAYLOAD;
    }
    const uint64_t payload_size = get64(bytes + 80);
    if (!image_body_fits_budget(kSerializedHeaderSize, static_cast<size_t>(payload_size)) ||
        payload_size != image_size - kSerializedHeaderSize) {
        return VJ_STARTUP_IMAGE_SIZE_MISMATCH;
    }
    std::array<uint8_t, kSerializedHeaderSize> header_copy{};
    std::memcpy(header_copy.data(), bytes, kSerializedHeaderSize);
    const uint32_t expected_header_crc = get32(header_copy.data() + 92);
    put32(header_copy.data() + 92, 0);
    if (crc32(header_copy.data(), header_copy.size()) != expected_header_crc) {
        return VJ_STARTUP_IMAGE_CHECKSUM_MISMATCH;
    }
    const uint8_t* payload = bytes + kSerializedHeaderSize;
    if (verify_image_payload &&
        !verify_payload(payload, static_cast<size_t>(payload_size), get32(bytes + 88),
                        bytes + 64)) {
        return VJ_STARTUP_IMAGE_CHECKSUM_MISMATCH;
    }
    *payload_out = payload;
    *payload_size_out = static_cast<size_t>(payload_size);
    return VJ_STARTUP_IMAGE_OK;
}

}  // namespace

VJ_API VjStartupImageStatus vj_startup_image_write_file(const char* bytecode_path,
                                                        const char* image_path) {
    if (!bytecode_path || !image_path) return VJ_STARTUP_IMAGE_INVALID_ARGUMENT;
    std::vector<uint8_t> payload;
    if (!read_file(bytecode_path, &payload)) return VJ_STARTUP_IMAGE_IO_ERROR;
    const VjStartupImageHeader header = make_header(payload.data(), payload.size(), 1);
    std::array<uint8_t, kSerializedHeaderSize> encoded{};
    encode_header(header, encoded.data(), false);
    VjStartupImageHeader finalized = header;
    finalized.header_crc32 = crc32(encoded.data(), encoded.size());
    encode_header(finalized, encoded.data(), true);
    FILE* file = std::fopen(image_path, "wb");
    if (!file) return VJ_STARTUP_IMAGE_IO_ERROR;
    const bool ok = std::fwrite(encoded.data(), 1, encoded.size(), file) == encoded.size() &&
                    std::fwrite(payload.data(), 1, payload.size(), file) == payload.size();
    std::fclose(file);
    return ok ? VJ_STARTUP_IMAGE_OK : VJ_STARTUP_IMAGE_IO_ERROR;
}

VJ_API VjStartupImageStatus vj_startup_image_write_module(const BCModule* module,
                                                          const char* image_path) {
    if (!module || !image_path) return VJ_STARTUP_IMAGE_INVALID_ARGUMENT;
    size_t payload_size = 0;
    uint8_t* serialized = bc_serialize_startup_image(module, &payload_size);
    if (!serialized || payload_size == 0 ||
        !image_body_fits_budget(kSerializedHeaderSize, payload_size)) {
        if (serialized) vj_heap_free(serialized);
        return VJ_STARTUP_IMAGE_BYTECODE_INVALID;
    }
    VjStartupImageHeader header = make_header(
        serialized, payload_size,
        static_cast<uint16_t>(std::min(
            module->initializer_count + 1,
            static_cast<size_t>(std::numeric_limits<uint16_t>::max()))));
    std::array<uint8_t, kSerializedHeaderSize> encoded{};
    encode_header(header, encoded.data(), false);
    header.header_crc32 = crc32(encoded.data(), encoded.size());
    encode_header(header, encoded.data(), true);
    FILE* file = std::fopen(image_path, "wb");
    if (!file) {
        vj_heap_free(serialized);
        return VJ_STARTUP_IMAGE_IO_ERROR;
    }
    const bool ok = std::fwrite(encoded.data(), 1, encoded.size(), file) == encoded.size() &&
                    std::fwrite(serialized, 1, payload_size, file) == payload_size;
    std::fclose(file);
    vj_heap_free(serialized);
    return ok ? VJ_STARTUP_IMAGE_OK : VJ_STARTUP_IMAGE_IO_ERROR;
}

VJ_API VjStartupImageStatus vj_startup_image_write_prepared(const BCModule* module,
                                                            const uint8_t* state_bytes,
                                                            size_t state_size,
                                                            const char* image_path) {
    if (!module || (!state_bytes && state_size != 0) || !image_path) {
        return VJ_STARTUP_IMAGE_INVALID_ARGUMENT;
    }
    size_t bytecode_size = 0;
    uint8_t* bytecode = bc_serialize_startup_image(module, &bytecode_size);
    if (!bytecode || bytecode_size == 0 ||
        !image_body_fits_budget(kPreparedHeaderSize, bytecode_size) ||
        state_size > VJ_STARTUP_IMAGE_MAX_SIZE - kPreparedHeaderSize - bytecode_size) {
        if (bytecode) vj_heap_free(bytecode);
        return VJ_STARTUP_IMAGE_BYTECODE_INVALID;
    }
    std::array<uint8_t, kPreparedHeaderSize> encoded{};
    const uint32_t target_crc = crc32(reinterpret_cast<const uint8_t*>(target_identity()),
                                       std::strlen(target_identity()));
    const uint32_t bytecode_crc = crc32(bytecode, bytecode_size);
    const uint32_t state_crc = crc32(state_bytes, state_size);
    const uint32_t payload_crc = crc32_combine(bytecode_crc, state_crc, state_size);
    encode_prepared_header(bytecode_size, state_size, payload_crc, 0, target_crc, 0,
                           encoded.data(), false);
    const uint32_t header_crc = crc32(encoded.data(), encoded.size());
    encode_prepared_header(bytecode_size, state_size, payload_crc, 0, target_crc,
                           header_crc, encoded.data(), true);
    FILE* file = std::fopen(image_path, "wb");
    if (!file) {
        vj_heap_free(bytecode);
        return VJ_STARTUP_IMAGE_IO_ERROR;
    }
    const bool ok = std::fwrite(encoded.data(), 1, encoded.size(), file) == encoded.size() &&
                    std::fwrite(bytecode, 1, bytecode_size, file) == bytecode_size &&
                    std::fwrite(state_bytes, 1, state_size, file) == state_size;
    std::fclose(file);
    vj_heap_free(bytecode);
    return ok ? VJ_STARTUP_IMAGE_OK : VJ_STARTUP_IMAGE_IO_ERROR;
}

static BCModule* read_module_impl(const char* image_path,
                                  VjStartupImageStatus* status_out,
                                  bool verify_image_payload) {
    if (status_out) *status_out = VJ_STARTUP_IMAGE_OK;
    if (!image_path) {
        if (status_out) *status_out = VJ_STARTUP_IMAGE_INVALID_ARGUMENT;
        return nullptr;
    }
#if defined(__unix__) || defined(__APPLE__)
    StartupClock::time_point phase_started = StartupClock::now();
    const int descriptor = open(image_path, O_RDONLY);
    if (descriptor < 0) {
        if (status_out) *status_out = VJ_STARTUP_IMAGE_IO_ERROR;
        return nullptr;
    }
    struct stat file_stat {};
    if (fstat(descriptor, &file_stat) != 0 || file_stat.st_size <= 0 ||
        static_cast<uint64_t>(file_stat.st_size) > VJ_STARTUP_IMAGE_MAX_SIZE) {
        close(descriptor);
        if (status_out) *status_out = VJ_STARTUP_IMAGE_IO_ERROR;
        return nullptr;
    }
    const size_t image_size = static_cast<size_t>(file_stat.st_size);
    void* mapped = mmap(nullptr, image_size, PROT_READ, MAP_PRIVATE, descriptor, 0);
    close(descriptor);
    if (mapped == MAP_FAILED) {
        if (status_out) *status_out = VJ_STARTUP_IMAGE_IO_ERROR;
        return nullptr;
    }
    startup_image_trace_phase("startup.image.linked.mmap", phase_started);
    phase_started = StartupClock::now();
    const uint8_t* payload = nullptr;
    size_t payload_size = 0;
    const VjStartupImageStatus status = validate(
        static_cast<const uint8_t*>(mapped), image_size, &payload, &payload_size,
        verify_image_payload);
    if (status != VJ_STARTUP_IMAGE_OK) {
        munmap(mapped, image_size);
        if (status_out) *status_out = status;
        return nullptr;
    }
    startup_image_trace_phase(
        verify_image_payload ? "startup.image.linked.payload-verified"
                             : "startup.image.linked.trusted-no-payload-scan",
        phase_started);
    // The canonical deserializer retains this mapping for code and metadata.
    // The wrapper has already authenticated the container, so a generated
    // image cannot reach this point with a truncated payload.
    // The startup-image container has already authenticated the complete
    // immutable bytecode payload with its outer CRC. Recomputing the embedded
    // bytecode checksum here scans the same payload a second time; use the
    // verified deserializer, as the prepared-image reader does below.
    BCModule* module = bc_deserialize_with_backing_verified(
        payload, payload_size, mapped, image_size);
    if (!module) munmap(mapped, image_size);
#else
    std::vector<uint8_t> image;
    if (!read_file(image_path, &image)) {
        if (status_out) *status_out = VJ_STARTUP_IMAGE_IO_ERROR;
        return nullptr;
    }
    const uint8_t* payload = nullptr;
    size_t payload_size = 0;
    const VjStartupImageStatus status = validate(
        image.data(), image.size(), &payload, &payload_size, verify_image_payload);
    if (status != VJ_STARTUP_IMAGE_OK) {
        if (status_out) *status_out = status;
        return nullptr;
    }
    BCModule* module = verify_image_payload
        ? bc_deserialize(payload, payload_size)
        : bc_deserialize_with_backing_verified(payload, payload_size, nullptr, 0);
#endif
    if (module && (module->header.flags & BC_FLAG_STARTUP_BODY_SLICES) != 0 &&
        !bc_enable_mapped_lazy_bodies(module)) {
        bc_module_destroy(module);
        module = nullptr;
        if (status_out) *status_out = VJ_STARTUP_IMAGE_BYTECODE_INVALID;
    }
    if (!module && status_out) *status_out = VJ_STARTUP_IMAGE_BYTECODE_INVALID;
    return module;
}

VJ_API BCModule* vj_startup_image_read_module(const char* image_path,
                                              VjStartupImageStatus* status_out) {
    return read_module_impl(image_path, status_out, true);
}

VJ_API BCModule* vj_startup_image_read_module_trusted(const char* image_path,
                                                      VjStartupImageStatus* status_out) {
    // Only the local adjacent-artifact selector may call this after it has
    // validated the source graph, compiler/runtime identity, and published
    // image size/mtime. Header, ABI, bounds, metadata, and bytecode structure
    // checks remain mandatory; only the full immutable payload rescan is
    // skipped. Explicit user-supplied images continue through the strict API.
    return read_module_impl(image_path, status_out, false);
}

static BCModule* read_prepared_image_impl(const char* image_path,
                                          uint8_t** state_bytes_out,
                                          size_t* state_size_out,
                                          VjStartupImageStatus* status_out,
                                          bool verify_payload) {
    if (state_bytes_out) *state_bytes_out = nullptr;
    if (state_size_out) *state_size_out = 0;
    if (status_out) *status_out = VJ_STARTUP_IMAGE_OK;
    if (!image_path || !state_bytes_out || !state_size_out) {
        if (status_out) *status_out = VJ_STARTUP_IMAGE_INVALID_ARGUMENT;
        return nullptr;
    }
#if defined(__unix__) || defined(__APPLE__)
    const StartupClock::time_point load_started = StartupClock::now();
    StartupClock::time_point phase_started = load_started;
    const int descriptor = open(image_path, O_RDONLY);
    if (descriptor < 0) {
        if (status_out) *status_out = VJ_STARTUP_IMAGE_IO_ERROR;
        return nullptr;
    }
    struct stat file_stat {};
    if (fstat(descriptor, &file_stat) != 0 || file_stat.st_size <= 0 ||
        static_cast<uint64_t>(file_stat.st_size) > VJ_STARTUP_IMAGE_MAX_SIZE) {
        close(descriptor);
        if (status_out) *status_out = VJ_STARTUP_IMAGE_IO_ERROR;
        return nullptr;
    }
    const size_t image_size = static_cast<size_t>(file_stat.st_size);
    void* mapped = mmap(nullptr, image_size, PROT_READ, MAP_PRIVATE, descriptor, 0);
    close(descriptor);
    if (mapped == MAP_FAILED) {
        if (status_out) *status_out = VJ_STARTUP_IMAGE_IO_ERROR;
        return nullptr;
    }
    startup_image_trace_phase("startup.image.prepared.mmap", phase_started);
    phase_started = StartupClock::now();
    const uint8_t* image = static_cast<const uint8_t*>(mapped);
#else
    std::vector<uint8_t> image_storage;
    if (!read_file(image_path, &image_storage)) {
        if (status_out) *status_out = VJ_STARTUP_IMAGE_IO_ERROR;
        return nullptr;
    }
    const size_t image_size = image_storage.size();
    const uint8_t* image = image_storage.data();
    void* mapped = nullptr;
#endif

    auto reject = [&](VjStartupImageStatus status) -> BCModule* {
#if defined(__unix__) || defined(__APPLE__)
        munmap(mapped, image_size);
#endif
        if (status_out) *status_out = status;
        return nullptr;
    };

    const uint16_t version = image_size >= 6 ? get16(image + 4) : 0;
    if (image_size < kPreparedHeaderSize || get32(image) != VJ_STARTUP_IMAGE_MAGIC ||
        (version != kPreparedLegacyVersion && version != kPreparedVersion) ||
        get16(image + 6) != kPreparedHeaderSize ||
        get32(image + 8) != kRuntimeAbi || get32(image + 40) != kPreparedFlags) {
        return reject(VJ_STARTUP_IMAGE_UNSUPPORTED_VERSION);
    }
    const uint32_t target_crc = crc32(reinterpret_cast<const uint8_t*>(target_identity()),
                                       std::strlen(target_identity()));
    if (get32(image + 44) != target_crc) {
        return reject(VJ_STARTUP_IMAGE_UNSUPPORTED_TARGET);
    }
    startup_image_trace_phase("startup.image.prepared.header", phase_started);
    phase_started = StartupClock::now();
    const uint64_t bytecode_size = get64(image + 12);
    const uint64_t state_size = get64(image + 20);
    if (image_size < kPreparedHeaderSize ||
        bytecode_size > image_size - kPreparedHeaderSize ||
        state_size > image_size - kPreparedHeaderSize - bytecode_size ||
        !image_body_fits_budget(kPreparedHeaderSize, static_cast<size_t>(bytecode_size)) ||
        state_size > VJ_STARTUP_IMAGE_MAX_SIZE - kPreparedHeaderSize - bytecode_size ||
        state_size != image_size - kPreparedHeaderSize - bytecode_size) {
        return reject(VJ_STARTUP_IMAGE_SIZE_MISMATCH);
    }
    std::array<uint8_t, kPreparedHeaderSize> header_copy{};
    std::memcpy(header_copy.data(), image, kPreparedHeaderSize);
    const uint32_t expected_header_crc = get32(header_copy.data() + 36);
    put32(header_copy.data() + 36, 0);
    const uint8_t* payload = image + kPreparedHeaderSize;
    const size_t payload_size = static_cast<size_t>(bytecode_size + state_size);
    const bool payload_valid = !verify_payload ||
        (version == kPreparedVersion
             ? crc32(payload, payload_size) == get32(image + 28)
             : crc32(payload, static_cast<size_t>(bytecode_size)) == get32(image + 28) &&
               crc32(payload + bytecode_size, static_cast<size_t>(state_size)) ==
                   get32(image + 32));
    if (crc32(header_copy.data(), header_copy.size()) != expected_header_crc ||
        !payload_valid) {
        return reject(VJ_STARTUP_IMAGE_CHECKSUM_MISMATCH);
    }
    startup_image_trace_phase(
        verify_payload ? "startup.image.prepared.checksum"
                       : "startup.image.prepared.trusted-no-payload-scan",
        phase_started);
    phase_started = StartupClock::now();
    BCModule* module = bc_deserialize_with_backing_verified(
        image + kPreparedHeaderSize, static_cast<size_t>(bytecode_size), mapped,
        mapped ? image_size : 0);
    if (!module) {
        if (status_out) *status_out = VJ_STARTUP_IMAGE_BYTECODE_INVALID;
        return nullptr;
    }
    module->backing_mapping_file_backed = mapped != nullptr;
    if (!bc_enable_mapped_lazy_bodies(module)) {
        bc_module_destroy(module);
        if (status_out) *status_out = VJ_STARTUP_IMAGE_BYTECODE_INVALID;
        return nullptr;
    }
    startup_image_trace_phase("startup.image.prepared.deserialize", phase_started);
    phase_started = StartupClock::now();
    if (state_size != 0) {
        *state_bytes_out = static_cast<uint8_t*>(vj_heap_alloc(static_cast<size_t>(state_size)));
        if (!*state_bytes_out) {
            bc_module_destroy(module);
            if (status_out) *status_out = VJ_STARTUP_IMAGE_IO_ERROR;
            return nullptr;
        }
        std::memcpy(*state_bytes_out, image + kPreparedHeaderSize + bytecode_size,
                    static_cast<size_t>(state_size));
    }
    startup_image_trace_phase("startup.image.prepared.state-copy", phase_started);
    *state_size_out = static_cast<size_t>(state_size);
    return module;
}

VJ_API BCModule* vj_startup_image_read_prepared(const char* image_path,
                                                uint8_t** state_bytes_out,
                                                size_t* state_size_out,
                                                VjStartupImageStatus* status_out) {
    return read_prepared_image_impl(image_path, state_bytes_out, state_size_out,
                                    status_out, true);
}

VJ_API BCModule* vj_startup_image_read_prepared_trusted(
    const char* image_path, uint8_t** state_bytes_out, size_t* state_size_out,
    VjStartupImageStatus* status_out) {
    return read_prepared_image_impl(image_path, state_bytes_out, state_size_out,
                                    status_out, false);
}

VJ_API void vj_startup_image_free_state(uint8_t* state_bytes) {
    vj_heap_free(state_bytes);
}

bool vj_startup_image_has_magic(const char* image_path) {
    std::vector<uint8_t> image;
    if (!image_path || !read_file(image_path, &image) || image.size() < 4) return false;
    return get32(image.data()) == VJ_STARTUP_IMAGE_MAGIC;
}
