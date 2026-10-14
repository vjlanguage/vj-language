#ifndef VJ_REGEX_ENGINE_ALIAS_HPP
#define VJ_REGEX_ENGINE_ALIAS_HPP

#ifdef VJ_NATIVE_REGEX_ABI
#define vj_regex_free vj_regex_engine_free
#define vj_regex_test vj_regex_engine_test
#define vj_regex_match vj_regex_engine_match
#define vj_regex_find_all vj_regex_engine_find_all
#define vj_regex_replace vj_regex_engine_replace
#define vj_regex_replace_all vj_regex_engine_replace_all
#define vj_regex_split vj_regex_engine_split
#endif

#endif /* VJ_REGEX_ENGINE_ALIAS_HPP */
