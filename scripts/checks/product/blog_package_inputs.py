"""Resolve Blog workload inputs from the authenticated correctness gate."""
import hashlib
from pathlib import Path

from correctness_evidence import decode, require

ROOT = Path(__file__).resolve().parents[3]


def package_inputs(gate: dict) -> Path:
    manifest = Path(gate["evidenceManifest"])
    require(manifest.is_absolute() and manifest.resolve(strict=True) == manifest,
            "Blog evidence manifest path differs")
    contents = manifest.read_bytes()
    require(hashlib.sha256(contents).hexdigest() == gate["evidenceManifestSha256"], "Blog evidence manifest changed")
    binding = decode(contents)
    source = Path(binding.get("sourceRoot", ROOT))
    package = source / "vjblog"
    require(all((package / name).is_file() for name in ("vj.json", "api.vj", "migrate.vj")),
            "Blog package inputs are missing")
    return package
