#ifndef VJ_TYPE_INFER_IMPL_HPP
#define VJ_TYPE_INFER_IMPL_HPP

#include "vj/type_infer.hpp"

namespace vj::semantic {

bool type_infer_init(TypeInferContext*, TypeContext*, Arena*);
void type_infer_destroy(TypeInferContext*); void type_infer_reset(TypeInferContext*);
Type* type_infer_fresh_var(TypeInferContext*); Type* type_infer_named_var(TypeInferContext*, const char*);
void type_infer_constrain_equal(TypeInferContext*, Type*, Type*, Location);
void type_infer_constrain_compatible(TypeInferContext*, Type*, Type*, Location);
void type_infer_constrain_arithmetic(TypeInferContext*, Type*, Location);
void type_infer_constrain_callable(TypeInferContext*, Type*, Location);
void type_infer_constrain_indexable(TypeInferContext*, Type*, Location);
void type_infer_constrain_field(TypeInferContext*, Type*, const char*, size_t, Type*, Location);
void type_infer_constrain_element_of(TypeInferContext*, Type*, Type*, Location);
void type_infer_constrain_return_of(TypeInferContext*, Type*, Type*, Location);
bool type_infer_solve(TypeInferContext*); bool type_infer_unify(TypeInferContext*, Type*, Type*, Location);
bool type_infer_occurs_check(TypeInferContext*, const Type*, const Type*);
bool type_infer_bind(TypeInferContext*, uint32_t, Type*); Type* type_infer_lookup(TypeInferContext*, uint32_t);
Type* type_infer_apply(TypeInferContext*, Type*); void type_infer_compose(TypeInferContext*, const Substitution*);
Type* type_infer_expr(TypeInferContext*, const ASTExpr*); bool type_infer_stmt(TypeInferContext*, const ASTStmt*);
bool type_infer_program(TypeInferContext*, const ASTProgram*);
Type* type_infer_var_decl(TypeInferContext*, const ASTStmt*); Type* type_infer_func_decl(TypeInferContext*, const ASTStmt*);
Type* type_infer_binary(TypeInferContext*, const ASTExpr*); Type* type_infer_call(TypeInferContext*, const ASTExpr*);
Type* type_infer_index(TypeInferContext*, const ASTExpr*); Type* type_infer_member(TypeInferContext*, const ASTExpr*);
Type* type_infer_ternary(TypeInferContext*, const ASTExpr*);
bool type_infer_has_errors(const TypeInferContext*); size_t type_infer_error_count(const TypeInferContext*);
const InferError* type_infer_get_error(const TypeInferContext*, size_t);
void type_infer_add_error(TypeInferContext*, InferErrorCode, const char*, Location, const Type*, const Type*);
const char* type_infer_error_message(InferErrorCode);
void type_infer_print_constraints(const TypeInferContext*); void type_infer_print_substitution(const TypeInferContext*);
void type_infer_print_errors(const TypeInferContext*); const char* constraint_kind_name(ConstraintKind);
Type* type_infer_instantiate(TypeInferContext*, const Type*); Type* type_infer_generalize(TypeInferContext*, Type*);

} // namespace vj::semantic

#endif
