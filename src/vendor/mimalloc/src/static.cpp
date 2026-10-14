// Keep mimalloc's upstream static amalgamation in a C++ translation unit.
// The upstream CMake build applies the same language override to static.c;
// Zig selects the language from the source suffix, so this wrapper preserves
// that integration contract without changing the vendored implementation.
#include "static.c"
