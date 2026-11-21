#pragma once

#ifdef __APPLE__

#include <mach-o/loader.h>

#include <cstdint>
#include <cstring>
#include <fstream>
#include <optional>
#include <span>
#include <vector>

namespace vj::standalone {

struct MachOLayout {
    symtab_command symbols{};
    linkedit_data_command signature{};
    segment_command_64 linkedit{};
    std::size_t symbols_offset = 0;
    std::size_t signature_offset = 0;
    std::size_t linkedit_offset = 0;
};

template<class Command>
Command macho_command(std::span<const std::uint8_t> bytes, std::size_t offset) {
    Command value{};
    std::memcpy(&value, bytes.data() + offset, sizeof(value));
    return value;
}

inline std::optional<MachOLayout> macho_layout(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < sizeof(mach_header_64)) return std::nullopt;
    const auto header = macho_command<mach_header_64>(bytes, 0);
    if (header.magic != MH_MAGIC_64 || header.filetype != MH_EXECUTE ||
        header.sizeofcmds > bytes.size() - sizeof(header)) return std::nullopt;
    bytes = bytes.first(sizeof(header) + header.sizeofcmds);
    MachOLayout layout;
    auto offset = sizeof(header);
    for (std::uint32_t i = 0; i < header.ncmds; ++i) {
        if (bytes.size() - offset < sizeof(load_command)) return std::nullopt;
        const auto cmd = macho_command<load_command>(bytes, offset);
        if (cmd.cmdsize < sizeof(cmd) || cmd.cmdsize > bytes.size() - offset) return std::nullopt;
        if (cmd.cmd == LC_SYMTAB && cmd.cmdsize == sizeof(symtab_command)) {
            layout.symbols = macho_command<symtab_command>(bytes, offset);
            layout.symbols_offset = offset;
        } else if (cmd.cmd == LC_CODE_SIGNATURE && cmd.cmdsize == sizeof(linkedit_data_command)) {
            layout.signature = macho_command<linkedit_data_command>(bytes, offset);
            layout.signature_offset = offset;
        } else if (cmd.cmd == LC_SEGMENT_64 && cmd.cmdsize >= sizeof(segment_command_64)) {
            const auto segment = macho_command<segment_command_64>(bytes, offset);
            if (std::strncmp(segment.segname, SEG_LINKEDIT, sizeof(segment.segname)) == 0) {
                layout.linkedit = segment;
                layout.linkedit_offset = offset;
            }
        }
        offset += cmd.cmdsize;
    }
    if (!layout.symbols_offset || !layout.linkedit_offset)
        return std::nullopt;
    return layout;
}

inline std::optional<MachOLayout> read_macho_layout(std::ifstream& stream, std::streamoff size) {
    mach_header_64 header{};
    stream.seekg(0);
    if (!stream.read(reinterpret_cast<char*>(&header), sizeof(header)) ||
        header.magic != MH_MAGIC_64 || header.sizeofcmds > 4 * 1024 * 1024 ||
        size < static_cast<std::streamoff>(sizeof(header) + header.sizeofcmds)) return std::nullopt;
    std::vector<std::uint8_t> commands(sizeof(header) + header.sizeofcmds);
    std::memcpy(commands.data(), &header, sizeof(header));
    if (!stream.read(reinterpret_cast<char*>(commands.data() + sizeof(header)), header.sizeofcmds))
        return std::nullopt;
    return macho_layout(commands);
}

} // namespace vj::standalone

#endif
