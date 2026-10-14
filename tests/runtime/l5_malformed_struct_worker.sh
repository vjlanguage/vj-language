#!/bin/sh
# Adversarial L5 worker fixture: publish a typed object with the right identity
# but the wrong field schema. The host must validate returned struct metadata.
exec python3 - "${9}" <<'PY'
import os
import struct
import sys

type_id = int(os.environ["VJ_L5_FORGED_STRUCT_TYPE_ID"])
int_value = 0x7FF8000000000000 | (2 << 48) | 29

def field(name, kind, payload):
    encoded_name = name.encode("utf-8")
    return (struct.pack("<Q", len(encoded_name)) + encoded_name +
            struct.pack("<B7xQ", kind, len(payload)) + payload)

payload = (struct.pack("<QQ", type_id, 2) +
           field("x", 0, struct.pack("<Q", int_value)) +
           field("unexpected", 1, b"typed"))
with open(sys.argv[1], "wb") as result:
    result.write(struct.pack("<8sB7xQQ", b"VJL5RES2", 3, 1, len(payload)))
    result.write(payload)
PY
