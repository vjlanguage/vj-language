#pragma once

#include "vj/semantic_error.hpp"

namespace vj::semantic {

bool error_collector_init(SemanticErrorCollector* collector, Arena* arena);
void error_collector_destroy(SemanticErrorCollector* collector);
void error_collector_reset(SemanticErrorCollector* collector);
void error_set_source(SemanticErrorCollector* collector, const char* file, const char* source);
void error_set_limits(SemanticErrorCollector* collector, size_t max_errors, size_t max_warnings);
void error_set_recovery(SemanticErrorCollector* collector, RecoveryMode mode);
SemanticError* error_add(SemanticErrorCollector* collector, SemanticSeverity severity,
                         SemanticErrorCode code, Location location, const char* message);
SemanticError* error_add_type(SemanticErrorCollector* collector, SemanticErrorCode code,
                              Location location, const char* message, const Type* expected,
                              const Type* actual);
SemanticError* error_add_name(SemanticErrorCollector* collector, SemanticErrorCode code,
                              Location location, const char* message, const char* name,
                              size_t name_len);
void error_add_related(SemanticError* error, Location location, const char* message);
void error_add_fix(SemanticError* error, FixSuggestionType type, const char* description,
                   Location start, Location end, const char* replacement);
bool error_should_continue(const SemanticErrorCollector* collector);
bool error_has_errors(const SemanticErrorCollector* collector);
bool error_has_warnings(const SemanticErrorCollector* collector);
size_t error_count(const SemanticErrorCollector* collector);
const SemanticError* error_get(const SemanticErrorCollector* collector, size_t index);
void error_print_all(const SemanticErrorCollector* collector);
void error_print(const SemanticError* error, const char* file, const char* source);
size_t error_format(const SemanticError* error, char* buffer, size_t size,
                    const char* file, const char* source);
const char* severity_name(SemanticSeverity severity);
const char* error_code_name(SemanticErrorCode code);
const char* category_name(SemanticErrorCategory category);
const char* fix_type_name(FixSuggestionType type);
void suggest_similar_name(SemanticErrorCollector* collector, SemanticError* error,
                          const char* name, size_t name_len, const char** similar_names,
                          size_t similar_count);
void suggest_type_fix(SemanticErrorCollector* collector, SemanticError* error,
                      const Type* expected, const Type* actual, Location location);
void suggest_add_return(SemanticErrorCollector* collector, SemanticError* error,
                        const Type* return_type, Location func_end);

}  // namespace vj::semantic
