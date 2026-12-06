#include "vj/entity_decoding.hpp"

#include <brotli/decode.h>
#include <zlib.h>
#include <zstd.h>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>

namespace vj::engine::cpp {
namespace {

constexpr std::int64_t malformed = 400;
constexpr std::int64_t tooLarge = 413;
constexpr std::int64_t unsupported = 415;

using Chunk = std::array<std::uint8_t, 16384>;

// Leave one byte of output space beyond the remaining limit to distinguish
// an exact-length stream from an oversized one, even at a zero-byte limit.
std::size_t outputCapacity(const Chunk& chunk, std::size_t written, std::uint64_t limit) {
    const auto remaining = limit - written;
    return remaining < chunk.size() ? static_cast<std::size_t>(remaining + 1) : chunk.size();
}

InflatedBytes zlibInflate(std::span<const std::uint8_t> input, bool gzip, std::uint64_t limit) {
    z_stream stream{};
    if (inflateInit2(&stream, gzip ? MAX_WBITS + 16 : MAX_WBITS) != Z_OK)
        return {malformed, {}};
    struct Close {
        z_stream& stream;
        ~Close() { inflateEnd(&stream); }
    } close{stream};
    Chunk chunk;
    std::vector<std::uint8_t> output;
    for (;;) {
        if (stream.avail_in == 0 && !input.empty()) {
            const auto count = std::min<std::size_t>(input.size(), std::numeric_limits<uInt>::max());
            stream.next_in = const_cast<Bytef*>(input.data());
            stream.avail_in = static_cast<uInt>(count);
            input = input.subspan(count);
        }
        const auto capacity = outputCapacity(chunk, output.size(), limit);
        stream.next_out = chunk.data();
        stream.avail_out = static_cast<uInt>(capacity);
        const auto code = ::inflate(&stream, Z_NO_FLUSH);
        const auto written = capacity - stream.avail_out;
        if (written > limit - output.size()) return {tooLarge, {}};
        output.insert(output.end(), chunk.begin(), chunk.begin() + written);
        if (code == Z_STREAM_END) {
            if (!gzip || (stream.avail_in == 0 && input.empty()))
                return {0, std::move(output)};
            const auto next = stream.avail_in != 0 ? *stream.next_in : input.front();
            // Gunzip consumes concatenated members and stops at zero padding.
            if (next == 0) return {0, std::move(output)};
            if (inflateReset(&stream) != Z_OK) return {malformed, {}};
            continue;
        }
        if (code != Z_OK) return {malformed, {}};
    }
}

InflatedBytes brotliInflate(std::span<const std::uint8_t> input, std::uint64_t limit) {
    const std::unique_ptr<BrotliDecoderState, decltype(&BrotliDecoderDestroyInstance)> state(
        BrotliDecoderCreateInstance(nullptr, nullptr, nullptr), BrotliDecoderDestroyInstance);
    if (!state) return {malformed, {}};
    Chunk chunk;
    std::vector<std::uint8_t> output;
    auto available = input.size();
    const auto* next = input.data();
    for (;;) {
        const auto capacity = outputCapacity(chunk, output.size(), limit);
        auto space = capacity;
        auto* dest = chunk.data();
        const auto code = BrotliDecoderDecompressStream(state.get(), &available, &next, &space, &dest, nullptr);
        const auto written = capacity - space;
        if (written > limit - output.size()) return {tooLarge, {}};
        output.insert(output.end(), chunk.begin(), chunk.begin() + written);
        if (code == BROTLI_DECODER_RESULT_SUCCESS) return {0, std::move(output)};
        if (code != BROTLI_DECODER_RESULT_NEEDS_MORE_OUTPUT) return {malformed, {}};
    }
}

InflatedBytes zstdInflate(std::span<const std::uint8_t> input, std::uint64_t limit) {
    if (input.empty()) return {malformed, {}};
    const std::unique_ptr<ZSTD_DStream, decltype(&ZSTD_freeDStream)> stream(
        ZSTD_createDStream(), ZSTD_freeDStream);
    if (!stream || ZSTD_isError(ZSTD_initDStream(stream.get()))) return {malformed, {}};

    Chunk chunk;
    std::vector<std::uint8_t> output;
    ZSTD_inBuffer source{input.data(), input.size(), 0};
    for (;;) {
        const auto capacity = outputCapacity(chunk, output.size(), limit);
        ZSTD_outBuffer destination{chunk.data(), capacity, 0};
        const auto previous = source.pos;
        const auto remaining = ZSTD_decompressStream(stream.get(), &destination, &source);
        if (ZSTD_isError(remaining)) return {malformed, {}};
        if (destination.pos > limit - output.size()) return {tooLarge, {}};
        output.insert(output.end(), chunk.begin(), chunk.begin() + destination.pos);
        if (remaining == 0 && source.pos == source.size) return {0, std::move(output)};
        if (source.pos == source.size && destination.pos == 0)
            return {malformed, {}};
        if (source.pos == previous && destination.pos == 0)
            return {malformed, {}};
    }
}

} // namespace

InflatedBytes inflateEntity(std::span<const std::uint8_t> input,
    std::string_view encoding, std::int64_t limitBytes) {
    if (limitBytes < 0) return {tooLarge, {}};
    const auto limit = static_cast<std::uint64_t>(limitBytes);
    if (encoding == "identity") {
        if (input.size() > limit) return {tooLarge, {}};
        return {0, {input.begin(), input.end()}};
    }
    if (encoding == "br") return brotliInflate(input, limit);
    if (encoding == "zstd") return zstdInflate(input, limit);
    if (encoding == "gzip" || encoding == "deflate")
        return zlibInflate(input, encoding == "gzip", limit);
    return {unsupported, {}};
}

} // namespace vj::engine::cpp
