/** C ABI facade for the C++20 common-subexpression elimination implementation. */

#include "vj/cse.hpp"
#include "vj/cse_impl.hpp"

#define CSE(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
CSE(CSEConfig, cse_default_config, (void), ())
CSE(CSEConfig, cse_aggressive_config, (void), ())
CSE(AvailableExpressions*, avail_expr_create, (size_t n), (n))
CSE(void, avail_expr_destroy, (AvailableExpressions* t), (t))
CSE(void, avail_expr_clear, (AvailableExpressions* t), (t))
CSE(uint32_t, avail_expr_hash, (const ExprKey* k), (k))
CSE(bool, avail_expr_key_equal, (const ExprKey* a, const ExprKey* b), (a, b))
CSE(ExprKey, avail_expr_make_key, (IRInstruction* i), (i))
CSE(ExprEntry*, avail_expr_lookup, (AvailableExpressions* t, const ExprKey* k), (t, k))
CSE(bool, avail_expr_insert, (AvailableExpressions* t, const ExprKey* k, IRValue* v, IRInstruction* d), (t, k, v, d))
CSE(void, avail_expr_invalidate, (AvailableExpressions* t, IRValue* v), (t, v))
CSE(bool, cse_is_candidate, (IRInstruction* i), (i))
CSE(bool, cse_is_commutative, (IROpcode o), (o))
CSE(void, cse_normalize_key, (ExprKey* k), (k))
CSE(bool, cse_local_block, (IRBasicBlock* b, const CSEConfig* c, CSEStats* s), (b, c, s))
CSE(bool, cse_local, (IRFunction* f, const CSEConfig* c, CSEStats* s), (f, c, s))
CSE(bool, cse_global, (IRFunction* f, const CSEConfig* c, CSEStats* s), (f, c, s))
CSE(bool, cse_function, (IRFunction* f, const CSEConfig* c, CSEStats* s), (f, c, s))
CSE(bool, cse_module, (IRModule* m, const CSEConfig* c, CSEStats* s), (m, c, s))
CSE(void, cse_print_stats, (const CSEStats* s), (s))
CSE(void, cse_print_available, (const AvailableExpressions* t), (t))
#undef CSE
