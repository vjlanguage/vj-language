#!/usr/bin/env python3
"""Reconstruct a byte-identical service archive from its retained delta."""
import argparse
import hashlib
import json
import os
import subprocess
import tempfile
from pathlib import Path


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('receipt', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    receipt = json.loads(args.receipt.read_text())
    base, patch = Path(receipt['baseArchive']), Path(receipt['patch'])
    if digest(base) != receipt['baseArchiveSha256'] or digest(patch) != receipt['patchSha256']:
        raise ValueError('Retained archive or patch identity differs')
    if args.output.exists():
        raise FileExistsError(args.output)
    zstd = receipt['zstdExecutable']
    window_log = receipt.get('maxWindowLog', 28)
    if type(window_log) is not int or not 10 <= window_log <= 29:
        raise ValueError('Invalid bounded Zstandard window')
    with tempfile.TemporaryDirectory(prefix='vj-service-delta-restore-') as temp:
        dictionary, restored = Path(temp) / 'base.tar', Path(temp) / 'current.tar'
        for source, destination, extra in [(base, dictionary, []), (patch, restored, ['--patch-from=' + str(dictionary)])]:
            with destination.open('xb') as output:
                process = subprocess.Popen([zstd, '-q', '-d', '--long=' + str(window_log), '-c', *extra, str(source)], stdout=subprocess.PIPE)
                total = 0
                while chunk := process.stdout.read(1048576):
                    total += len(chunk)
                    if total > receipt['maxExpandedBytes']:
                        process.kill()
                        process.wait()
                        raise ValueError('Expanded archive exceeds its budget')
                    output.write(chunk)
                if process.wait() != 0:
                    raise RuntimeError('Archive reconstruction failed')
        if digest(dictionary) != receipt['baseTarSha256'] or digest(restored) != receipt['currentTarSha256']:
            raise ValueError('Expanded archive identity differs')
        try:
            with restored.open('rb') as source, args.output.open('xb') as output:
                subprocess.run([zstd, '-q', '-9', '-c'], stdin=source, stdout=output, check=True)
            if digest(args.output) != receipt['originalArchiveSha256']:
                raise ValueError('Reconstructed compressed archive differs')
            os.chmod(args.output, receipt['originalMode'])
            os.utime(args.output, ns=(receipt['originalAtimeNs'], receipt['originalMtimeNs']))
        except BaseException:
            args.output.unlink(missing_ok=True)
            raise
    print(json.dumps({'status': 'passed-byte-identical-restoration', 'sha256': digest(args.output)}))


if __name__ == '__main__':
    main()
