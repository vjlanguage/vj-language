# Component host capability materialization

The component host creates the process-environment capability only when checked
host bindings include a supported environment operation. The runtime rejects an
environment operation if that capability is absent. See
`component_host_executor.hpp` around binding admission and environment execution.

Checked source construction discovers executable functions from the admitted
entry and checked references; full semantic validation remains a separate graph
pass. This document's prior claims about sparse String-operation tables, optional
module state and their product-gate acceptance require separate owner-specific
source and retained run evidence. The listed gates establish correctness only
for their executed producer and workload; they do not establish Node-equivalent
startup or performance benefit.
