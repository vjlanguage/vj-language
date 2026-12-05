# Checked local transfer in native activations

`ComponentJobFrames::transfer_native_local` in `engine/cpp/include/vj/component_job_frames.hpp` accepts only an authenticated checked `LOAD_LOCAL` or `STORE_LOCAL` for a nonshared local. It derives the transfer from the admitted instruction and publishes it through the existing `ComponentValueAccess::parallel` owner. Shared locals retain their canonical cell owner; unsupported operations hand off to the scheduler.

The registered fixture `rooted_managed_local_copies_share_checked_roots` in `tests/doctest/engine/component_product_session_test.cpp` covers local copies, nested calls, collection, and cancellation. The October service metrics and producer-specific acceptance narrative are not current evidence.
