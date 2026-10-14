#include "vj/ast_visualizer.hpp"
#include "vj/parser/ast_visualizer_impl.hpp"

char* ast_visualize_to_string(const ASTProgram* program,
                              const ASTVisOptions* options) {
    return vj::parser::ast_visualize_to_string_impl(program, options);
}
