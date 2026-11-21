"""Check that a standalone runner admits only its paired checked program."""

import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory


def run_fixture(platform, image, directory, mounts, command, expected_status, diagnostic=""):
    if platform == "macos":
        result = subprocess.run(command, cwd=directory, capture_output=True, text=True)
    else:
        options = [
            "docker", "run", "--rm", "--network", "none", "--platform", platform,
            "--user", f"{os.getuid()}:{os.getgid()}",
            "-v", f"{directory}:/fixture", "-w", "/fixture",
        ]
        for mount in mounts:
            options.extend(["-v", mount])
        result = subprocess.run(options + [image, *command], capture_output=True, text=True)
    if result.returncode != expected_status or diagnostic not in result.stderr:
        raise RuntimeError(
            f"{platform}: {command} returned {result.returncode}, expected {expected_status}\n"
            f"{result.stdout}{result.stderr}"
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compiler_root", type=Path)
    parser.add_argument("runner", type=Path)
    parser.add_argument("platform", choices=["linux/amd64", "linux/arm64", "macos"])
    parser.add_argument("--image", default="ubuntu:24.04")
    parser.add_argument("--standalone", action="store_true", help="Also exercise native executable emission")
    parser.add_argument("--standalone-aot", action="store_true", help="Exercise native AOT executable emission")
    args = parser.parse_args()
    standalone = args.standalone or args.standalone_aot

    native = args.platform == "macos"
    if native and sys.platform != "darwin":
        parser.error("macos acceptance requires a macOS host")

    with TemporaryDirectory(prefix="vj-run-contract-") as temporary:
        directory = Path(temporary)
        runner = directory / "vj-run"
        shutil.copy2(args.runner, runner)
        source = directory / "entry.vj"
        source.write_text(
            'import env from "std.env"\n'
            'func main() -> int {\n'
            '    if env.get("VJ_RUN_CONTRACT_FIXTURE") == "expected" { return 23; }\n'
            '    return 37\n'
            '}\n',
            encoding="utf-8",
        )
        environment = directory / "fixture.env"
        environment.write_text("VJ_RUN_CONTRACT_FIXTURE=expected\n", encoding="utf-8")
        compiler = args.compiler_root.resolve(strict=True)
        fixture = directory if native else Path("/fixture")
        compiler_executable = compiler / "bin/vj" if native else Path("/compiler/bin/vj")
        run_fixture(
            args.platform, args.image, directory, [f"{compiler}:/compiler:ro"],
            [str(compiler_executable), "build", "--no-env", str(fixture / "entry.vj"),
             "--emit", "program", "-o", str(fixture / "entry.vjp")],
            0,
        )
        if standalone:
            aot_flags = ["--aot"] if args.standalone_aot else []
            run_fixture(
                args.platform, args.image, directory, [f"{compiler}:/compiler:ro"],
                [str(compiler_executable), "build", "--no-env", str(fixture / "entry.vj"),
                 "--emit", "executable", *aot_flags, "-o", str(fixture / "entry-app")],
                0,
            )

        artifact = directory / "entry.vjp"
        encoded = artifact.read_bytes()
        incompatible = bytearray(encoded)
        # The checked-artifact header stores the producer identity at byte 24.
        incompatible[24] ^= 1
        (directory / "incompatible.vjp").write_bytes(incompatible)
        corrupted = bytearray(encoded)
        corrupted[-1] ^= 1
        (directory / "corrupted.vjp").write_bytes(corrupted)

        # The runner fixture contains no compiler. Keep the source only for the rejection test.
        def run(arguments, expected_status, diagnostic=""):
            run_fixture(args.platform, args.image, directory, [],
                          [str(fixture / "vj-run"), *arguments], expected_status, diagnostic)

        run(["--no-env", str(fixture / "entry.vj")], 1)
        source.unlink()
        run(["--no-env", str(fixture / "entry.vjp")], 37)
        run(["--env-file", str(fixture / "fixture.env"), str(fixture / "entry.vjp")], 23)
        run(["--no-env", str(fixture / "incompatible.vjp")], 1, "producer is incompatible")
        run(["--no-env", str(fixture / "corrupted.vjp")], 1, "integrity check failed")
        print(f"PASS {args.platform} paired producer, artifact integrity, environment, and exit status")
        if standalone:
            executable = directory / "entry-app"
            image = bytearray(executable.read_bytes())
            assert image[:4] == (b"\xcf\xfa\xed\xfe" if native else b"\x7fELF")
            if native:
                subprocess.run(["/usr/bin/codesign", "--verify", "--strict", executable], check=True)
                details = subprocess.run(["/usr/bin/codesign", "--display", "--verbose=2", executable],
                                         check=True, capture_output=True, text=True)
                assert f"Identifier={executable.name}" in details.stderr.splitlines(), details.stderr
                libraries = subprocess.check_output(["/usr/bin/otool", "-L", executable], text=True)
                for dependency in libraries.splitlines()[1:]:
                    assert dependency.lstrip().startswith(("/System/Library/", "/usr/lib/")), dependency
            # Leave only the executable and external environment configuration.
            for path in directory.glob("*.vjp"):
                path.unlink()
            runner.unlink()
            run_fixture(args.platform, args.image, directory, [], [str(fixture / executable.name)], 37)
            run_fixture(args.platform, args.image, directory, [],
                        ["env", f"VJ_ENV_FILE={fixture / 'fixture.env'}", str(fixture / executable.name)], 23)
            malformed = directory / "malformed-app"
            footer_end = len(image)
            if native:
                offset = 32
                command_count, = struct.unpack_from("<I", image, 16)
                for _ in range(command_count):
                    command, size = struct.unpack_from("<II", image, offset)
                    if command == 0x1D:  # LC_CODE_SIGNATURE follows the payload footer.
                        footer_end, = struct.unpack_from("<I", image, offset + 8)
                        break
                    offset += size
                else:
                    raise AssertionError("standalone Mach-O signature is missing")
            image[footer_end - 17] ^= 1
            malformed.write_bytes(image)
            malformed.chmod(0o755)
            if native:
                signature = subprocess.run(["/usr/bin/codesign", "--verify", "--strict", malformed],
                                           capture_output=True)
                assert signature.returncode != 0
                subprocess.run(["/usr/bin/codesign", "--force", "--sign", "-", malformed], check=True)
            run_fixture(args.platform, args.image, directory, [],
                        [str(fixture / malformed.name)], 1, "integrity check failed")
            mode = "AOT" if args.standalone_aot else "checked"
            file_format = "signed Mach-O" if native else "ELF"
            print(f"PASS {args.platform} direct {mode} {file_format} execution with embedded artifact verification")


if __name__ == "__main__":
    main()
