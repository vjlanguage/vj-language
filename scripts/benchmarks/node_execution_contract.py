"""Observe Node through a separate process, outside its emulated /proc view."""
from __future__ import annotations

import argparse
import json
import os
import platform
import re
import shlex
import subprocess
from pathlib import Path
import sys


def elf_identity(path: Path) -> dict:
    with path.open('rb') as stream:
        header = stream.read(20)
    if len(header) >= 8 and header[:4] == b'\xcf\xfa\xed\xfe':
        return {'class': 2, 'endianness': 1, 'machine': int.from_bytes(header[4:8], 'little')}
    if len(header) != 20 or header[:6] != b'\x7fELF\x02\x01':
        raise ValueError('Native execution identity requires ELF64 or 64-bit little-endian Mach-O')
    return {'class': 2, 'endianness': 1, 'machine': int.from_bytes(header[18:20], 'little')}


def binary_identity(path: Path, system: str) -> dict:
    """Read the native header without trusting the measured process."""
    if system == "Linux":
        return {"format": "elf", **elf_identity(path)}
    if system == "Darwin":
        with path.open("rb") as stream:
            header = stream.read(8)
        if len(header) != 8 or header[:4] != b"\xcf\xfa\xed\xfe":
            raise ValueError("Native execution identity requires a 64-bit little-endian Mach-O")
        return {"format": "mach-o", "class": 2, "endianness": 1,
                "machine": int.from_bytes(header[4:8], "little")}
    raise ValueError(f"Unsupported kernel platform: {system}")


def validate_execution(command: str, arguments: list[str], observed: dict,
                       *, normalize_script: bool = False) -> dict:
    if not Path(command).is_absolute():
        raise ValueError("Node execution admission requires an absolute declared command")
    if observed["platform"] not in ("linux", "darwin"):
        raise ValueError("Node execution admission requires a supported kernel observation")
    if observed["nodeOptions"] != "":
        raise ValueError("Node execution admission rejects NODE_OPTIONS injection")
    wanted = [command, *arguments]
    actual = observed["kernelArguments"]
    if normalize_script and len(wanted) == 2 and isinstance(actual, list) and len(actual) == 2:
        actual = [actual[0], str(Path(observed["cwd"], actual[1]).resolve())]
        wanted[1] = str(Path(wanted[1]).resolve())
    if actual != wanted:
        raise ValueError("Node execution admission rejects unexpected kernel arguments; runtime flags may be concealed")
    if observed["executable"] != command or observed["executableMatches"] is not True:
        raise ValueError("Node execution admission cannot bind the kernel executable")
    if type(observed.get('pid')) is not int or observed['pid'] <= 0:
        raise ValueError('Node execution requires the actual positive kernel PID')
    birth = observed.get('startTicksBefore')
    birth_pattern = r'[1-9][0-9]*' if observed["platform"] == "linux" else r'darwin:[A-Za-z0-9 :+-]+'
    if not isinstance(birth, str) or re.fullmatch(birth_pattern, birth) is None:
        raise ValueError('Node execution requires a valid process birth token')
    if birth != observed["startTicksAfter"]:
        raise ValueError("Node process identity changed during execution admission")
    identity = binary_identity(Path(command), "Linux" if observed["platform"] == "linux" else "Darwin")
    native_machine = ({'aarch64': 183, 'x86_64': 62} if observed["platform"] == "linux"
                      else {'arm64': 0x100000c, 'x86_64': 0x1000007}).get(observed.get('kernelMachine'))
    observed_identity = observed.get('elfIdentity')
    if observed_identity is None or any(identity.get(key) != observed_identity.get(key)
                                       for key in ("class", "endianness", "machine")) or identity['machine'] != native_machine:
        raise ValueError('Node native execution identity differs from the independent kernel machine')
    return {**observed, "status": "passed-kernel-node-invocation"}


def start_ticks(root: Path) -> str:
    # comm can contain spaces and parentheses; fields after the final ')' begin at3.
    return (root / "stat").read_text().rsplit(")", 1)[1].split()[19]


def darwin_process_info(pid: int) -> tuple[list[str], str, str]:
    """Return argv, stable birth token, and command executable from ps."""
    def ps(*fields: str) -> str:
        try:
            return subprocess.check_output(["ps", "-p", str(pid), "-o", *fields], text=True).strip()
        except subprocess.CalledProcessError as error:
            raise OSError(f"process {pid} disappeared") from error
    command_line = ps("command=")
    if not command_line:
        raise OSError(f"process {pid} disappeared")
    try:
        argv = shlex.split(command_line)
    except ValueError as error:
        raise ValueError("Node execution admission requires parseable kernel arguments") from error
    birth = "darwin:" + ps("lstart=")
    return argv, birth, command_line.split()[0]


def observe_process(pid: int, command: str) -> dict:
    if sys.platform == "darwin":
        before_argv, before_birth, executable = darwin_process_info(pid)
        # macOS `ps` renders argv[0] using the basename even when execve received
        # an absolute path. Restore the independently declared path for the
        # argument comparison; all remaining arguments stay kernel-observed.
        if before_argv and before_argv[0] == Path(command).name:
            before_argv[0] = str(Path(command).resolve())
        # ps eww is the macOS equivalent of an external environment observation.
        environment_line = subprocess.check_output(
            ["ps", "eww", "-p", str(pid), "-o", "command="], text=True).strip()
        options = re.findall(r"(?:^|\s)NODE_OPTIONS=([^\s]*)", environment_line)
        after_argv, after_birth, _ = darwin_process_info(pid)
        cwd = os.getcwd()
        return {"pid": pid, "platform": sys.platform, "kernelMachine": platform.machine(),
                "elfIdentity": binary_identity(Path(command), "Darwin"),
                "executable": str(Path(command).resolve()) if executable == Path(command).name else str(Path(executable).resolve()),
                "executableMatches": executable == Path(command).name or
                str(Path(executable).resolve()) == str(Path(command).resolve()),
                "kernelArguments": before_argv, "nodeOptions": "" if not options else options[0] if len(options) == 1 else "duplicate-variable",
                "cwd": cwd, "startTicksBefore": before_birth,
                "startTicksAfter": after_birth}
    root = Path("/proc") / str(pid)
    before = start_ticks(root)
    argv_bytes = (root / "cmdline").read_bytes()
    env_bytes = (root / "environ").read_bytes()
    if not argv_bytes.endswith(b"\0") or not env_bytes.endswith(b"\0"):
        raise ValueError("Node execution admission requires complete kernel observations")
    environment = env_bytes.decode().split("\0")[:-1]
    options = [value[len("NODE_OPTIONS="):] for value in environment
               if value.startswith("NODE_OPTIONS=")]
    planned = os.stat(command)
    actual = os.stat(root / "exe")
    return {"pid": pid, "platform": sys.platform, "kernelMachine": platform.machine(),
            "elfIdentity": binary_identity(Path(command), "Linux"), "executable": os.readlink(root / "exe"),
            "executableMatches": (planned.st_dev, planned.st_ino) == (actual.st_dev, actual.st_ino),
            "kernelArguments": argv_bytes.decode().split("\0")[:-1],
            "nodeOptions": "" if not options else options[0] if len(options) == 1 else "duplicate-variable",
            "cwd": os.readlink(root / "cwd"), "startTicksBefore": before,
            "startTicksAfter": start_ticks(root)}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pid", type=int, required=True)
    parser.add_argument("--command", required=True)
    parser.add_argument("--normalize-script", action="store_true")
    parser.add_argument("arguments", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    arguments = args.arguments[1:] if args.arguments[:1] == ["--"] else args.arguments
    try:
        result = validate_execution(args.command, arguments, observe_process(args.pid, args.command),
                                    normalize_script=args.normalize_script)
    except (OSError, ValueError, IndexError, UnicodeError) as error:
        parser.exit(1, str(error) + "\n")
    print(json.dumps(result))


if __name__ == "__main__":
    main()
