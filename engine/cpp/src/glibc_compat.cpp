// Linux ABI boundary for direct-owner builds.
//
// Ubuntu hosts with newer glibc headers may lower strtol to
// __isoc23_strtol even when the product targets an older glibc.  The
// direct owner only needs decimal kernel-version parsing from AsmJit; keep
// this fallback self-contained so it does not recurse through libc's strtol.
#if defined(__linux__)
extern "C" __attribute__((weak)) long __isoc23_strtol(
    const char* value,
    char** end,
    int base) noexcept {
    if (end != nullptr) {
        *end = const_cast<char*>(value);
    }
    if (value == nullptr || base != 10) {
        return 0;
    }

    const char* cursor = value;
    bool negative = false;
    if (*cursor == '+' || *cursor == '-') {
        negative = *cursor == '-';
        ++cursor;
    }
    long result = 0;
    while (*cursor >= '0' && *cursor <= '9') {
        result = result * 10 + static_cast<long>(*cursor - '0');
        ++cursor;
    }
    if (end != nullptr) {
        *end = const_cast<char*>(cursor);
    }
    return negative ? -result : result;
}
#endif
