/** C ABI facade for the C++20 LLD linker implementation. */

#include "vj/linker_lld.hpp"
#include "vj/linker_lld_impl.hpp"

#define LLD(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
LLD(void, lld_config_init, (LLDConfig* c, LLDType t), (c, t))
LLD(LLDType, lld_detect_type, (const char* t), (t))
LLD(char*, lld_find_executable, (LLDType t), (t))
LLD(bool, lld_link, (NativeLinker* l, const LLDConfig* c, char** e), (l, c, e))
LLD(bool, lld_parse_errors, (const char* s, LLDError** e, size_t* n), (s, e, n))
LLD(void, lld_free_errors, (LLDError* e, size_t n), (e, n))
LLD(const char*, lld_type_name, (LLDType t), (t))
LLD(bool, lld_is_available, (LLDType t), (t))
#undef LLD
