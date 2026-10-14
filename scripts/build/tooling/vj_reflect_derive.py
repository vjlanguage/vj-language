#!/usr/bin/env python3
"""Generate reflection-independent serializers and schema helpers for VJ structs.

This is an explicit build-time derive step. It reads declarations from the
source being compiled and emits ordinary VJ functions; the generated code does
not query ``std.reflect`` or depend on retained metadata at runtime.
"""

from __future__ import annotations

import argparse
import pathlib
import re


IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
FIELD = re.compile(r"^\s*(?:pub\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*:\s*([^,]+?)\s*[,;]?\s*$")
VARIANT = re.compile(r"^\s*([A-Za-z_][A-Za-z0-9_]*)(?:\s*\((.*)\))?\s*[,;]?\s*$")


def mask_comments_and_strings(source: str) -> str:
    result = list(source)
    index = 0
    while index < len(source):
        if source.startswith("//", index):
            end = source.find("\n", index)
            end = len(source) if end < 0 else end
            for pos in range(index, end):
                result[pos] = " "
            index = end
            continue
        if source.startswith("/*", index):
            end = source.find("*/", index + 2)
            end = len(source) if end < 0 else end + 2
            for pos in range(index, end):
                if result[pos] != "\n":
                    result[pos] = " "
            index = end
            continue
        if source[index] in "\"'`":
            quote = source[index]
            index += 1
            while index < len(source):
                if source[index] == "\\":
                    result[index] = " "
                    if index + 1 < len(source):
                        result[index + 1] = " "
                    index += 2
                    continue
                if source[index] == quote:
                    index += 1
                    break
                if result[index] != "\n":
                    result[index] = " "
                index += 1
            continue
        index += 1
    return "".join(result)


def matching_brace(masked: str, opening: int) -> int:
    depth = 0
    for index in range(opening, len(masked)):
        if masked[index] == "{":
            depth += 1
        elif masked[index] == "}":
            depth -= 1
            if depth == 0:
                return index
    raise ValueError("unterminated struct body")


def parse_structs(source: str) -> list[tuple[str, list[tuple[str, str]]]]:
    masked = mask_comments_and_strings(source)
    structs = []
    for match in re.finditer(r"\bstruct\s+([A-Za-z_][A-Za-z0-9_]*)", masked):
        name = match.group(1)
        cursor = match.end()
        while cursor < len(masked) and masked[cursor].isspace():
            cursor += 1
        if cursor < len(masked) and masked[cursor] == "<":
            raise ValueError(f"generic struct '{name}' is not supported by this derive version")
        opening = masked.find("{", cursor)
        if opening < 0:
            raise ValueError(f"struct '{name}' has no body")
        closing = matching_brace(masked, opening)
        fields = []
        body_source = list(source[opening + 1:closing])
        method_matches = list(re.finditer(r"\b(?:pub\s+)?func\b", masked[opening + 1:closing]))
        for method in method_matches:
            method_opening = masked.find("{", opening + 1 + method.end(), closing)
            if method_opening < 0:
                raise ValueError(f"method in struct '{name}' has no body")
            method_closing = matching_brace(masked, method_opening)
            for position in range(method.start(), method_closing - opening):
                if body_source[position] != "\n":
                    body_source[position] = " "
        for line in "".join(body_source).splitlines():
            candidate = line.strip()
            if not candidate or candidate.startswith("//") or candidate.startswith("/*"):
                continue
            parsed = FIELD.match(line)
            if parsed:
                fields.append((parsed.group(1), parsed.group(2).strip()))
            elif candidate.startswith("pub func ") or candidate.startswith("func "):
                continue
            elif candidate in {"}"}:
                continue
            else:
                raise ValueError(f"unsupported struct member in '{name}': {candidate}")
        if not fields:
            raise ValueError(f"struct '{name}' has no derivable fields")
        structs.append((name, fields))
    return structs


def parse_enums(source: str) -> list[tuple[str, list[tuple[str, str]]]]:
    masked = mask_comments_and_strings(source)
    enums = []
    for match in re.finditer(r"\benum\s+([A-Za-z_][A-Za-z0-9_]*)", masked):
        name = match.group(1)
        opening = masked.find("{", match.end())
        if opening < 0:
            raise ValueError(f"enum '{name}' has no body")
        closing = matching_brace(masked, opening)
        variants = []
        for line in source[opening + 1:closing].splitlines():
            candidate = line.strip()
            if not candidate or candidate.startswith("//") or candidate.startswith("/*"):
                continue
            parsed = VARIANT.match(line)
            if not parsed:
                raise ValueError(f"unsupported enum variant in '{name}': {candidate}")
            variants.append((parsed.group(1), (parsed.group(2) or "").strip()))
        if not variants:
            raise ValueError(f"enum '{name}' has no derivable variants")
        enums.append((name, variants))
    return enums


def lower_camel(name: str) -> str:
    return name[:1].lower() + name[1:]


def quote_vj(value: str) -> str:
    escaped = value.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
    return f'"{escaped}"'


def schema_descriptor(vj_type: str) -> str:
    normalized = vj_type.strip()
    nullable = normalized.endswith("?")
    if nullable:
        normalized = normalized[:-1].strip()
    if normalized == "int":
        descriptor = '{"type":"integer"}'
    elif normalized == "float":
        descriptor = '{"type":"number"}'
    elif normalized == "bool":
        descriptor = '{"type":"boolean"}'
    elif normalized == "string":
        descriptor = '{"type":"string"}'
    elif normalized.startswith("[") and normalized.endswith("]"):
        descriptor = '{"type":"array","items":' + schema_descriptor(normalized[1:-1]) + '}'
    elif normalized.startswith("map<") and normalized.endswith(">"):
        descriptor = '{"type":"object","additionalProperties":' + schema_descriptor(normalized[4:-1]) + '}'
    elif normalized in {"any", "object", "unknown"}:
        descriptor = '{"type":"object"}'
    else:
        descriptor = '{"type":"object","x-vj-type":' + quote_vj(normalized) + '}'
    if nullable:
        descriptor = descriptor[:-1] + ',"nullable":true}'
    return descriptor


def generated_source(source: str, structs: list[tuple[str, list[tuple[str, str]]]],
                     enums: list[tuple[str, list[tuple[str, str]]]]) -> str:
    blocks = [
        "// GENERATED BY scripts/build/tooling/vj_reflect_derive.py; DO NOT EDIT.",
        "// These functions are source-level code and do not require runtime metadata.",
    ]
    if not re.search(r'import\s+json\s+from\s+"std\.json"\s*;', source):
        blocks.append('import json from "std.json";')
    blocks.append("")
    for type_name, fields in structs:
        prefix = lower_camel(type_name)
        json_terms = [quote_vj("{")]
        debug_terms = [quote_vj(type_name + "{")]
        for index, (field, _) in enumerate(fields):
            json_terms.extend([quote_vj('"' + field + '\":'),
                               f"json.stringifyValue(value.{field})"])
            debug_terms.extend([quote_vj(field + "="), f"json.stringifyValue(value.{field})"])
            if index + 1 < len(fields):
                json_terms.append(quote_vj(","))
                debug_terms.append(quote_vj(", "))
        json_terms.append(quote_vj("}"))
        debug_terms.append(quote_vj("}"))
        json_expr = " + ".join(json_terms)
        debug_expr = " + ".join(debug_terms)
        schema_fields = ",".join(
            f'"{field}":{schema_descriptor(field_type)}'
            for field, field_type in fields
        )
        schema = '{"type":"object","properties":{' + schema_fields + '}}'
        blocks.extend([
            f"export func {prefix}ToJson(value: {type_name}) -> string {{",
            f"    return {json_expr}",
            "}",
            "",
            f"export func {prefix}Schema() -> string {{",
            f"    return {quote_vj(schema)}",
            "}",
            "",
            f"export func {prefix}ToDebug(value: {type_name}) -> string {{",
            f"    return {debug_expr}",
            "}",
            "",
        ])
    for type_name, variants in enums:
        prefix = lower_camel(type_name)
        variant_schema = ",".join(
            '{"const":' + quote_vj(variant) +
            (',"x-vj-payload":' + quote_vj(payload) if payload else "") + "}"
            for variant, payload in variants
        )
        schema = '{"oneOf":[' + variant_schema + '],"x-vj-type":' + quote_vj(type_name) + '}'
        blocks.extend([
            f"export func {prefix}ToJson(value: {type_name}) -> string {{",
            "    return json.stringifyValue(value)",
            "}",
            "",
            f"export func {prefix}Schema() -> string {{",
            f"    return {quote_vj(schema)}",
            "}",
            "",
            f"export func {prefix}ToDebug(value: {type_name}) -> string {{",
            "    return json.stringifyValue(value)",
            "}",
            "",
        ])
    return source.rstrip() + "\n\n" + "\n".join(blocks)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=pathlib.Path)
    parser.add_argument("-o", "--output", required=True, type=pathlib.Path)
    args = parser.parse_args()
    source = args.source.read_text(encoding="utf-8")
    structs = parse_structs(source)
    enums = parse_enums(source)
    if not structs and not enums:
        raise ValueError("no derivable struct or enum declarations found")
    args.output.write_text(generated_source(source, structs, enums), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
