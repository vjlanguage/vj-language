#include "package_manifest.hpp"

#include "../utils/vj_alloc.hpp"

#include <cstdio>
#include <cstring>

namespace {

void skip_space(const char* source, size_t length, size_t& position) {
    while (position < length && (source[position] == ' ' || source[position] == '\t' ||
                                 source[position] == '\r' || source[position] == '\n')) {
        position++;
    }
}

bool parse_string(const char* source, size_t length, size_t& position,
                  char* output, size_t output_size) {
    if (position >= length || source[position] != '"' || output_size == 0) return false;
    position++;
    size_t written = 0;
    while (position < length) {
        const char ch = source[position++];
        if (ch == '"') {
            if (written >= output_size) return false;
            output[written] = '\0';
            return true;
        }
        if (ch == '\\') {
            if (position >= length) return false;
            const char escaped = source[position++];
            switch (escaped) {
                case '"': output[written++] = '"'; break;
                case '\\': output[written++] = '\\'; break;
                case '/': output[written++] = '/'; break;
                case 'b': output[written++] = '\b'; break;
                case 'f': output[written++] = '\f'; break;
                case 'n': output[written++] = '\n'; break;
                case 'r': output[written++] = '\r'; break;
                case 't': output[written++] = '\t'; break;
                default: return false;
            }
        } else {
            output[written++] = ch;
        }
        if (written >= output_size) return false;
    }
    return false;
}

bool skip_string(const char* source, size_t length, size_t& position) {
    if (position >= length || source[position] != '"') return false;
    position++;
    while (position < length) {
        const char ch = source[position++];
        if (ch == '\\') {
            if (position >= length) return false;
            position++;
        } else if (ch == '"') {
            return true;
        }
    }
    return false;
}

bool read_manifest_field(const char* source, size_t length, const char* wanted,
                         char* output, size_t output_size) {
    if (!source || !wanted || !output || output_size == 0) return false;
    const size_t wanted_length = strlen(wanted);
    size_t position = 0;
    size_t object_depth = 0;
    while (position < length) {
        if (source[position] == '{') {
            object_depth++;
            position++;
            continue;
        }

        if (source[position] == '}') {
            if (object_depth > 0) object_depth--;
            position++;
            continue;
        }

        if (source[position] != '"') {
            position++;
            continue;
        }

        const size_t key_position = position;
        if (object_depth == 1 && key_position + wanted_length + 2 < length &&
            strncmp(source + key_position + 1, wanted, wanted_length) == 0 &&
            source[key_position + wanted_length + 1] == '"') {
            size_t value_position = key_position + wanted_length + 2;
            skip_space(source, length, value_position);
            if (value_position < length && source[value_position] == ':') {
                value_position++;
                skip_space(source, length, value_position);
                if (value_position < length && source[value_position] == '"') {
                    return parse_string(source, length, value_position, output, output_size);
                }
                position = value_position;
                continue;
            }
        }

        if (!skip_string(source, length, position)) return false;
    }
    return false;
}

} // namespace

bool vj_package_manifest_read_string(const char* manifest_path,
                                     const char* field_name,
                                     char* out_value,
                                     size_t out_value_size) {
    if (!manifest_path || !field_name || !out_value || out_value_size == 0) return false;

    FILE* file = std::fopen(manifest_path, "rb");
    if (!file) return false;
    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    if (size <= 0) {
        std::fclose(file);
        return false;
    }

    char* content = static_cast<char*>(vj_heap_alloc(static_cast<size_t>(size) + 1));
    if (!content) {
        std::fclose(file);
        return false;
    }
    const size_t read = std::fread(content, 1, static_cast<size_t>(size), file);
    std::fclose(file);
    content[read] = '\0';

    const bool found = read_manifest_field(content, read, field_name, out_value, out_value_size);
    vj_heap_free(content);
    return found;
}

bool vj_package_manifest_read_entry(const char* manifest_path,
                                    char* out_entry,
                                    size_t out_entry_size) {
    return vj_package_manifest_read_string(manifest_path, "vjMain", out_entry, out_entry_size) ||
           vj_package_manifest_read_string(manifest_path, "main", out_entry, out_entry_size);
}
