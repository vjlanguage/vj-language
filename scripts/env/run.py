#!/usr/bin/env python3
"""Load .env defaults and replace this process with any language's executable."""

import argparse
import os
import sys
from env_file import load_env


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--env-file", help="Explicit required environment file")
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.command
    if command and command[0] == "--":
        command = command[1:]
    if not command:
        parser.error("a command is required after --")
    try:
        load_env(args.env_file if args.env_file is not None else ".env", required=args.env_file is not None)
    except UnicodeError:
        print("Environment values could not be encoded for this process.", file=sys.stderr)
        return 1
    except ValueError as error:
        print(error, file=sys.stderr)
        return 1
    except OSError:
        print("Environment file could not be loaded; check path and permissions.", file=sys.stderr)
        return 1
    try:
        os.execvpe(command[0], command, os.environ)
    except (OSError, ValueError):
        print("Executable could not be launched; check path and permissions.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
