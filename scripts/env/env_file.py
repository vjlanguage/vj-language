"""Portable .env defaults shared with the VJ startup loader."""

from __future__ import annotations

from pathlib import Path
import os
import re
from collections.abc import MutableMapping

_KEY = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")


def parse_env(text: str) -> dict[str, str]:
    """Parse literal assignments without shell execution or interpolation."""
    if "\0" in text:
        raise ValueError("environment file contains NUL")
    text = text.removeprefix("\ufeff").replace("\r\n", "\n")
    if "\r" in text:
        raise ValueError("environment file contains a lone carriage return")
    values: dict[str, str] = {}
    at = 0

    def invalid() -> ValueError:
        return ValueError(f"invalid environment assignment at line {text.count(chr(10), 0, at) + 1}")

    def horizontal() -> None:
        nonlocal at
        while at < len(text) and text[at] in " \t\r":
            at += 1

    while at < len(text):
        horizontal()
        if at == len(text):
            break
        if text[at] == "\n":
            at += 1
            continue
        if text[at] == "#":
            at = text.find("\n", at)
            if at < 0:
                break
            continue
        if text.startswith("export ", at):
            candidate = at + 7
            while candidate < len(text) and text[candidate] in " \t":
                candidate += 1
            if _KEY.match(text, candidate):
                at = candidate
        match = _KEY.match(text, at)
        if not match:
            raise invalid()
        key = match.group()
        at = match.end()
        horizontal()
        if at == len(text) or text[at] != "=":
            raise invalid()
        at += 1
        value_start = at
        horizontal()
        if at > value_start and (at == len(text) or text[at] in "\n#"):
            raise invalid()
        if at < len(text) and text[at] in "'\"":
            quote = text[at]
            at += 1
            end = text.find(quote, at)
            if end < 0:
                raise invalid()
            value = text[at:end]
            if quote == '"':
                value = value.replace("\\n", "\n")
            at = end + 1
            horizontal()
            if at < len(text) and text[at] not in "\n#":
                raise invalid()
        else:
            begin = at
            while at < len(text) and text[at] not in "\n#":
                at += 1
            value = text[begin:at].rstrip(" \t\r")
        values[key] = value
    return values


def load_env(path: Path | str = ".env", *, required: bool = False,
             environment: MutableMapping[str, str] | None = None) -> None:
    """Install defaults once at startup; existing values, including empty, win."""
    path = Path(path)
    try:
        text = path.read_bytes().decode("utf-8")
    except FileNotFoundError:
        if required:
            raise
        return
    except UnicodeDecodeError as error:
        raise ValueError("environment file is not valid UTF-8") from error
    values = parse_env(text)
    target = os.environ if environment is None else environment
    for key, value in values.items():
        target.setdefault(key, value)


def lookup_env(name: str, *, environment: MutableMapping[str, str] | None = None) -> str | None:
    """Return a configured value or None when absent; an empty value is present."""
    target = os.environ if environment is None else environment
    return target.get(name) if name in target else None


def require_env(name: str, *, environment: MutableMapping[str, str] | None = None) -> str:
    """Return a present value or raise the shared missing-variable diagnostic."""
    value = lookup_env(name, environment=environment)
    if value is None:
        raise ValueError(f"required environment variable is not set: {name}")
    return value
