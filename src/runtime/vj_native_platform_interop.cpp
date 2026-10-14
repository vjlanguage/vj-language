#include "vj/platform.hpp"

#if defined(_WIN32)
/* MSVC / lld-link floating-point sentinel for standalone VJ executables. */
extern "C" int _fltused = 0x9875;
#endif
