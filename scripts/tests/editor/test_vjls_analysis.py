#!/usr/bin/env python3
"""Focused native vjls semantic-index contract for multi-file navigation."""

from __future__ import annotations

import subprocess
import sys
from typing import Any

from test_vjls_stdio import frame, read_frames


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: test_vjls_analysis.py <vjls>")
    binary = sys.argv[1]
    dependency_uri = "file:///tmp/vjls-analysis-dependency.vj"
    reexport_uri = "file:///tmp/vjls-analysis-reexport.vj"
    consumer_uri = "file:///tmp/vjls-analysis-consumer.vj"
    dependency = (
        "export func choose(value: int) -> int { return value; }\n"
        "export func choose(value: string) -> string { return value; }\n"
        "export func identity<T>(value: T) -> T { return value; }\n"
    )
    reexport = (
        'export { choose as chooseForward, identity as identityForward } '
        'from "./vjls-analysis-dependency";\n'
    )
    consumer = (
        'import { chooseForward } from "./vjls-analysis-reexport";\n'
        'import { identityForward } from "./vjls-analysis-reexport";\n'
        "struct Point { x: int; }\n"
        "impl Point { func length() -> int { return 1; } }\n"
        "func run(point: Point) -> int { return chooseForward(1) + point.length(); }\n"
        'func runString() -> string { return chooseForward("x"); }\n'
        "func runGeneric() -> int { return identityForward<int>(1); }\n"
        'func runGenericString() -> string { return identityForward<string>("x"); }\n'
    )
    consumer_lines = consumer.splitlines()
    choose_int_line = next(i for i, line in enumerate(consumer_lines) if "chooseForward(1)" in line)
    choose_string_line = next(i for i, line in enumerate(consumer_lines) if 'chooseForward("x")' in line)
    member_line = next(i for i, line in enumerate(consumer_lines) if "point.length" in line)
    member_method_line = next(i for i, line in enumerate(consumer_lines) if "func length()" in line)
    generic_int_line = next(i for i, line in enumerate(consumer_lines) if "identityForward<int>" in line)
    generic_string_line = next(i for i, line in enumerate(consumer_lines) if "identityForward<string>" in line)
    choose_int = consumer_lines[choose_int_line].index("choose") + 2
    choose_string = consumer_lines[choose_string_line].index("choose") + 2
    member = consumer_lines[member_line].index("point.length") + 7
    generic_int = consumer_lines[generic_int_line].index("identity") + 2
    generic_string = consumer_lines[generic_string_line].index("identity") + 2
    messages: list[dict[str, Any]] = [
        {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {"uri": dependency_uri, "version": 1, "text": dependency}},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {"uri": reexport_uri, "version": 1, "text": reexport}},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {"uri": consumer_uri, "version": 1, "text": consumer}},
        },
        {
            "jsonrpc": "2.0",
            "id": 2,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": consumer_uri}, "position": {"line": choose_int_line, "character": choose_int}},
        },
        {
            "jsonrpc": "2.0",
            "id": 3,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": consumer_uri}, "position": {"line": choose_string_line, "character": choose_string}},
        },
        {
            "jsonrpc": "2.0",
            "id": 4,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": consumer_uri}, "position": {"line": member_line, "character": member}},
        },
        {
            "jsonrpc": "2.0",
            "id": 7,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": consumer_uri}, "position": {"line": generic_int_line, "character": generic_int}},
        },
        {
            "jsonrpc": "2.0",
            "id": 8,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": consumer_uri}, "position": {"line": generic_string_line, "character": generic_string}},
        },
        {
                "jsonrpc": "2.0",
                "id": 5,
                "method": "textDocument/references",
            "params": {
                "textDocument": {"uri": consumer_uri},
                "position": {"line": choose_int_line, "character": choose_int},
                "context": {"includeDeclaration": True},
            },
        },
        {"jsonrpc": "2.0", "id": 6, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert run.returncode == 0, run.stderr.decode(errors="replace")
    assert run.stderr == b"", run.stderr.decode(errors="replace")
    responses = read_frames(run.stdout)
    int_definition = next(response for response in responses if response.get("id") == 2)
    string_definition = next(response for response in responses if response.get("id") == 3)
    member_definition = next(response for response in responses if response.get("id") == 4)
    assert int_definition["result"]["uri"] == dependency_uri
    assert int_definition["result"]["range"]["start"] == {"line": 0, "character": 12}
    assert string_definition["result"]["uri"] == dependency_uri
    assert string_definition["result"]["range"]["start"] == {"line": 1, "character": 12}
    assert member_definition["result"]["uri"] == consumer_uri
    assert member_definition["result"]["range"]["start"]["line"] == member_method_line
    generic_int_definition = next(response for response in responses if response.get("id") == 7)
    generic_string_definition = next(response for response in responses if response.get("id") == 8)
    assert generic_int_definition["result"]["uri"] == dependency_uri
    assert generic_int_definition["result"]["range"]["start"] == {"line": 2, "character": 12}
    assert generic_string_definition["result"]["uri"] == dependency_uri
    assert generic_string_definition["result"]["range"]["start"] == {"line": 2, "character": 12}
    references = next(response for response in responses if response.get("id") == 5)
    assert {location["uri"] for location in references["result"]} == {dependency_uri, consumer_uri}

    star_reexport_uri = "file:///tmp/vjls-analysis-star-reexport.vj"
    star_consumer_uri = "file:///tmp/vjls-analysis-star-consumer.vj"
    star_reexport = 'export * from "./vjls-analysis-dependency";\n'
    star_consumer = (
        'import { choose } from "./vjls-analysis-star-reexport";\n'
        "func runStar() -> int { return choose(1); }\n"
    )
    star_consumer_lines = star_consumer.splitlines()
    star_messages = [
        {"jsonrpc": "2.0", "id": 9, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": dependency_uri, "version": 1, "text": dependency,
            }},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": star_reexport_uri, "version": 1, "text": star_reexport,
            }},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": star_consumer_uri, "version": 1, "text": star_consumer,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 10,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": star_consumer_uri}, "position": {
                "line": 1,
                "character": star_consumer_lines[1].index("choose") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 11, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    star_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in star_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert star_run.returncode == 0, star_run.stderr.decode(errors="replace")
    assert star_run.stderr == b"", star_run.stderr.decode(errors="replace")
    star_responses = read_frames(star_run.stdout)
    star_definition = next(response for response in star_responses if response.get("id") == 10)
    assert star_definition["result"]["uri"] == dependency_uri
    assert star_definition["result"]["range"]["start"] == {"line": 0, "character": 12}

    dynamic_uri = "file:///tmp/vjls-analysis-dynamic.vj"
    dynamic = (
        "interface Speaker {\n"
        "    func speak() -> string;\n"
        "}\n\n"
        "struct Dog { name: string }\n\n"
        "impl Speaker for Dog {\n"
        "    func speak() -> string { return \"woof\"; }\n"
        "}\n\n"
        "func callSpeaker(speaker: Speaker) -> string { return speaker.speak(); }\n"
    )
    dynamic_lines = dynamic.splitlines()
    dynamic_call_line = next(i for i, line in enumerate(dynamic_lines) if "speaker.speak" in line)
    dynamic_method_line = next(i for i, line in enumerate(dynamic_lines) if "func speak()" in line)
    dynamic_impl_line = next(i for i, line in enumerate(dynamic_lines) if 'return "woof"' in line)
    dynamic_messages = [
        {"jsonrpc": "2.0", "id": 10, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {"uri": dynamic_uri, "version": 1, "text": dynamic}},
        },
        {
            "jsonrpc": "2.0",
            "id": 11,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": dynamic_uri}, "position": {
                "line": dynamic_call_line,
                "character": dynamic_lines[dynamic_call_line].index("speaker.speak") +
                len("speaker.") + 2,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 12,
            "method": "textDocument/implementation",
            "params": {"textDocument": {"uri": dynamic_uri}, "position": {
                "line": dynamic_method_line,
                "character": dynamic_lines[dynamic_method_line].index("speak") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 13, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    dynamic_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in dynamic_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert dynamic_run.returncode == 0, dynamic_run.stderr.decode(errors="replace")
    assert dynamic_run.stderr == b"", dynamic_run.stderr.decode(errors="replace")
    dynamic_responses = read_frames(dynamic_run.stdout)
    dynamic_definition = next(response for response in dynamic_responses if response.get("id") == 11)
    assert dynamic_definition["result"]["range"]["start"]["line"] == dynamic_method_line
    dynamic_implementations = next(response for response in dynamic_responses if response.get("id") == 12)
    assert dynamic_implementations["result"][0]["range"]["start"]["line"] == dynamic_impl_line

    constrained_generic_uri = "file:///tmp/vjls-analysis-constrained-generic.vj"
    constrained_generic = (
        "interface Speaker { func speak() -> string; }\n"
        "interface Named { func name() -> string; }\n"
        "func callSpeaker<T: Speaker + Named>(value: T) -> string { return value.speak() + value.name(); }\n"
    )
    constrained_generic_lines = constrained_generic.splitlines()
    constrained_generic_messages = [
        {"jsonrpc": "2.0", "id": 14, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": constrained_generic_uri, "version": 1, "text": constrained_generic,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 15,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": constrained_generic_uri}, "position": {
                "line": 2,
                "character": constrained_generic_lines[2].index("value.speak") + len("value.") + 2,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 16,
            "method": "textDocument/references",
            "params": {"textDocument": {"uri": constrained_generic_uri}, "position": {
                "line": 0,
                "character": constrained_generic_lines[0].index("speak") + 2,
            }, "context": {"includeDeclaration": True}},
        },
        {
            "jsonrpc": "2.0",
            "id": 17,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": constrained_generic_uri}, "position": {
                "line": 2,
                "character": constrained_generic_lines[2].index("value.name") + len("value.") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 18, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    constrained_generic_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in constrained_generic_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert constrained_generic_run.returncode == 0, constrained_generic_run.stderr.decode(errors="replace")
    assert constrained_generic_run.stderr == b"", constrained_generic_run.stderr.decode(errors="replace")
    constrained_generic_responses = read_frames(constrained_generic_run.stdout)
    constrained_generic_definition = next(
        response for response in constrained_generic_responses if response.get("id") == 15
    )
    assert constrained_generic_definition["result"]["range"]["start"] == {
        "line": 0, "character": 25,
    }
    constrained_generic_named_definition = next(
        response for response in constrained_generic_responses if response.get("id") == 17
    )
    assert constrained_generic_named_definition["result"]["range"]["start"] == {
        "line": 1, "character": 23,
    }
    constrained_generic_references = next(
        response for response in constrained_generic_responses if response.get("id") == 16
    )
    assert len(constrained_generic_references["result"]) == 2

    constrained_overload_uri = "file:///tmp/vjls-analysis-constrained-overload.vj"
    constrained_overload = (
        "interface Numeric { func select(value: int, extra: int) -> string; }\n"
        "interface Textual { func select(value: string, extra: string) -> string; }\n"
        "func choose<T: Textual + Numeric>(value: T) -> string { return value.select(1, 2); }\n"
    )
    constrained_overload_lines = constrained_overload.splitlines()
    constrained_overload_messages = [
        {"jsonrpc": "2.0", "id": 19, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": constrained_overload_uri, "version": 1, "text": constrained_overload,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 20,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": constrained_overload_uri}, "position": {
                "line": 2,
                "character": constrained_overload_lines[2].index("value.select") + len("value.") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 21, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    constrained_overload_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in constrained_overload_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert constrained_overload_run.returncode == 0, constrained_overload_run.stderr.decode(errors="replace")
    assert constrained_overload_run.stderr == b"", constrained_overload_run.stderr.decode(errors="replace")
    constrained_overload_responses = read_frames(constrained_overload_run.stdout)
    constrained_overload_definition = next(
        response for response in constrained_overload_responses if response.get("id") == 20
    )
    assert constrained_overload_definition["result"]["range"]["start"] == {
        "line": 0, "character": 25,
    }

    generic_method_uri = "file:///tmp/vjls-analysis-generic-method.vj"
    generic_method = (
        "struct Box {}\n"
        "impl Box { func convert<T>(value: T) -> T { return value; } }\n"
        "func useBox(box: Box) -> string { return box.convert<string>(\"x\"); }\n"
    )
    generic_method_lines = generic_method.splitlines()
    generic_method_call_line = 2
    generic_method_definition_line = 1
    generic_method_messages = [
        {"jsonrpc": "2.0", "id": 20, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": generic_method_uri, "version": 1, "text": generic_method,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 21,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": generic_method_uri}, "position": {
                "line": generic_method_call_line,
                "character": generic_method_lines[generic_method_call_line].index("box.convert") +
                len("box.") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 22, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    generic_method_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in generic_method_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert generic_method_run.returncode == 0, generic_method_run.stderr.decode(errors="replace")
    assert generic_method_run.stderr == b"", generic_method_run.stderr.decode(errors="replace")
    generic_method_responses = read_frames(generic_method_run.stdout)
    generic_method_definition = next(
        response for response in generic_method_responses if response.get("id") == 21
    )
    assert generic_method_definition["result"]["range"]["start"]["line"] == generic_method_definition_line

    applied_method_uri = "file:///tmp/vjls-analysis-applied-method.vj"
    applied_method = (
        "struct Box<T> { value: T }\n"
        "impl<T> Box<T> {\n"
        "    func select(value: T) -> T { return value; }\n"
        "    func select(value: string) -> string { return value; }\n"
        "}\n"
        "func useBox(box: Box<int>) -> int {\n"
        "    let number = box.select(7);\n"
        "    let text = box.select(\"x\");\n"
        "    return number;\n"
        "}\n"
    )
    applied_method_lines = applied_method.splitlines()
    applied_method_messages = [
        {"jsonrpc": "2.0", "id": 23, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": applied_method_uri, "version": 1, "text": applied_method,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 24,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": applied_method_uri}, "position": {
                "line": 6,
                "character": applied_method_lines[6].index("box.select") + len("box.") + 2,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 25,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": applied_method_uri}, "position": {
                "line": 7,
                "character": applied_method_lines[7].index("box.select") + len("box.") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 29, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    applied_method_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in applied_method_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert applied_method_run.returncode == 0, applied_method_run.stderr.decode(errors="replace")
    assert applied_method_run.stderr == b"", applied_method_run.stderr.decode(errors="replace")
    applied_method_responses = read_frames(applied_method_run.stdout)
    applied_method_definition = next(
        response for response in applied_method_responses if response.get("id") == 24
    )
    assert applied_method_definition["result"]["uri"] == applied_method_uri
    assert applied_method_definition["result"]["range"]["start"]["line"] == 2
    applied_string_definition = next(
        response for response in applied_method_responses if response.get("id") == 25
    )
    assert applied_string_definition["result"]["uri"] == applied_method_uri
    assert applied_string_definition["result"]["range"]["start"]["line"] == 3

    nested_applied_uri = "file:///tmp/vjls-analysis-nested-applied.vj"
    nested_applied = (
        "struct List<T> { value: T }\n"
        "struct Box<T> { value: T }\n"
        "impl<T> Box<T> { func select(value: T) -> T { return value; } func select(value: List<T>) -> List<T> { return value; } }\n"
        "func consume(box: Box<int>, item: List<int>) -> List<int> { return box.select(item); }\n"
    )
    nested_applied_lines = nested_applied.splitlines()
    nested_applied_messages = [
        {"jsonrpc": "2.0", "id": 50, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": nested_applied_uri, "version": 1, "text": nested_applied,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 51,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": nested_applied_uri}, "position": {
                "line": 3,
                "character": nested_applied_lines[3].index("box.select") + len("box.") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 52, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    nested_applied_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in nested_applied_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert nested_applied_run.returncode == 0, nested_applied_run.stderr.decode(errors="replace")
    assert nested_applied_run.stderr == b"", nested_applied_run.stderr.decode(errors="replace")
    nested_applied_responses = read_frames(nested_applied_run.stdout)
    nested_applied_diagnostics = next(
        response for response in nested_applied_responses
        if response.get("method") == "textDocument/publishDiagnostics"
    )
    assert [
        diagnostic["message"]
        for diagnostic in nested_applied_diagnostics["params"]["diagnostics"]
    ] == ["No matching function overload"]
    nested_applied_definition = next(
        response for response in nested_applied_responses if response.get("id") == 51
    )
    assert nested_applied_definition["result"]["uri"] == nested_applied_uri
    assert nested_applied_definition["result"]["range"]["start"]["line"] == 2
    assert nested_applied_definition["result"]["range"]["start"]["character"] == 67

    inherited_generic_uri = "file:///tmp/vjls-analysis-inherited-generic.vj"
    inherited_generic = (
        "interface Base<T> { func base(value: T) -> T; }\n"
        "interface Child<T> : Base<[T]> { }\n"
        "func callInherited(child: Child<int>, value: [int]) -> [int] { return child.base(value); }\n"
    )
    inherited_generic_lines = inherited_generic.splitlines()
    inherited_generic_messages = [
        {"jsonrpc": "2.0", "id": 53, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": inherited_generic_uri, "version": 1, "text": inherited_generic,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 54,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": inherited_generic_uri}, "position": {
                "line": 2,
                "character": inherited_generic_lines[2].index("child.base") + len("child.") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 55, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    inherited_generic_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in inherited_generic_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert inherited_generic_run.returncode == 0, inherited_generic_run.stderr.decode(errors="replace")
    assert inherited_generic_run.stderr == b"", inherited_generic_run.stderr.decode(errors="replace")
    inherited_generic_responses = read_frames(inherited_generic_run.stdout)
    inherited_generic_diagnostics = next(
        response for response in inherited_generic_responses
        if response.get("method") == "textDocument/publishDiagnostics"
    )
    assert inherited_generic_diagnostics["params"]["diagnostics"] == []
    inherited_generic_definition = next(
        response for response in inherited_generic_responses if response.get("id") == 54
    )
    assert inherited_generic_definition["result"]["uri"] == inherited_generic_uri
    assert inherited_generic_definition["result"]["range"]["start"]["line"] == 0

    generic_interface_uri = "file:///tmp/vjls-analysis-generic-interface.vj"
    generic_interface = (
        "interface Mapper<T> { func map(value: T) -> T; }\n"
        "func useMapper(mapper: Mapper<int>) -> int { return mapper.map(7); }\n"
    )
    generic_interface_lines = generic_interface.splitlines()
    generic_interface_messages = [
        {"jsonrpc": "2.0", "id": 34, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": generic_interface_uri, "version": 1, "text": generic_interface,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 35,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": generic_interface_uri}, "position": {
                "line": 1,
                "character": generic_interface_lines[1].index("mapper.map") + len("mapper.") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 36, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    generic_interface_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in generic_interface_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert generic_interface_run.returncode == 0, generic_interface_run.stderr.decode(errors="replace")
    assert generic_interface_run.stderr == b"", generic_interface_run.stderr.decode(errors="replace")
    generic_interface_responses = read_frames(generic_interface_run.stdout)
    generic_interface_definition = next(
        response for response in generic_interface_responses if response.get("id") == 35
    )
    assert generic_interface_definition["result"]["uri"] == generic_interface_uri
    assert generic_interface_definition["result"]["range"]["start"]["line"] == 0

    inherited_interface_uri = "file:///tmp/vjls-analysis-inherited-interface.vj"
    inherited_interface = (
        "interface Parent { func speak() -> string; }\n"
        "interface Child : Parent { }\n"
        "struct Dog { name: string }\n"
        "impl Child for Dog { func speak() -> string { return \"woof\"; } }\n"
        "func callSpeaker(speaker: Child) -> string { return speaker.speak(); }\n"
    )
    inherited_interface_lines = inherited_interface.splitlines()
    inherited_interface_messages = [
        {"jsonrpc": "2.0", "id": 26, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": inherited_interface_uri, "version": 1, "text": inherited_interface,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 27,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": inherited_interface_uri}, "position": {
                "line": 4,
                "character": inherited_interface_lines[4].index("speaker.speak") + len("speaker.") + 2,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 28,
            "method": "textDocument/implementation",
            "params": {"textDocument": {"uri": inherited_interface_uri}, "position": {
                "line": 0,
                "character": inherited_interface_lines[0].index("speak") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 29, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    inherited_interface_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in inherited_interface_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert inherited_interface_run.returncode == 0, inherited_interface_run.stderr.decode(errors="replace")
    assert inherited_interface_run.stderr == b"", inherited_interface_run.stderr.decode(errors="replace")
    inherited_interface_responses = read_frames(inherited_interface_run.stdout)
    inherited_interface_definition = next(
        response for response in inherited_interface_responses if response.get("id") == 27
    )
    assert inherited_interface_definition["result"]["uri"] == inherited_interface_uri
    assert inherited_interface_definition["result"]["range"]["start"]["line"] == 0
    inherited_interface_implementations = next(
        response for response in inherited_interface_responses if response.get("id") == 28
    )
    assert inherited_interface_implementations["result"][0]["uri"] == inherited_interface_uri
    assert inherited_interface_implementations["result"][0]["range"]["start"]["line"] == 3

    ambiguous_interface_uri = "file:///tmp/vjls-analysis-ambiguous-interface.vj"
    ambiguous_interface = (
        "interface Left { func ping() -> int; }\n"
        "interface Right { func ping() -> string; }\n"
        "interface Combined : Left, Right { }\n"
        "func callCombined(value: Combined) { return value.ping(); }\n"
    )
    ambiguous_interface_lines = ambiguous_interface.splitlines()
    ambiguous_interface_messages = [
        {"jsonrpc": "2.0", "id": 60, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": ambiguous_interface_uri, "version": 1, "text": ambiguous_interface,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 61,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": ambiguous_interface_uri}, "position": {
                "line": 3,
                "character": ambiguous_interface_lines[3].index("value.ping") + len("value.") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 62, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    ambiguous_interface_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in ambiguous_interface_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert ambiguous_interface_run.returncode == 0, ambiguous_interface_run.stderr.decode(errors="replace")
    assert ambiguous_interface_run.stderr == b"", ambiguous_interface_run.stderr.decode(errors="replace")
    ambiguous_interface_responses = read_frames(ambiguous_interface_run.stdout)
    ambiguous_interface_diagnostics = next(
        response for response in ambiguous_interface_responses
        if response.get("method") == "textDocument/publishDiagnostics"
    )
    assert any(
        diagnostic.get("code") == "semantic-error" and
        "ambiguous inherited method 'ping'" in diagnostic.get("message", "")
        for diagnostic in ambiguous_interface_diagnostics["params"]["diagnostics"]
    )
    ambiguous_interface_definition = next(
        response for response in ambiguous_interface_responses if response.get("id") == 61
    )
    assert ambiguous_interface_definition["result"] is None

    parent_interface_uri = "file:///tmp/vjls-analysis-parent-interface.vj"
    child_interface_uri = "file:///tmp/vjls-analysis-child-interface.vj"
    cross_inherited_consumer_uri = "file:///tmp/vjls-analysis-cross-inherited-consumer.vj"
    parent_interface = "export interface Parent { func speak() -> string; }\n"
    child_interface = (
        'import { Parent } from "./vjls-analysis-parent-interface";\n'
        "export interface Child : Parent { }\n"
    )
    cross_inherited_consumer = (
        'import { Child } from "./vjls-analysis-child-interface";\n'
        "func callSpeaker(speaker: Child) -> string { return speaker.speak(); }\n"
    )
    cross_inherited_lines = cross_inherited_consumer.splitlines()
    cross_inherited_messages = [
        {"jsonrpc": "2.0", "id": 40, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": parent_interface_uri, "version": 1, "text": parent_interface,
            }},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": child_interface_uri, "version": 1, "text": child_interface,
            }},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": cross_inherited_consumer_uri, "version": 1,
                "text": cross_inherited_consumer,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 41,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": cross_inherited_consumer_uri}, "position": {
                "line": 1,
                "character": cross_inherited_lines[1].index("speaker.speak") + len("speaker.") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 42, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    cross_inherited_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in cross_inherited_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert cross_inherited_run.returncode == 0, cross_inherited_run.stderr.decode(errors="replace")
    assert cross_inherited_run.stderr == b"", cross_inherited_run.stderr.decode(errors="replace")
    cross_inherited_responses = read_frames(cross_inherited_run.stdout)
    cross_inherited_definition = next(
        response for response in cross_inherited_responses if response.get("id") == 41
    )
    assert cross_inherited_definition["result"]["uri"] == parent_interface_uri
    assert cross_inherited_definition["result"]["range"]["start"]["line"] == 0

    interface_uri = "file:///tmp/vjls-analysis-interface.vj"
    interface_consumer_uri = "file:///tmp/vjls-analysis-interface-consumer.vj"
    interface_source = (
        "export interface Speaker {\n"
        "    func speak() -> string;\n"
        "}\n"
    )
    interface_consumer = (
        'import { Speaker } from "./vjls-analysis-interface";\n'
        "struct Dog { name: string }\n"
        "impl Speaker for Dog {\n"
        "    func speak() -> string { return \"woof\"; }\n"
        "}\n"
        "func callSpeaker(speaker: Speaker) -> string { return speaker.speak(); }\n"
    )
    interface_consumer_lines = interface_consumer.splitlines()
    interface_call_line = next(
        i for i, line in enumerate(interface_consumer_lines) if "speaker.speak" in line
    )
    interface_method_line = 1
    interface_impl_line = next(
        i for i, line in enumerate(interface_consumer_lines) if 'return "woof"' in line
    )
    cross_dynamic_messages = [
        {"jsonrpc": "2.0", "id": 30, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": interface_uri, "version": 1, "text": interface_source,
            }},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": interface_consumer_uri, "version": 1, "text": interface_consumer,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 31,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": interface_consumer_uri}, "position": {
                "line": interface_call_line,
                "character": interface_consumer_lines[interface_call_line].index(
                    "speaker.speak"
                ) + len("speaker.") + 2,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 32,
            "method": "textDocument/implementation",
            "params": {"textDocument": {"uri": interface_uri}, "position": {
                "line": interface_method_line,
                "character": interface_source.splitlines()[interface_method_line].index("speak") + 2,
            }},
        },
        {"jsonrpc": "2.0", "id": 33, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    cross_dynamic_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in cross_dynamic_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert cross_dynamic_run.returncode == 0, cross_dynamic_run.stderr.decode(errors="replace")
    assert cross_dynamic_run.stderr == b"", cross_dynamic_run.stderr.decode(errors="replace")
    cross_dynamic_responses = read_frames(cross_dynamic_run.stdout)
    cross_definition = next(response for response in cross_dynamic_responses if response.get("id") == 31)
    assert cross_definition["result"]["uri"] == interface_uri
    assert cross_definition["result"]["range"]["start"]["line"] == interface_method_line
    cross_implementations = next(
        response for response in cross_dynamic_responses if response.get("id") == 32
    )
    assert cross_implementations["result"][0]["uri"] == interface_consumer_uri
    assert cross_implementations["result"][0]["range"]["start"]["line"] == interface_impl_line
    print("vjls native analysis contract: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
