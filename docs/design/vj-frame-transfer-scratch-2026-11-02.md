# Frame transfer scratch initialization

`ComponentJobFrames::push_impl` clears the initialized-value bitmap and binding
region for each activation. It leaves payload, staging, and destination-mark
scratch untouched. The initialized bitmap guards reads and root enumeration;
staging is written before use.

Transfer owners reset the destination marks they inspect. The simultaneous
`ComponentFrame` transfer clears its complete destination span before checking
and staging a transaction. `ComponentValueAccess` clears each admitted
transaction destination before duplicate detection, stages the values, then
publishes initialized state after the copies complete.

The relevant owners are
[`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp),
[`component_frame.hpp`](../../engine/cpp/include/vj/component_frame.hpp), and
[`component_value_access.hpp`](../../engine/cpp/include/vj/component_value_access.hpp).
The November record said the product change was reverted, but current source
still avoids eager scratch clearing at activation. Its cited sampling and
comparison acquisitions are absent from this checkout; no performance result
is claimed.
