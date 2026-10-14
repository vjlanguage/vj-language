#pragma once

#include "vj/linker_lld.hpp"

namespace vj::codegen {

void lld_config_init_impl(LLDConfig* config, LLDType type);
LLDType lld_detect_type_impl(const char* target_triple);
char* lld_find_executable_impl(LLDType type);
bool lld_link_impl(NativeLinker* linker, const LLDConfig* config, char** error);
bool lld_parse_errors_impl(const char* stderr_output, LLDError** errors, size_t* error_count);
void lld_free_errors_impl(LLDError* errors, size_t count);
const char* lld_type_name_impl(LLDType type);
bool lld_is_available_impl(LLDType type);

} // namespace vj::codegen
