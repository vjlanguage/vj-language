#!/bin/sh
# Adversarial L5 worker fixture: publish a NaN-box pointer as a scalar result.
# The host must reject this wire value before exposing it to the caller.
exec python3 - "${9}" <<'PY'
import struct
import sys

with open(sys.argv[1], "wb") as result:
    result.write(struct.pack(
        "<8sB7xQQQ",
        b"VJL5RES2",
        0,
        1,
        8,
        0x7FFC000000000001,
    ))
PY
