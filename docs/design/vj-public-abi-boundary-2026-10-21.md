# Public C ABI Boundary

The ownership declarations in `include/vj/runtime/ownership.hpp` describe an
external C ABI boundary. They are not an execution owner for the maintained
component product.

The ordinary product graph is authenticated by
`scripts/checks/product/check_vj_component_product_owner.py` and
`ReleaseSafe test-component-product`. That graph enters
`ComponentProductSession` and contains no `VjVM`, `VjFuture`, `VjPromise`,
legacy GC, or legacy event-loop owner references. The public view headers may
remain available for separately built external clients, but they cannot select
or replace the checked package/runtime path.

Boundary invariants:

* the C ABI is an explicit host boundary, never an implicit product selector;
* component package admission, execution, promotion, and shutdown do not
  depend on C ABI ownership declarations;
* external ABI migration is tracked separately from ordinary product-owner
  retirement;
* retaining an external declaration does not qualify legacy runtime execution
  or duplicate a component runtime.

Acceptance evidence is the current component-owner check and the complete
ReleaseSafe component-product suite. The external ABI remains separately
unqualified for a future compatibility-breaking release; this does not close
whole-language release acceptance.
