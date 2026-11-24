"""Authenticate producer sources while isolating unrelated test inputs."""
from pathlib import Path
import hashlib


def is_test_source(path: Path, root: Path) -> bool:
    path, root = path.resolve(), root.resolve()
    return any(path.is_relative_to(root / name) for name in ('vjblog/tests', 'engine/cpp/tests', 'tests/doctest'))


def verify(recorded, current, snapshots, root: Path, *, required_tests=(), scoped=None):
    """Verify production bytes and each historical test snapshot independently."""
    required = {str(Path(name).resolve()) for name in required_tests}
    is_scoped = scoped or (lambda path: is_test_source(path, root))
    tests = {name: sha for name, sha in recorded.items() if is_scoped(Path(name))}
    production = {name: sha for name, sha in recorded.items() if name not in tests}
    actual = {name: sha for name, sha in current.items() if not is_scoped(Path(name))}
    if production != actual:
        raise ValueError('producer application source inventory differs')
    if not required.issubset(tests):
        raise ValueError('required test input is absent from producer evidence')
    for name, expected in tests.items():
        snapshot = snapshots.get(name, {})
        path = Path(snapshot.get('path', '/missing'))
        if (snapshot.get('sha256') != expected or not path.is_file() or path.is_symlink() or
                hashlib.sha256(path.read_bytes()).hexdigest() != expected):
            raise ValueError('historical test source snapshot differs: ' + name)
        if name in required and current.get(name) != expected:
            raise ValueError('owned test input differs: ' + name)
    return production
