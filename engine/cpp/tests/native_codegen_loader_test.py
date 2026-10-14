"""Exercise the same executable-relative provider loader in isolated layouts."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

probe, provider, bad_abi = map(lambda p: Path(p).resolve(), sys.argv[1:])
result = subprocess.run([str(probe)], capture_output=True, text=True, timeout=60)
assert result.returncode == 0 and 'NATIVE_CODEGEN_LIFETIME_PASS' in result.stdout, (result.stdout, result.stderr)
for mode in ('missing', 'abi-mismatch'):
    with tempfile.TemporaryDirectory(prefix='vj-native-codegen-') as directory:
        root = Path(directory)
        (root / 'bin').mkdir()
        (root / 'lib').mkdir()
        copied = root / 'bin' / probe.name
        shutil.copy2(probe, copied)
        if mode == 'abi-mismatch':
            shutil.copy2(bad_abi, root / 'lib' / provider.name)
        # Windows DLL dependencies of the probe remain application-local.
        if sys.platform == 'win32':
            for dependency in probe.parent.glob('*.dll'):
                if dependency.name != provider.name:
                    shutil.copy2(dependency, root / 'bin' / dependency.name)
        result = subprocess.run([str(copied), mode], capture_output=True, text=True, timeout=60)
        assert result.returncode == 0 and 'NATIVE_CODEGEN_EXPECTED_FAILURE' in result.stdout, (mode, result.stdout, result.stderr)
print('NATIVE_CODEGEN_LOADER_PASS')
