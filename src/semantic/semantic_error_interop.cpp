#include "vj/semantic_error.hpp"
#include "vj/semantic_error_impl.hpp"

bool semantic_error_collector_init(SemanticErrorCollector* c, Arena* a) { return vj::semantic::error_collector_init(c, a); }
void semantic_error_collector_destroy(SemanticErrorCollector* c) { vj::semantic::error_collector_destroy(c); }
void semantic_error_collector_reset(SemanticErrorCollector* c) { vj::semantic::error_collector_reset(c); }
void semantic_error_set_source(SemanticErrorCollector* c, const char* f, const char* s) { vj::semantic::error_set_source(c, f, s); }
void semantic_error_set_limits(SemanticErrorCollector* c, size_t e, size_t w) { vj::semantic::error_set_limits(c, e, w); }
void semantic_error_set_recovery(SemanticErrorCollector* c, RecoveryMode m) { vj::semantic::error_set_recovery(c, m); }
SemanticError* semantic_error_add(SemanticErrorCollector* c, SemanticSeverity s, SemanticErrorCode code, Location l, const char* m) { return vj::semantic::error_add(c, s, code, l, m); }
SemanticError* semantic_error_add_type(SemanticErrorCollector* c, SemanticErrorCode code, Location l, const char* m, const Type* e, const Type* a) { return vj::semantic::error_add_type(c, code, l, m, e, a); }
SemanticError* semantic_error_add_name(SemanticErrorCollector* c, SemanticErrorCode code, Location l, const char* m, const char* n, size_t z) { return vj::semantic::error_add_name(c, code, l, m, n, z); }
void semantic_error_add_related(SemanticError* e, Location l, const char* m) { vj::semantic::error_add_related(e, l, m); }
void semantic_error_add_fix(SemanticError* e, FixSuggestionType t, const char* d, Location s, Location n, const char* r) { vj::semantic::error_add_fix(e, t, d, s, n, r); }
bool semantic_error_should_continue(const SemanticErrorCollector* c) { return vj::semantic::error_should_continue(c); }
bool semantic_error_has_errors(const SemanticErrorCollector* c) { return vj::semantic::error_has_errors(c); }
bool semantic_error_has_warnings(const SemanticErrorCollector* c) { return vj::semantic::error_has_warnings(c); }
size_t semantic_error_count(const SemanticErrorCollector* c) { return vj::semantic::error_count(c); }
const SemanticError* semantic_error_get(const SemanticErrorCollector* c, size_t i) { return vj::semantic::error_get(c, i); }
void semantic_error_print_all(const SemanticErrorCollector* c) { vj::semantic::error_print_all(c); }
void semantic_error_print(const SemanticError* e, const char* f, const char* s) { vj::semantic::error_print(e, f, s); }
size_t semantic_error_format(const SemanticError* e, char* b, size_t z, const char* f, const char* s) { return vj::semantic::error_format(e, b, z, f, s); }
const char* semantic_severity_name(SemanticSeverity s) { return vj::semantic::severity_name(s); }
const char* semantic_error_code_name(SemanticErrorCode c) { return vj::semantic::error_code_name(c); }
const char* semantic_category_name(SemanticErrorCategory c) { return vj::semantic::category_name(c); }
const char* semantic_fix_type_name(FixSuggestionType t) { return vj::semantic::fix_type_name(t); }
void semantic_suggest_similar_name(SemanticErrorCollector* c, SemanticError* e, const char* n, size_t z, const char** names, size_t count) { vj::semantic::suggest_similar_name(c, e, n, z, names, count); }
void semantic_suggest_type_fix(SemanticErrorCollector* c, SemanticError* e, const Type* x, const Type* a, Location l) { vj::semantic::suggest_type_fix(c, e, x, a, l); }
void semantic_suggest_add_return(SemanticErrorCollector* c, SemanticError* e, const Type* t, Location l) { vj::semantic::suggest_add_return(c, e, t, l); }
