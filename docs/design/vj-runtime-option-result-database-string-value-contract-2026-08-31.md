# Database string-column `Option` (2026-08-31)

Historical owner map. `stdlib/std/db.vj::getStrResult` maps the checked getter's null value to `None` and a string value to `Some`; native handling is in `native_db_get_str_checked_impl` in `src/runtime/vj_native_db.cpp`. `tests/misc/testDbStringValueOption.vj` is present, but no maintained invocation of this exact fixture was located. No execution or pass claim is made.
