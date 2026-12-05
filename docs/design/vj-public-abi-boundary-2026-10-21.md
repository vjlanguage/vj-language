# Public C ABI Boundary

`include/vj/runtime/ownership.hpp` records C++ handle transfer policy. The public
C declarations in `include/vj/{vm,gc,async,event_loop,ffi,runtime,workflow}.hpp`
form the external C ABI boundary; neither is an execution owner for the
maintained component product.

Boundary invariants:

* the external C ABI is never an implicit product selector;
* component package admission, execution, promotion, and shutdown do not
  depend on C ABI ownership declarations;
* external ABI migration is tracked separately from ordinary product-owner
  retirement.

`check_vj_public_abi_boundary.py` compares the declared public headers with
maintained product source/build files and emits a scoped result. The component
owner check separately guards product build and runner ownership.
`test-component-product` invokes the maintained regression suite in the
selected build configuration. Gate definitions do not establish a passing
result; use a retained run receipt for acceptance. These source/include checks
do not qualify a future shared library export map or whole-language release.
