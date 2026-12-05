"""Run the HTTP consumer against only the source package payload."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("runtime", type=Path)
parser.add_argument("--evidence", type=Path, required=True)
args = parser.parse_args()
args.evidence.mkdir(parents=True, exist_ok=True)
package = Path(__file__).resolve().parents[1]
archive = args.evidence / "backendBoot-0.1.0.tar.gz"
with tarfile.open(archive, "w:gz") as output:
    output.add(package / "vj.json", arcname="backendBoot/vj.json")
    output.add(package / "src", arcname="backendBoot/src")
with tempfile.TemporaryDirectory(prefix="backend-boot-payload-") as directory:
    root = Path(directory)
    with tarfile.open(archive) as source:
        source.extractall(root, filter="data")
    consumer = root / "consumer"
    consumer.mkdir()
    shutil.copy2(package / "tests/service.vj", consumer)
    shutil.copytree(package / "tests/storage", root / "storage")
    manifest = json.loads((package / "tests/vj.json").read_text())
    manifest["dependencies"] = {"backendBoot": {"path": "../backendBoot"}, "bootStorage": {"path": "../storage"}}
    (consumer / "vj.json").write_text(json.dumps(manifest))
    subprocess.run(["python3", str(package / "tests/check_http.py"), str(args.runtime.resolve()),
                    "--entry", str(consumer / "service.vj"), "--evidence", str(args.evidence.resolve() / "consumer")],
                   cwd=root, check=True)
print("backendBoot extracted payload consumer passed")
