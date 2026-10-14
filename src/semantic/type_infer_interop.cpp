#include "vj/type_infer.hpp"
#include "vj/type_infer_impl.hpp"

#define B(n,a,c) bool n a { return vj::semantic::n c; }
#define V(n,a,c) void n a { vj::semantic::n c; }
#define T(n,a,c) Type* n a { return vj::semantic::n c; }
#define S(n,a,c) size_t n a { return vj::semantic::n c; }
#define C(n,a,c) const char* n a { return vj::semantic::n c; }

B(type_infer_init,(TypeInferContext* x,TypeContext* t,Arena* a),(x,t,a))
V(type_infer_destroy,(TypeInferContext* x),(x)) V(type_infer_reset,(TypeInferContext* x),(x))
T(type_infer_fresh_var,(TypeInferContext* x),(x)) T(type_infer_named_var,(TypeInferContext* x,const char* n),(x,n))
V(type_infer_constrain_equal,(TypeInferContext* x,Type* l,Type* r,Location p),(x,l,r,p))
V(type_infer_constrain_compatible,(TypeInferContext* x,Type* s,Type* t,Location p),(x,s,t,p))
V(type_infer_constrain_arithmetic,(TypeInferContext* x,Type* t,Location p),(x,t,p))
V(type_infer_constrain_callable,(TypeInferContext* x,Type* t,Location p),(x,t,p))
V(type_infer_constrain_indexable,(TypeInferContext* x,Type* t,Location p),(x,t,p))
V(type_infer_constrain_field,(TypeInferContext* x,Type* s,const char* n,size_t l,Type* t,Location p),(x,s,n,l,t,p))
V(type_infer_constrain_element_of,(TypeInferContext* x,Type* e,Type* a,Location p),(x,e,a,p))
V(type_infer_constrain_return_of,(TypeInferContext* x,Type* r,Type* f,Location p),(x,r,f,p))
B(type_infer_solve,(TypeInferContext* x),(x)) B(type_infer_unify,(TypeInferContext* x,Type* a,Type* b,Location p),(x,a,b,p))
B(type_infer_occurs_check,(TypeInferContext* x,const Type* v,const Type* t),(x,v,t))
B(type_infer_bind,(TypeInferContext* x,uint32_t i,Type* t),(x,i,t)) T(type_infer_lookup,(TypeInferContext* x,uint32_t i),(x,i))
T(type_infer_apply,(TypeInferContext* x,Type* t),(x,t)) V(type_infer_compose,(TypeInferContext* x,const Substitution* s),(x,s))
T(type_infer_expr,(TypeInferContext* x,const ASTExpr* e),(x,e)) B(type_infer_stmt,(TypeInferContext* x,const ASTStmt* s),(x,s))
B(type_infer_program,(TypeInferContext* x,const ASTProgram* p),(x,p)) T(type_infer_var_decl,(TypeInferContext* x,const ASTStmt* d),(x,d))
T(type_infer_func_decl,(TypeInferContext* x,const ASTStmt* f),(x,f)) T(type_infer_binary,(TypeInferContext* x,const ASTExpr* e),(x,e))
T(type_infer_call,(TypeInferContext* x,const ASTExpr* e),(x,e)) T(type_infer_index,(TypeInferContext* x,const ASTExpr* e),(x,e))
T(type_infer_member,(TypeInferContext* x,const ASTExpr* e),(x,e)) T(type_infer_ternary,(TypeInferContext* x,const ASTExpr* e),(x,e))
B(type_infer_has_errors,(const TypeInferContext* x),(x)) S(type_infer_error_count,(const TypeInferContext* x),(x))
const InferError* type_infer_get_error(const TypeInferContext* x,size_t i) { return vj::semantic::type_infer_get_error(x,i); }
V(type_infer_add_error,(TypeInferContext* x,InferErrorCode c,const char* m,Location p,const Type* e,const Type* a),(x,c,m,p,e,a))
C(type_infer_error_message,(InferErrorCode c),(c)) V(type_infer_print_constraints,(const TypeInferContext* x),(x))
V(type_infer_print_substitution,(const TypeInferContext* x),(x)) V(type_infer_print_errors,(const TypeInferContext* x),(x))
C(constraint_kind_name,(ConstraintKind k),(k)) T(type_infer_instantiate,(TypeInferContext* x,const Type* t),(x,t))
T(type_infer_generalize,(TypeInferContext* x,Type* t),(x,t))

#undef B
#undef V
#undef T
#undef S
#undef C
