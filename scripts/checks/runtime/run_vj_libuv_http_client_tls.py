#!/usr/bin/env python3
"""Run B05 TLS tests against a real local OpenSSL TLS 1.2 peer."""

from pathlib import Path
import os
import select
import ssl
import shutil
import socket
import subprocess
import struct
import tempfile
import sys
import threading
import time


ROOT = Path(__file__).resolve().parents[3]


def run_checked(command: list[str], env: dict[str, str]) -> None:
    print("$ " + " ".join(command))
    result = subprocess.run(command, cwd=ROOT, env=env, text=True,
                            capture_output=True, check=False)
    if result.stdout:
        print(result.stdout, end="")
    if result.stderr:
        print(result.stderr, end="")
    if result.returncode != 0:
        raise RuntimeError(f"command failed with status {result.returncode}: {' '.join(command)}")


def free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.bind(("127.0.0.1", 0))
        return int(probe.getsockname()[1])


def generate_certificate(openssl: str, directory: Path, name: str) -> tuple[Path, Path]:
    certificate = directory / f"{name}.crt"
    key = directory / f"{name}.key"
    run_checked(
        [
            openssl,
            "req",
            "-x509",
            "-newkey",
            "rsa:2048",
            "-nodes",
            "-keyout",
            str(key),
            "-out",
            str(certificate),
            "-days",
            "1",
            "-subj",
            "/CN=127.0.0.1",
            "-addext",
            "subjectAltName=IP:127.0.0.1",
        ],
        os.environ.copy(),
    )
    return certificate, key


def run_peer_case(openssl: str, certificate: Path, key: Path,
                  trust: Path, mode: str, port: int, zig: str,
                  serve_http: bool = False, server_root: Path | None = None) -> None:
    server_command = [
        openssl,
        "s_server",
        "-quiet",
        "-tls1_2",
        "-accept",
        str(port),
        "-cert",
        str(certificate),
        "-key",
        str(key),
        "-naccept",
        "2",
    ]
    working_directory = ROOT
    if serve_http:
        if server_root is None:
            raise RuntimeError("an isolated server root is required for HTTP peer evidence")
        working_directory = server_root / f"openssl-{mode}"
        working_directory.mkdir()
        (working_directory / "tls").write_bytes(
            b"HTTP/1.1 200 OK\r\n"
            b"Content-Type: text/plain\r\n"
            b"Content-Length: 17\r\n"
            b"Connection: close\r\n"
            b"\r\n"
            b"vj-libuv-tls-body"
        )
        server_command.append("-HTTP")
    server = subprocess.Popen(
        server_command,
        cwd=working_directory,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    try:
        time.sleep(0.25)
        if server.poll() is not None:
            stdout, stderr = server.communicate()
            raise RuntimeError(
                f"OpenSSL TLS peer exited before {mode} case: {stdout}{stderr}"
            )
        environment = os.environ.copy()
        environment["VJ_TLS_TEST_URL"] = f"https://127.0.0.1:{port}/tls"
        environment["VJ_TLS_TEST_MODE"] = mode
        environment["VJ_NET_TLS_CA_FILE"] = str(trust)
        run_checked([zig, "build", "test-libuv-http-client-tls"], environment)
        print(f"PASS: real OpenSSL TLS peer {mode} case")
    finally:
        if server.poll() is None:
            server.terminate()
        try:
            server.communicate(timeout=5)
        except subprocess.TimeoutExpired:
            server.kill()
            server.communicate()


def run_python_eof_peer_case(certificate: Path, key: Path, port: int, zig: str) -> None:
    ready = threading.Event()
    failures: list[BaseException] = []

    def serve() -> None:
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        context.maximum_version = ssl.TLSVersion.TLSv1_2
        context.load_cert_chain(certfile=certificate, keyfile=key)
        try:
            with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
                listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                listener.bind(("127.0.0.1", port))
                listener.listen(2)
                ready.set()
                for _ in range(2):
                    raw, _ = listener.accept()
                    with context.wrap_socket(raw, server_side=True) as client:
                        client.recv(4096)
        except BaseException as error:  # propagate peer failures to the harness
            failures.append(error)
            ready.set()

    thread = threading.Thread(target=serve, daemon=True)
    thread.start()
    if not ready.wait(timeout=5):
        raise RuntimeError("Python TLS EOF peer did not start")
    environment = os.environ.copy()
    environment["VJ_TLS_TEST_URL"] = f"https://127.0.0.1:{port}/tls"
    environment["VJ_TLS_TEST_MODE"] = "eof"
    environment["VJ_NET_TLS_CA_FILE"] = str(certificate)
    run_checked([zig, "build", "test-libuv-http-client-tls"], environment)
    thread.join(timeout=5)
    if thread.is_alive():
        raise RuntimeError("Python TLS EOF peer did not finish both clients")
    if failures:
        raise RuntimeError(f"Python TLS EOF peer failed: {failures[0]}")
    print("PASS: real TLS peer EOF case")


def run_python_tls_failure_peer_case(certificate: Path, key: Path,
                                     port: int, zig: str) -> None:
    ready = threading.Event()
    failures: list[BaseException] = []

    def serve() -> None:
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        context.maximum_version = ssl.TLSVersion.TLSv1_2
        context.load_cert_chain(certfile=certificate, keyfile=key)
        try:
            with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
                listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                listener.bind(("127.0.0.1", port))
                listener.listen(2)
                ready.set()
                for _ in range(2):
                    raw, _ = listener.accept()
                    client = context.wrap_socket(raw, server_side=True)
                    with client:
                        client.recv(4096)
                        descriptor = client.detach()
                    with socket.socket(fileno=descriptor) as peer:
                        peer.sendall(b"\x17\x03\x03\x00\x20" + (b"\x00" * 32))
        except BaseException as error:  # propagate peer failures to the harness
            failures.append(error)
            ready.set()

    thread = threading.Thread(target=serve, daemon=True)
    thread.start()
    if not ready.wait(timeout=5):
        raise RuntimeError("Python TLS failure peer did not start")
    environment = os.environ.copy()
    environment["VJ_TLS_TEST_URL"] = f"https://127.0.0.1:{port}/tls"
    environment["VJ_TLS_TEST_MODE"] = "failure"
    environment["VJ_NET_TLS_CA_FILE"] = str(certificate)
    run_checked([zig, "build", "test-libuv-http-client-tls"], environment)
    thread.join(timeout=5)
    if thread.is_alive():
        raise RuntimeError("Python TLS failure peer did not finish both clients")
    if failures:
        raise RuntimeError(f"Python TLS failure peer failed: {failures[0]}")
    print("PASS: real TLS peer encrypted failure case")


def run_python_tls_write_failure_peer_case(certificate: Path, key: Path,
                                           port: int, zig: str) -> None:
    ready = threading.Event()
    failures: list[BaseException] = []

    def serve() -> None:
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        context.maximum_version = ssl.TLSVersion.TLSv1_2
        context.load_cert_chain(certfile=certificate, keyfile=key)
        try:
            with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
                listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                listener.bind(("127.0.0.1", port))
                listener.listen(2)
                ready.set()
                for _ in range(2):
                    raw, _ = listener.accept()
                    client = context.wrap_socket(raw, server_side=True)
                    descriptor = client.detach()
                    with socket.socket(fileno=descriptor) as peer:
                        peer.setsockopt(
                            socket.SOL_SOCKET,
                            socket.SO_LINGER,
                            struct.pack("ii", 1, 0),
                        )
        except BaseException as error:  # propagate peer failures to the harness
            failures.append(error)
            ready.set()

    thread = threading.Thread(target=serve, daemon=True)
    thread.start()
    if not ready.wait(timeout=5):
        raise RuntimeError("Python TLS write failure peer did not start")
    environment = os.environ.copy()
    environment["VJ_TLS_TEST_URL"] = f"https://127.0.0.1:{port}/tls"
    environment["VJ_TLS_TEST_MODE"] = "write-failure"
    environment["VJ_NET_TLS_CA_FILE"] = str(certificate)
    run_checked([zig, "build", "test-libuv-http-client-tls"], environment)
    thread.join(timeout=5)
    if thread.is_alive():
        raise RuntimeError("Python TLS write failure peer did not finish both clients")
    if failures:
        raise RuntimeError(f"Python TLS write failure peer failed: {failures[0]}")
    print("PASS: real TLS peer write failure case")


def run_python_tls_timeout_peer_case(certificate: Path, key: Path,
                                     port: int, zig: str) -> None:
    ready = threading.Event()
    failures: list[BaseException] = []

    def serve() -> None:
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        context.maximum_version = ssl.TLSVersion.TLSv1_2
        context.load_cert_chain(certfile=certificate, keyfile=key)
        try:
            with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
                listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                listener.bind(("127.0.0.1", port))
                listener.listen(2)
                ready.set()
                for _ in range(2):
                    raw, _ = listener.accept()
                    with context.wrap_socket(raw, server_side=True) as client:
                        client.recv(4096)
                        while True:
                            readable, _, _ = select.select([client], [], [], 0.5)
                            if not readable:
                                continue
                            if not client.recv(1):
                                break
        except BaseException as error:  # propagate peer failures to the harness
            failures.append(error)
            ready.set()

    thread = threading.Thread(target=serve, daemon=True)
    thread.start()
    if not ready.wait(timeout=5):
        raise RuntimeError("Python TLS timeout peer did not start")
    environment = os.environ.copy()
    environment["VJ_TLS_TEST_URL"] = f"https://127.0.0.1:{port}/tls"
    environment["VJ_TLS_TEST_MODE"] = "timeout"
    environment["VJ_NET_TLS_CA_FILE"] = str(certificate)
    run_checked([zig, "build", "test-libuv-http-client-tls"], environment)
    thread.join(timeout=5)
    if thread.is_alive():
        raise RuntimeError("Python TLS timeout peer did not finish both clients")
    if failures:
        raise RuntimeError(f"Python TLS timeout peer failed: {failures[0]}")
    print("PASS: real TLS peer deadline timeout case")


def main() -> int:
    openssl = shutil.which("openssl")
    zig = shutil.which("zig") or ("/opt/zig/zig" if Path("/opt/zig/zig").is_file() else None)
    if not openssl:
        raise RuntimeError("openssl is required for the real TLS peer evidence")
    if not zig:
        raise RuntimeError("zig is required to run the focused TLS target")

    run_checked([zig, "build", "test-libuv-http-client-tls"], os.environ.copy())
    print("PASS: missing trust source case")
    with tempfile.TemporaryDirectory(prefix="vj-libuv-tls-") as temporary:
        directory = Path(temporary)
        trusted_certificate, trusted_key = generate_certificate(openssl, directory, "trusted")
        untrusted_certificate, _ = generate_certificate(openssl, directory, "untrusted")
        run_peer_case(openssl, trusted_certificate, trusted_key, trusted_certificate,
                      "valid", free_port(), zig)
        run_peer_case(openssl, trusted_certificate, trusted_key, trusted_certificate,
                      "io", free_port(), zig, serve_http=True, server_root=directory)
        run_peer_case(openssl, trusted_certificate, trusted_key, trusted_certificate,
                      "cancel-handshake", free_port(), zig)
        run_peer_case(openssl, trusted_certificate, trusted_key, trusted_certificate,
                      "cancel-io", free_port(), zig)
        run_python_eof_peer_case(trusted_certificate, trusted_key, free_port(), zig)
        run_python_tls_failure_peer_case(trusted_certificate, trusted_key, free_port(), zig)
        run_python_tls_write_failure_peer_case(trusted_certificate, trusted_key, free_port(), zig)
        run_python_tls_timeout_peer_case(trusted_certificate, trusted_key, free_port(), zig)
        run_peer_case(openssl, trusted_certificate, trusted_key, untrusted_certificate,
                      "untrusted", free_port(), zig)
    print("PASS: libuv HTTP client TLS evidence covers missing trust, valid peer, and rejection")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
