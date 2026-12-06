#include "vj/type.hpp"
using enum TypeKind;
#include "vj/type_impl.hpp"

#define B(name,args,call) bool name args { return vj::semantic::name call; }
#define V(name,args,call) void name args { vj::semantic::name call; }
#define T(name,args,call) Type* name args { return vj::semantic::name call; }
#define S(name,args,call) size_t name args { return vj::semantic::name call; }
#define U(name,args,call) uint32_t name args { return vj::semantic::name call; }
#define C(name,args,call) const char* name args { return vj::semantic::name call; }
#define P(name,args,call) TypeParam* name args { return vj::semantic::name call; }
#define Q(name,args,call) TypeSubstitution* name args { return vj::semantic::name call; }

B(type_context_init,(TypeContext* c, Arena* a),(c,a)) V(type_context_destroy,(TypeContext* c),(c))
T(type_void,(TypeContext* c),(c)) T(type_null,(TypeContext* c),(c)) T(type_bool,(TypeContext* c),(c))
T(type_int,(TypeContext* c),(c)) T(type_float,(TypeContext* c),(c)) T(type_string,(TypeContext* c),(c))
T(type_any,(TypeContext* c),(c)) T(type_object,(TypeContext* c),(c)) T(type_never,(TypeContext* c),(c))
T(type_unknown,(TypeContext* c),(c)) T(type_error,(TypeContext* c),(c))
T(type_array,(TypeContext* c, Type* e, int64_t n),(c,e,n))
T(type_function,(TypeContext* c, Type** p, size_t n, Type* r, bool v),(c,p,n,r,v))
V(type_function_set_min_arity,(Type* t, size_t n),(t,n)) S(type_function_min_arity,(const Type* t),(t))
T(type_struct,(TypeContext* c,const char* n,size_t l,TypeField* f,size_t fc),(c,n,l,f,fc))
T(type_struct_generic,(TypeContext* c,const char* n,size_t l,TypeField* f,size_t fc,TypeParam* p,size_t pc),(c,n,l,f,fc,p,pc))
T(type_interface,(TypeContext* c,const char* n,size_t l,TypeInterfaceMethod* m,size_t mc,TypeInterfaceField* f,size_t fc,Type** b,size_t bc,void* d),(c,n,l,m,mc,f,fc,b,bc,static_cast<ASTInterfaceDecl*>(d)))
T(type_interface_generic,(TypeContext* c,const char* n,size_t l,TypeInterfaceMethod* m,size_t mc,TypeInterfaceField* f,size_t fc,Type** b,size_t bc,TypeParam* p,size_t pc,void* d),(c,n,l,m,mc,f,fc,b,bc,p,pc,static_cast<ASTInterfaceDecl*>(d)))
U(type_interface_id,(const Type* t),(t)) T(type_var_new,(TypeContext* c,const char* n),(c,n))
T(type_union,(TypeContext* c,Type** v,size_t n,const char* name,size_t l),(c,v,n,name,l))
T(type_pointer,(TypeContext* c,Type* p,bool m),(c,p,m)) T(type_reference,(TypeContext* c,Type* p,bool m),(c,p,m))
T(type_alias,(TypeContext* c,const char* n,size_t l,Type* a,TypeParam* p,size_t pc),(c,n,l,a,p,pc))
T(type_alias_resolve,(Type* t),(t)) Q(type_substitution_create,(TypeContext* c,const char** n,size_t* l,Type** a,size_t z),(c,n,l,a,z))
T(type_substitution_lookup,(const TypeSubstitution* s,const char* n,size_t z),(s,n,z))
T(type_instantiate,(TypeContext* c,Type* g,Type** a,size_t n),(c,g,a,n))
B(type_instantiation_cache_init,(TypeContext* c),(c)) V(type_instantiation_cache_clear,(TypeContext* c),(c))
V(type_instantiation_cache_stats,(TypeContext* c,size_t* h,size_t* n),(c,h,n)) T(type_substitute,(TypeContext* c,Type* t,const TypeSubstitution* s),(c,t,s))
B(type_is_generic,(const Type* t),(t)) B(type_satisfies_constraint,(TypeContext* c,const Type* t,const Type* x),(c,t,x))
B(type_struct_add_interface,(TypeContext* c,Type* s,Type* i),(c,s,i)) B(type_struct_add_method,(TypeContext* c,Type* s,const char* n,size_t l,Type* f),(c,s,n,l,f)) B(type_struct_implements,(const Type* s,const Type* i),(s,i))
P(type_struct_type_params,(const Type* t),(t)) S(type_struct_type_param_count,(const Type* t),(t))
T(type_nullable,(TypeContext* c,Type* t),(c,t)) T(type_const,(TypeContext* c,Type* t),(c,t))
B(type_is_primitive,(const Type* t),(t)) B(type_is_numeric,(const Type* t),(t)) B(type_is_nullable,(const Type* t),(t))
B(type_is_const,(const Type* t),(t)) B(type_is_function,(const Type* t),(t)) B(type_is_array,(const Type* t),(t))
B(type_is_struct,(const Type* t),(t)) B(type_is_union,(const Type* t),(t)) B(type_is_pointer,(const Type* t),(t))
B(type_is_reference,(const Type* t),(t)) B(type_is_var,(const Type* t),(t)) B(type_is_resolved,(const Type* t),(t))
B(type_is_error,(const Type* t),(t)) B(type_is_unknown,(const Type* t),(t)) B(type_equal,(const Type* a,const Type* b),(a,b))
B(type_compatible,(const Type* a,const Type* b),(a,b)) T(type_common,(TypeContext* c,const Type* a,const Type* b),(c,a,b))
C(type_kind_name,(TypeKind k),(k)) S(type_to_string,(const Type* t,char* b,size_t n),(t,b,n)) V(type_print,(const Type* t),(t))
S(type_size,(const Type* t),(t)) S(type_alignment,(const Type* t),(t)) B(type_var_resolve,(Type* t,Type* r),(t,r))
T(type_resolve,(Type* t),(t)) B(type_has_unresolved_vars,(const Type* t),(t)) T(type_array_element,(const Type* t),(t))
int64_t type_array_size(const Type* t) { return vj::semantic::type_array_size(t); }
T(type_function_return,(const Type* t),(t)) S(type_function_param_count,(const Type* t),(t)) T(type_function_param,(const Type* t,size_t n),(t,n))
B(type_function_is_variadic,(const Type* t),(t)) B(type_function_compatible,(const Type* a,const Type* b),(a,b))
B(type_function_matches_signature,(const Type* f,Type** p,size_t n,Type* r),(f,p,n,r))
T(type_function_generic,(TypeContext* c,TypeParam* p,size_t pc,Type** a,size_t ac,Type* r,bool v),(c,p,pc,a,ac,r,v))
C(type_struct_name,(const Type* t),(t)) S(type_struct_field_count,(const Type* t),(t))
const TypeField* type_struct_field(const Type* t, size_t i) { return vj::semantic::type_struct_field(t, i); }
const TypeField* type_struct_find_field(const Type* t, const char* n, size_t l) { return vj::semantic::type_struct_find_field(t, n, l); }
S(type_union_variant_count,(const Type* t),(t)) T(type_union_variant,(const Type* t,size_t i),(t,i))
B(type_union_has_variant,(const Type* u,const Type* v),(u,v))
T(type_pointer_pointee,(const Type* t),(t)) B(type_pointer_is_nullable,(const Type* t),(t))
B(type_pointer_is_mutable,(const Type* t),(t)) T(type_reference_target,(const Type* t),(t))
B(type_reference_is_mutable,(const Type* t),(t))

#undef B
#undef V
#undef T
#undef S
#undef U
#undef C
#undef P
#undef Q
