#pragma once
#include <cstdint>
#include <span>
namespace vj::checked_artifact_format {
inline constexpr std::uint32_t magic = 0x50434a56U;
// Version 24 binds complete-unit path relocations and initialization graphs (VCU5/VJLK10).
inline constexpr std::uint32_t version = 24U;

// Exact-byte pairing retained from semantic-pack admission. This is the
// existing pack checksum domain, not a substitute for artifact SHA-256 and
// producer validation. Verify it against the acquired bytes, never a reread.
struct FileFingerprint final {
    std::uint64_t hash = 0;
    std::uint64_t size = 0;
    static FileFingerprint capture(std::span<const std::uint8_t> bytes) noexcept {
        std::uint64_t value = 1469598103934665603ULL;
        for (const auto byte : bytes) { value ^= byte; value *= 1099511628211ULL; }
        return {value, static_cast<std::uint64_t>(bytes.size())};
    }
    friend bool operator==(const FileFingerprint&, const FileFingerprint&) = default;
};
}
