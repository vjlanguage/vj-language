# AOT shared symbol owner: historical experiment

This dated report describes process-local LLVM object units, a shared symbol
namespace and a controlled comparison. The linked raw comparison is unavailable
here, and the implementation described in the report is not present in the
current checked-component source. It is not a current object compilation or
publication contract.

The checked-component AOT path consumes its published native catalog through
`ComponentExecutionTiers`. Retain the old comparison as historical only; its
throughput, CPU and RSS values do not qualify the current runtime.
