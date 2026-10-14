#pragma once

#include "vj/ast_visualizer.hpp"

namespace vj::parser {

char* ast_visualize_to_string_impl(const ASTProgram* program,
                                   const ASTVisOptions* options);

}  // namespace vj::parser
