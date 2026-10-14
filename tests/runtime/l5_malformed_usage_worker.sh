#!/bin/sh
# Adversarial L5 worker fixture: publish a valid scalar with an impossible
# instruction counter. The host must reject the result before publication.
exec python3 - "${9}" <<'PY'
import struct
import sys

with open(sys.argv[1], "wb") as result:
    result.write(struct.pack(
        "<8sB7xQQQ",
        b"VJL5RES2",
        0,
        0xFFFFFFFFFFFFFFFF,
        8,
        0x7FFE000000000007,
    ))
PY
