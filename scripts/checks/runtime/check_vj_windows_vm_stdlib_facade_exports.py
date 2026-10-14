#!/usr/bin/env python3
"""Verify VM stdlib calls cross the Windows runtime DLL boundary."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADERS = (
    ROOT / "src/vm/vm_stdlib.hpp",
    ROOT / "include/vj/vm_stdlib_math_impl.hpp",
    ROOT / "include/vj/vm_stdlib_string_impl.hpp",
    ROOT / "include/vj/vm_stdlib_array_impl.hpp",
    ROOT / "include/vj/vm_stdlib_fs_impl.hpp",
    ROOT / "include/vj/vm_stdlib_path_impl.hpp",
    ROOT / "include/vj/vm_stdlib_time_impl.hpp",
    ROOT / "include/vj/vm_stdlib_collections_impl.hpp",
)
IO_INTEROP = ROOT / "src/vm/vm_stdlib_io_interop.cpp"

DECLARATIONS = (
    (HEADERS[0], "VJ_API void vj_stdlib_register_io("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_math("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_string("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_array("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_fs("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_path("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_time("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_regex("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_net("),
    (HEADERS[0], "VJ_API void vj_stdlib_net_mark_roots("),
    (HEADERS[0], "VJ_API void vj_stdlib_collections_mark_roots("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_db("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_crypto("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_markdown("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_dispatch("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_task("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_event_loop("),
    (HEADERS[0], "VJ_API void vj_stdlib_event_loop_mark_roots("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_promise("),
    (HEADERS[0], "VJ_API void vj_stdlib_promise_mark_roots("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_process("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_log("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_socket("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_host("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_mailbox("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_gc("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_bytes("),
    (HEADERS[0], "VJ_API void vj_stdlib_register_reflect("),
    (HEADERS[1], "VJ_API void vj_vm_stdlib_register_math_impl("),
    (HEADERS[2], "VJ_API void vj_vm_stdlib_register_string_impl("),
    (HEADERS[3], "VJ_API void vj_vm_stdlib_register_array_impl("),
    (HEADERS[4], "VJ_API void vj_vm_stdlib_register_fs_impl("),
    (HEADERS[5], "VJ_API void vj_vm_stdlib_register_path_impl("),
    (HEADERS[6], "VJ_API void vj_vm_stdlib_register_time_impl("),
    (HEADERS[7], "VJ_API void vj_vm_stdlib_register_collections_impl("),
)


def validate(contents: dict[Path, str]) -> None:
    for header, declaration in DECLARATIONS:
        if declaration not in contents[header]:
            raise ValueError(f"missing exported VM stdlib declaration: {declaration}")
    if '#include "vm_stdlib.hpp"' not in contents[IO_INTEROP]:
        raise ValueError("VM IO interop definition does not include the exported facade header")


def main() -> int:
    contents = {header: header.read_text(encoding="utf-8") for header in (*HEADERS, IO_INTEROP)}
    validate(contents)
    mutation = dict(contents)
    mutation[IO_INTEROP] = mutation[IO_INTEROP].replace('#include "vm_stdlib.hpp"\n', "", 1)
    try:
        validate(mutation)
    except ValueError:
        print("VJ Windows VM stdlib facades: missing-export negative PASS")
    else:
        raise ValueError("checker accepted a VM stdlib facade without VJ_API")
    print("VJ Windows VM stdlib facades: runtime-owned declarations PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
