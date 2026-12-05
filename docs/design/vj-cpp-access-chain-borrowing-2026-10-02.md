# C++ aggregate access-chain borrowing

Current checked lowering recognizes a borrowable access chain from an identifier
through member and restricted index expressions. It emits borrowed aggregate
reads for intermediate receivers and retains ordinary owned reads at escaping
endpoints. The checker's sealed expression metadata records borrow-chain
eligibility; CFG admission rejects a borrowed value used outside its receiver
scope. See `checked_expression_cfg.hpp` and `aggregate_borrow_admission.hpp`.

`aggregate_admission_boundary_test.cpp` covers borrow-scope escape rejection
and owned-copy acceptance. The old fixed-workload performance and five-strategy
acceptance claims are not evidenced by the linked result file (which is absent);
no current performance claim is made here.
