#!/usr/bin/env python3
"""Compare core LSP responses from native vjls and the TS compatibility server."""

from __future__ import annotations

import json
import sys
from pathlib import Path
from typing import Any

from check_vjls_ts_native_rich_parity import (
    CORPUS,
    ROOT,
    comparable,
    position,
    result,
    run_server,
)


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: check_vjls_ts_native_core_parity.py <vjls>")

    feature_path = CORPUS / "editorFeatures.vj"
    valid_path = CORPUS / "validModule.vj"
    cross_module_path = CORPUS / "crossDocumentGenericModule.vj"
    cross_consumer_path = CORPUS / "crossDocumentGenericConsumer.vj"
    reexport_origin_path = CORPUS / "reexportGenericOrigin.vj"
    reexport_barrel_path = CORPUS / "reexportGenericBarrel.vj"
    reexport_second_barrel_path = CORPUS / "reexportGenericSecondBarrel.vj"
    reexport_consumer_path = CORPUS / "reexportGenericConsumer.vj"
    namespace_origin_path = CORPUS / "namespaceExportOrigin.vj"
    namespace_barrel_path = CORPUS / "namespaceExportBarrel.vj"
    namespace_consumer_path = CORPUS / "namespaceExportConsumer.vj"
    dynamic_uri = "file:///tmp/vjls-ts-native-dynamic-object.vj"
    dynamic_source = (
        "func readDynamic() -> object {\n"
        "    let value = { field: 1 };\n"
        "    let result = value.field;\n"
        "    return result;\n"
        "}\n"
    )
    indexed_uri = "file:///tmp/vjls-ts-native-indexed-applied.vj"
    indexed_source = (
        "struct IndexedLeaf<T> { value: T, }\n"
        "func readIndexed(values: [IndexedLeaf<int>]) -> int {\n"
        "    let result = values[0].value;\n"
        "    return result;\n"
        "}\n"
    )
    nullable_uri = "file:///tmp/vjls-ts-native-nullable-applied.vj"
    nullable_source = (
        "struct NullableLeaf<T> { value: T, }\n"
        "func readNullable(value: NullableLeaf<int>?) -> int? {\n"
        "    let completionProbe = value.value;\n"
        "    let result = value?.value;\n"
        "    return result;\n"
        "}\n"
    )
    nested_nullable_uri = "file:///tmp/vjls-ts-native-nested-nullable-applied.vj"
    nested_nullable_source = (
        "struct NestedNullableInner<T> { value: T, }\n"
        "struct NestedNullableOuter<T> { inner: NestedNullableInner<T>?, }\n"
        "func readNestedNullable(value: NestedNullableOuter<int>?) -> int? {\n"
        "    let completionProbe = value.inner.value;\n"
        "    let result = value?.inner?.value;\n"
        "    return result;\n"
        "}\n"
    )
    union_uri = "file:///tmp/vjls-ts-native-union-applied.vj"
    union_source = (
        "struct UnionLeaf<T> { value: T, }\n"
        "struct UnionOther { value: int, }\n"
        "func readUnion(value: UnionLeaf<int> | UnionOther) -> int {\n"
        "    let completionProbe = value.value;\n"
        "    let result = value.value;\n"
        "    return result;\n"
        "}\n"
    )
    heterogeneous_union_uri = "file:///tmp/vjls-ts-native-heterogeneous-union.vj"
    heterogeneous_union_source = (
        "struct HeteroLeaf<T> { value: T, }\n"
        "func readHetero(value: HeteroLeaf<int> | HeteroLeaf<string>) -> int | string {\n"
        "    let completionProbe = value.value;\n"
        "    let result = value.value;\n"
        "    return result;\n"
        "}\n"
    )
    disjoint_union_uri = "file:///tmp/vjls-ts-native-disjoint-union.vj"
    disjoint_union_source = (
        "struct DisjointLeft<T> { left: T, }\n"
        "struct DisjointRight<T> { right: T, }\n"
        "func readDisjoint(value: DisjointLeft<int> | DisjointRight<string>) -> int | string {\n"
        "    let completionProbe = value.left;\n"
        "    return 0;\n"
        "}\n"
    )
    discriminant_uri = "file:///tmp/vjls-ts-native-discriminant-union-narrowing.vj"
    discriminant_source = (
        "struct DisjointLeft<T> { left: T, }\n"
        "struct DisjointRight<T> { right: T, }\n"
        "func readNarrowed(value: DisjointLeft<int> | DisjointRight<string>) -> int {\n"
        "    return match value {\n"
        "        DisjointLeft(narrowed) => {\n"
        "            let completionProbe = narrowed.left;\n"
        "            let result = narrowed.left;\n"
        "            result\n"
        "        },\n"
        "        DisjointRight(other) => 0,\n"
        "        _ => 0,\n"
        "    };\n"
        "}\n"
    )
    subject_narrow_uri = "file:///tmp/vjls-ts-native-subject-union-narrowing.vj"
    subject_narrow_source = (
        "struct DisjointLeft<T> { left: T, }\n"
        "struct DisjointRight<T> { right: T, }\n"
        "func readSubject(value: DisjointLeft<int> | DisjointRight<string>) -> int {\n"
        "    return match value {\n"
        "        DisjointLeft(narrowed) => {\n"
        "            let completionProbe = value.left;\n"
        "            let result = value.left;\n"
        "            result\n"
        "        },\n"
        "        DisjointRight(other) => 0,\n"
        "        _ => 0,\n"
        "    };\n"
        "}\n"
    )
    guarded_subject_uri = "file:///tmp/vjls-ts-native-guarded-subject-union-narrowing.vj"
    guarded_subject_source = (
        "struct DisjointLeft<T> { left: T, }\n"
        "struct DisjointRight<T> { right: T, }\n"
        "func readGuarded(value: DisjointLeft<int> | DisjointRight<string>) -> int {\n"
        "    return match value {\n"
        "        DisjointLeft(narrowed) if true => {\n"
        "            let completionProbe = value.left;\n"
        "            let result = value.left;\n"
        "            result\n"
        "        },\n"
        "        DisjointRight(other) => 0,\n"
        "        _ => 0,\n"
        "    };\n"
        "}\n"
    )
    null_narrow_uri = "file:///tmp/vjls-ts-native-null-check-narrowing.vj"
    null_narrow_source = (
        "func readNarrowed(value: int?) -> int {\n"
        "    if value != null {\n"
        "        let result = value;\n"
        "        return result;\n"
        "    }\n"
        "    return 0;\n"
        "}\n"
    )
    null_path_narrow_uri = "file:///tmp/vjls-ts-native-null-check-path-narrowing.vj"
    null_path_narrow_source = (
        "struct NullableHolder {\n"
        "    value: int?,\n"
        "}\n"
        "func readHolder(holder: NullableHolder) -> int {\n"
        "    if holder.value != null {\n"
        "        let result = holder.value;\n"
        "        return result;\n"
        "    }\n"
        "    return 0;\n"
        "}\n"
    )
    tagged_common_uri = "file:///tmp/vjls-ts-native-tagged-union-common-field.vj"
    tagged_common_source = (
        "struct TaggedLeft { tag: string, left: int, }\n"
        "struct TaggedRight { tag: string, right: string, }\n"
        "func readTag(value: TaggedLeft | TaggedRight) -> string {\n"
        "    let completionProbe = value.tag;\n"
        "    let result = value.tag;\n"
        "    return result;\n"
        "}\n"
    )
    tag_comparison_uri = "file:///tmp/vjls-ts-native-tag-comparison-if-narrowing.vj"
    tag_comparison_source = (
        "struct TaggedLeft { tag: int, left: int, }\n"
        "struct TaggedRight { tag: int, right: string, }\n"
        "func readLeft(value: TaggedLeft | TaggedRight) -> int {\n"
        "    if value.tag == 0 {\n"
        "        let completionProbe = value.left;\n"
        "        let result = value.left;\n"
        "        return result;\n"
        "    }\n"
        "    return 0;\n"
        "}\n"
    )
    local_applied_uri = "file:///tmp/vjls-ts-native-local-applied-generic-binding.vj"
    local_applied_source = (
        "struct BoxT<T> { value: T, }\n"
        "impl<T> BoxT<T> {\n"
        "    func wrap() -> BoxT<T> { return self; }\n"
        "    func get() -> T { return self.value; }\n"
        "}\n"
        "func main() {\n"
        "    let box: BoxT<int> = BoxT { value: 1 };\n"
        "    let result = box.get();\n"
        "    let wrapped = box.wrap();\n"
        "}\n"
    )
    nested_literal_uri = "file:///tmp/vjls-ts-native-nested-struct-literal-applied.vj"
    nested_literal_source = (
        "struct Leaf<T> { value: T, }\n"
        "struct BoxT<T> { value: T, }\n"
        "func main() {\n"
        "    let openBox = BoxT { value: { field: 1 } };\n"
        "    let openPayload = openBox.value;\n"
        "    let box = BoxT { value: Leaf { value: 1 } };\n"
        "    let payload = box.value;\n"
        "    let result = payload.value;\n"
        "}\n"
    )
    object_cast_uri = "file:///tmp/vjls-ts-native-object-as-cast-narrowing.vj"
    object_cast_source = (
        "struct Leaf { value: int, }\n"
        "func readLeaf(bag: object) -> int {\n"
        "    let leaf = bag as Leaf;\n"
        "    let result = leaf.value;\n"
        "    return result;\n"
        "}\n"
        "func readOptionalField(value: object?) -> unknown? {\n"
        "    let result = value?.field;\n"
        "    return result;\n"
        "}\n"
    )
    inline_method_uri = "file:///tmp/vjls-ts-native-inline-method-return.vj"
    inline_method_source = (
        "struct Counter {\n"
        "    n: int,\n"
        "    func bump(self: Counter) -> int { return self.n + 1 }\n"
        "}\n"
        "func readBump(bag: object) -> int {\n"
        "    let counter = bag as Counter;\n"
        "    let result = counter.bump();\n"
        "    return result;\n"
        "}\n"
    )
    incomplete_member_uri = "file:///tmp/vjls-ts-native-incomplete-member-after-cast.vj"
    incomplete_member_source = (
        "struct CastLeaf {\n"
        "    value: int\n"
        "    name: string\n"
        "    func bump(self: CastLeaf) -> int { return self.value }\n"
        "}\n"
        "func main(bag: object) {\n"
        "    let leaf = bag as CastLeaf;\n"
        "    leaf.\n"
        "}\n"
    )
    optional_incomplete_uri = "file:///tmp/vjls-ts-native-optional-incomplete-member.vj"
    optional_incomplete_source = (
        "struct OptLeaf {\n"
        "    value: int\n"
        "    name: string\n"
        "}\n"
        "func main(leaf: OptLeaf?) {\n"
        "    leaf?.\n"
        "}\n"
    )
    bare_self_recover_uri = "file:///tmp/vjls-ts-native-bare-self-struct-recover.vj"
    bare_self_recover_source = (
        "struct BareSelfLeaf {\n"
        "    value: int\n"
        "    func bump(self) -> int { return self.value }\n"
        "    name: string\n"
        "}\n"
        "func main() {\n"
        "    let leaf: BareSelfLeaf = BareSelfLeaf { value: 1, name: \"x\" }\n"
        "    leaf.\n"
        "}\n"
    )
    dynamic_call_uri = "file:///tmp/vjls-ts-native-dynamic-callee-call.vj"
    dynamic_call_source = (
        "func readDynamicCall(callback: any) -> unknown {\n"
        "    let result = callback(1);\n"
        "    return result;\n"
        "}\n"
    )
    applied_return_uri = "file:///tmp/vjls-ts-native-applied-method-return-detail.vj"
    applied_return_source = (
        "struct BoxT<T> { value: T }\n"
        "impl<T> BoxT<T> {\n"
        "    func get(self: BoxT<T>) -> T { return self.value }\n"
        "    func map(self: BoxT<T>, extra: int) -> BoxT<T> { return self }\n"
        "}\n"
        "func main() {\n"
        "    let box: BoxT<int> = BoxT { value: 1 }\n"
        "    let y = box.map(2)\n"
        "    y.\n"
        "}\n"
    )
    keyword_param_uri = "file:///tmp/vjls-ts-native-keyword-param-name.vj"
    keyword_param_source = (
        "func read(fn: any) -> unknown {\n"
        "    return fn;\n"
        "}\n"
    )
    nested_fold_uri = "file:///tmp/vjls-ts-native-nested-if-folding.vj"
    nested_fold_source = (
        "func main() {\n"
        "    if true {\n"
        "        let x = 1\n"
        "    }\n"
        "}\n"
    )
    comment_fold_uri = "file:///tmp/vjls-ts-native-comment-folding.vj"
    comment_fold_source = (
        "/// one\n"
        "/// two\n"
        "/// three\n"
        "func main() {\n"
        "    let x = 1\n"
        "}\n"
        "/* block\n"
        "   comment */\n"
    )
    match_fold_uri = "file:///tmp/vjls-ts-native-match-folding.vj"
    match_fold_source = (
        "func main(value: int) {\n"
        "    match value {\n"
        "        1 => { let x = 1 }\n"
        "        _ => { let y = 2 }\n"
        "    }\n"
        "}\n"
    )
    format_uri = "file:///tmp/vjls-ts-native-formatting.vj"
    format_source = "func main(){let x=1;}\n"
    interface_impl_uri = "file:///tmp/vjls-ts-native-interface-implementation.vj"
    interface_impl_source = (
        "interface I { func x(self: I) -> int; }\n"
        "struct Leaf { value: int }\n"
        "impl I for Leaf {\n"
        "    func x(self: Leaf) -> int { return self.value }\n"
        "}\n"
    )
    semantic_slice_uri = "file:///tmp/vjls-ts-native-semantic-token-slice.vj"
    semantic_slice_source = (
        "func add(a: int, b: int) -> int {\n"
        "    return a + b;\n"
        "}\n"
    )
    generic_member_path = CORPUS / "nestedAppliedGenericMembers.vj"
    multi_applied_path = CORPUS / "multiAppliedGenericReceiver.vj"
    call_uri = "file:///tmp/vjls-ts-native-call-hierarchy.vj"
    call_source = "func leaf() -> int {\n    return 1;\n}\nfunc root() -> int {\n    return leaf();\n}\n"
    constrained_uri = "file:///tmp/vjls-ts-native-constrained-generic.vj"
    constrained_source = (
        "interface Speaker { func speak() -> string; }\n"
        "interface Named { func name() -> string; }\n"
        "func callSpeaker<T: Speaker + Named>(value: T) -> string { "
        "return value.speak() + value.name(); }\n"
    )
    constrained_overload_uri = "file:///tmp/vjls-ts-native-constrained-overload.vj"
    constrained_overload_source = (
        "interface Numeric { func select(value: int, extra: int) -> string; }\n"
        "interface Textual { func select(value: string, extra: string) -> string; }\n"
        "func choose<T: Textual + Numeric>(value: T) -> string { return value.select(1, 2); }\n"
    )
    ambiguous_uri = "file:///tmp/vjls-ts-native-ambiguous-constraint.vj"
    ambiguous_source = (
        "interface Left { func ping(value: int) -> int; }\n"
        "interface Right { func ping(value: int) -> int; }\n"
        "func choose<T: Left + Right>(value: T) -> int { return value.ping(1); }\n"
    )
    function_return_uri = "file:///tmp/vjls-ts-native-function-return-applied.vj"
    function_return_source = (
        "struct Leaf<T> { value: T, }\n"
        "struct Middle<T> { leaf: T, }\n"
        "struct Outer<T> { middle: T, }\n"
        "impl<T> Leaf<T> { func convert<U>(value: U) -> U { return value; } }\n"
        "func makeOuter() -> Outer<Middle<Leaf<int>>> { return null; }\n"
        "func readValue() -> int {\n"
        "    let value = makeOuter();\n"
        "    return value.middle.leaf.value;\n"
        "}\n"
    )
    direct_return_uri = "file:///tmp/vjls-ts-native-direct-return-applied.vj"
    direct_return_source = function_return_source.replace(
        "    let value = makeOuter();\n    return value.middle.leaf.value;",
        "    return makeOuter().middle.leaf.value;"
    )
    argument_return_uri = "file:///tmp/vjls-ts-native-argument-return-applied.vj"
    argument_return_source = direct_return_source.replace(
        "func makeOuter() -> Outer<Middle<Leaf<int>>> { return null; }",
        "func makeOuter(seed: int) -> Outer<Middle<Leaf<int>>> { return null; }"
    ).replace(
        "makeOuter().middle.leaf.value",
        "makeOuter(1).middle.leaf.convert<string>(\"ok\")"
    )
    interface_return_uri = "file:///tmp/vjls-ts-native-interface-return.vj"
    interface_return_source = (
        "interface Speaker { func speak() -> string; }\n"
        "struct Dog { name: string, }\n"
        "impl Speaker for Dog { func speak() -> string { return \"woof\"; } }\n"
        "func makeSpeaker() -> Speaker { return null; }\n"
        "func readValue() -> string { return makeSpeaker().speak(); }\n"
    )
    generic_interface_return_uri = "file:///tmp/vjls-ts-native-generic-interface-return.vj"
    generic_interface_return_source = (
        "interface Box<T> { func get() -> T; }\n"
        "struct Dog { name: string, }\n"
        "func makeBox() -> Box<Dog> { return null; }\n"
        "func readValue() -> Dog { return makeBox().get(); }\n"
    )
    applied_method_uri = "file:///tmp/vjls-ts-native-applied-method.vj"
    applied_method_source = (
        "struct AppliedBox<T> { value: T, }\n"
        "impl<T> AppliedBox<T> { func get() -> T { return value; } }\n"
        "func read(box: AppliedBox<int>) -> int { return box.get(); }\n"
    )
    feature_uri = feature_path.as_uri()
    valid_uri = valid_path.as_uri()
    cross_module_uri = cross_module_path.as_uri()
    cross_consumer_uri = cross_consumer_path.as_uri()
    reexport_origin_uri = reexport_origin_path.as_uri()
    reexport_barrel_uri = reexport_barrel_path.as_uri()
    reexport_second_barrel_uri = reexport_second_barrel_path.as_uri()
    reexport_consumer_uri = reexport_consumer_path.as_uri()
    namespace_origin_uri = namespace_origin_path.as_uri()
    namespace_barrel_uri = namespace_barrel_path.as_uri()
    namespace_consumer_uri = namespace_consumer_path.as_uri()
    generic_member_uri = generic_member_path.as_uri()
    multi_applied_uri = multi_applied_path.as_uri()
    feature_source = feature_path.read_text(encoding="utf-8")
    valid_source = valid_path.read_text(encoding="utf-8")
    cross_module_source = cross_module_path.read_text(encoding="utf-8")
    cross_consumer_source = cross_consumer_path.read_text(encoding="utf-8")
    reexport_origin_source = reexport_origin_path.read_text(encoding="utf-8")
    reexport_barrel_source = reexport_barrel_path.read_text(encoding="utf-8")
    reexport_second_barrel_source = reexport_second_barrel_path.read_text(encoding="utf-8")
    reexport_consumer_source = reexport_consumer_path.read_text(encoding="utf-8")
    namespace_origin_source = namespace_origin_path.read_text(encoding="utf-8")
    namespace_barrel_source = namespace_barrel_path.read_text(encoding="utf-8")
    namespace_consumer_source = namespace_consumer_path.read_text(encoding="utf-8")
    generic_member_source = generic_member_path.read_text(encoding="utf-8")
    multi_applied_source = multi_applied_path.read_text(encoding="utf-8")
    function_return_completion = position(function_return_source, "value.middle.leaf.value")
    function_return_completion["character"] += len("value.middle.leaf.")
    direct_return_completion = position(direct_return_source, "makeOuter().middle.leaf.value")
    direct_return_completion["character"] += len("makeOuter().middle.leaf.")
    argument_return_completion = position(argument_return_source, "makeOuter(1).middle.leaf.")
    argument_return_completion["character"] += len("makeOuter(1).middle.leaf.")
    argument_return_definition = position(argument_return_source, "makeOuter(1).middle.leaf.convert")
    argument_return_definition["character"] += len("makeOuter(1).middle.leaf.") + 2
    interface_return_definition = position(interface_return_source, "makeSpeaker().speak")
    interface_return_definition["character"] += len("makeSpeaker().") + 2
    generic_interface_return_completion = position(
        generic_interface_return_source, "makeBox().get"
    )
    generic_interface_return_completion["character"] += len("makeBox().")
    applied_method_name = position(applied_method_source, "box.get()")
    applied_method_name["character"] += len("box.") + 2
    applied_method_help = position(applied_method_source, "box.get()")
    applied_method_help["character"] += len("box.get(")
    applied_map_source = (
        "struct AppliedMapBox<T> { value: T, }\n"
        "impl<T> AppliedMapBox<T> { func map<U>(value: U) -> T { return self.value; } }\n"
        "func read(box: AppliedMapBox<int>) -> int { return box.map(\"x\"); }\n"
    )
    applied_map_uri = "file:///tmp/vjls-ts-native-applied-map.vj"
    applied_map_hover = position(applied_map_source, "box.map(\"x\")")
    applied_map_hover["character"] += len("box.") + 2
    applied_map_help = position(applied_map_source, "box.map(\"x\")")
    applied_map_help["character"] += len("box.map(")
    nested_receiver_uri = "file:///tmp/vjls-ts-native-nested-receiver.vj"
    nested_receiver_source = (
        "struct NestedLeaf<T> { value: T, }\n"
        "struct NestedMiddle<T> { leaf: T, }\n"
        "struct NestedOuter<T> { middle: T, }\n"
        "impl<T> NestedLeaf<T> { func get() -> T { return self.value; } }\n"
        "func read(value: NestedOuter<NestedMiddle<NestedLeaf<int>>>) -> int { "
        "return value.middle.leaf.get(); }\n"
    )
    nested_receiver_help = position(nested_receiver_source, "value.middle.leaf.get()")
    nested_receiver_help["character"] += len("value.middle.leaf.get(")
    nested_receiver_reference = position(nested_receiver_source, "value.middle.leaf.get()")
    nested_receiver_reference["character"] += len("value.middle.leaf.") + 1
    explicit_generic_method_uri = "file:///tmp/vjls-ts-native-explicit-generic-method.vj"
    explicit_generic_method_source = (
        "struct ExplicitGenericBox<T> { value: T, }\n"
        "impl<T> ExplicitGenericBox<T> { "
        "func map<U>(value: U) -> T { return self.value; } }\n"
        "func read(box: ExplicitGenericBox<int>) -> int { "
        "return box.map<string>(\"x\"); }\n"
    )
    explicit_generic_method_help = position(
        explicit_generic_method_source, "box.map<string>(\"x\")"
    )
    explicit_generic_method_help["character"] += len("box.map<string>(")
    constrained_method_uri = "file:///tmp/vjls-ts-native-constrained-method.vj"
    constrained_method_source = (
        "struct ConstrainedBox<T> { value: T, }\n"
        "impl<T> ConstrainedBox<T> { "
        "func convert<U: Comparable = int>(value: U) -> T { return self.value; } }\n"
        "func read(box: ConstrainedBox<int>) -> int { "
        "return box.convert(1); }\n"
    )
    constrained_method_help = position(constrained_method_source, "box.convert(1)")
    constrained_method_help["character"] += len("box.convert(")
    inferred_nested_uri = "file:///tmp/vjls-ts-native-inferred-nested.vj"
    inferred_nested_source = (
        "struct InferredLeaf<T> { value: T, }\n"
        "struct InferredMiddle<T> { leaf: T, }\n"
        "struct InferredOuter<T> { middle: T, }\n"
        "impl<T> InferredLeaf<T> { func get() -> T { return self.value; } }\n"
        "func read(value: InferredOuter<InferredMiddle<InferredLeaf<int>>>) -> int { "
        "let result = value.middle.leaf.get(); return result; }\n"
    )
    inferred_nested_hover = position(inferred_nested_source, "let result")
    inferred_nested_hover["character"] += len("let ") + 2
    ambiguous_inheritance_uri = "file:///tmp/vjls-ts-native-ambiguous-inheritance.vj"
    ambiguous_inheritance_source = (
        "interface LeftBase { func ping(value: int) -> int; }\n"
        "interface RightBase { func ping(value: int) -> int; }\n"
        "interface ChildBase: LeftBase, RightBase {}\n"
        "func choose(value: ChildBase) -> int { return value.ping(1); }\n"
    )
    ambiguous_inheritance_definition = position(
        ambiguous_inheritance_source, "value.ping(1)"
    )
    ambiguous_inheritance_definition["character"] += len("value.") + 2
    ambiguous_inheritance_completion = position(
        ambiguous_inheritance_source, "value.ping(1)"
    )
    ambiguous_inheritance_completion["character"] += len("value.")
    cross_completion = position(cross_consumer_source, "box.get()")
    cross_completion["character"] += len("box.")
    cross_definition = position(cross_consumer_source, "box.get()")
    cross_definition["character"] += len("box.") + 2
    cross_references = dict(cross_definition)
    cross_hover = position(cross_consumer_source, "let result")
    cross_hover["character"] += len("let ") + 2
    local = position(feature_source, "local")
    answer = position(feature_source, "answer")
    widget = position(feature_source, "Widget")
    widget_binding = position(feature_source, "let widget")
    widget_binding["character"] += len("let ")
    member_completion = position(feature_source, "same.render()")
    member_completion["character"] += len("same.")
    render_call = position(feature_source, "same.render()")
    render_help = dict(render_call)
    render_help["character"] += len("same.render(")
    source_end = {"line": feature_source.count("\n") + 1, "character": 0}
    generic_member_completion = position(generic_member_source, "value.inner.value")
    generic_member_completion["character"] += len("value.inner.")
    multi_applied_completion = position(multi_applied_source, "value.middle.leaf.value")
    multi_applied_completion["character"] += len("value.middle.leaf.")
    multi_applied_definition = position(multi_applied_source, "value.middle.leaf.convert")
    multi_applied_definition["character"] += len("value.middle.leaf.") + 2
    reexport_completion = position(reexport_consumer_source, "box.get()")
    reexport_completion["character"] += len("box.")
    reexport_definition = position(reexport_consumer_source, "box.get()")
    reexport_definition["character"] += len("box.") + 2
    reexport_references = dict(reexport_definition)
    reexport_hover = position(reexport_consumer_source, "let result")
    reexport_hover["character"] += len("let ") + 2
    inferred_reexport_completion = position(reexport_consumer_source, "inferredBox.get()")
    inferred_reexport_completion["character"] += len("inferredBox.")
    inferred_reexport_definition = position(reexport_consumer_source, "inferredBox.get()")
    inferred_reexport_definition["character"] += len("inferredBox.") + 2
    inferred_reexport_references = dict(inferred_reexport_definition)
    inferred_reexport_hover = position(reexport_consumer_source, "let inferredResult")
    inferred_reexport_hover["character"] += len("let ") + 2
    dynamic_completion = position(dynamic_source, "value.field")
    dynamic_completion["character"] += len("value.")
    dynamic_hover = position(dynamic_source, "let result")
    dynamic_hover["character"] += len("let ") + 2
    dynamic_binding_hover = position(dynamic_source, "let value")
    dynamic_binding_hover["character"] += len("let ") + 2
    indexed_completion = position(indexed_source, "values[0].value")
    indexed_completion["character"] += len("values[0].")
    indexed_hover = position(indexed_source, "let result")
    indexed_hover["character"] += len("let ") + 2
    nullable_completion = position(nullable_source, "value.value")
    nullable_completion["character"] += len("value.")
    nullable_hover = position(nullable_source, "let result")
    nullable_hover["character"] += len("let ") + 2
    nested_nullable_completion = position(nested_nullable_source, "value.inner.value")
    nested_nullable_completion["character"] += len("value.inner.")
    nested_nullable_hover = position(nested_nullable_source, "let result")
    nested_nullable_hover["character"] += len("let ") + 2
    union_completion = position(union_source, "value.value")
    union_completion["character"] += len("value.")
    union_hover = position(union_source, "let result")
    union_hover["character"] += len("let ") + 2
    heterogeneous_union_completion = position(heterogeneous_union_source, "value.value")
    heterogeneous_union_completion["character"] += len("value.")
    heterogeneous_union_hover = position(heterogeneous_union_source, "let result")
    heterogeneous_union_hover["character"] += len("let ") + 2
    disjoint_union_completion = position(disjoint_union_source, "value.left")
    disjoint_union_completion["character"] += len("value.")
    discriminant_completion = position(discriminant_source, "narrowed.left")
    discriminant_completion["character"] += len("narrowed.")
    discriminant_hover = position(discriminant_source, "let result")
    discriminant_hover["character"] += len("let ") + 2
    discriminant_definition = position(discriminant_source, "narrowed.left;")
    discriminant_definition["character"] += len("narrowed.")
    subject_narrow_completion = position(subject_narrow_source, "value.left")
    subject_narrow_completion["character"] += len("value.")
    subject_narrow_hover = position(subject_narrow_source, "let result")
    subject_narrow_hover["character"] += len("let ") + 2
    subject_narrow_definition = position(subject_narrow_source, "value.left;")
    subject_narrow_definition["character"] += len("value.")
    guarded_subject_completion = position(guarded_subject_source, "value.left")
    guarded_subject_completion["character"] += len("value.")
    guarded_subject_hover = position(guarded_subject_source, "let result")
    guarded_subject_hover["character"] += len("let ") + 2
    guarded_subject_definition = position(guarded_subject_source, "value.left;")
    guarded_subject_definition["character"] += len("value.")
    null_narrow_hover = position(null_narrow_source, "let result")
    null_narrow_hover["character"] += len("let ") + 2
    null_path_narrow_hover = position(null_path_narrow_source, "let result")
    null_path_narrow_hover["character"] += len("let ") + 2
    tagged_common_completion = position(tagged_common_source, "value.tag")
    tagged_common_completion["character"] += len("value.")
    tagged_common_hover = position(tagged_common_source, "let result")
    tagged_common_hover["character"] += len("let ") + 2
    tag_comparison_completion = position(tag_comparison_source, "value.left")
    tag_comparison_completion["character"] += len("value.")
    tag_comparison_hover = position(tag_comparison_source, "let result")
    tag_comparison_hover["character"] += len("let ") + 2
    tag_comparison_definition = position(tag_comparison_source, "value.left;")
    tag_comparison_definition["character"] += len("value.")
    local_applied_box_hover = position(local_applied_source, "let box:")
    local_applied_box_hover["character"] += len("let ") + 2
    local_applied_result_hover = position(local_applied_source, "let result")
    local_applied_result_hover["character"] += len("let ") + 2
    local_applied_wrap_hover = position(local_applied_source, "box.wrap()")
    local_applied_wrap_hover["character"] += len("box.") + 2
    nested_open_box_hover = position(nested_literal_source, "let openBox")
    nested_open_box_hover["character"] += len("let ") + 2
    nested_open_payload_hover = position(nested_literal_source, "let openPayload")
    nested_open_payload_hover["character"] += len("let ") + 2
    nested_box_hover = position(nested_literal_source, "let box =")
    nested_box_hover["character"] += len("let ") + 2
    nested_result_hover = position(nested_literal_source, "let result")
    nested_result_hover["character"] += len("let ") + 2
    object_cast_leaf_hover = position(object_cast_source, "let leaf")
    object_cast_leaf_hover["character"] += len("let ") + 2
    object_cast_result_hover = position(object_cast_source, "let result = leaf")
    object_cast_result_hover["character"] += len("let ") + 2
    object_optional_hover = position(object_cast_source, "let result = value")
    object_optional_hover["character"] += len("let ") + 2
    inline_method_result_hover = position(inline_method_source, "let result = counter")
    inline_method_result_hover["character"] += len("let ") + 2
    inline_method_signature_help = position(inline_method_source, "counter.bump()")
    inline_method_signature_help["character"] += len("counter.bump(")
    incomplete_member_completion = position(incomplete_member_source, "leaf.")
    incomplete_member_completion["character"] += len("leaf.")
    incomplete_member_hover = position(incomplete_member_source, "let leaf")
    incomplete_member_hover["character"] += len("let ") + 2
    optional_incomplete_completion = position(optional_incomplete_source, "leaf?.")
    optional_incomplete_completion["character"] += len("leaf?.")
    bare_self_recover_completion = position(bare_self_recover_source, "leaf.")
    bare_self_recover_completion["character"] += len("leaf.")
    dynamic_call_result_hover = position(dynamic_call_source, "let result = callback")
    dynamic_call_result_hover["character"] += len("let ") + 2
    applied_return_completion = position(applied_return_source, "y.")
    applied_return_completion["character"] += len("y.")
    namespace_completion = position(namespace_consumer_source, "sourceNamespace.sourceValue()")
    namespace_completion["character"] += len("sourceNamespace.")
    namespace_definition = position(namespace_consumer_source, "sourceNamespace.sourceValue()")
    namespace_definition["character"] += len("sourceNamespace.") + 2
    namespace_hover = position(namespace_consumer_source, "let result")
    namespace_hover["character"] += len("let ") + 2

    messages: list[dict[str, Any]] = [
        {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {
            "rootUri": CORPUS.as_uri(),
            "workspaceFolders": [{"uri": CORPUS.as_uri(), "name": "vj-lsp-corpus"}],
            "capabilities": {"workspace": {}},
        }},
        {"jsonrpc": "2.0", "method": "initialized", "params": {}},
    ]
    for uri, source in ((feature_uri, feature_source), (valid_uri, valid_source),
                        (cross_module_uri, cross_module_source),
                        (cross_consumer_uri, cross_consumer_source),
                        (reexport_origin_uri, reexport_origin_source),
                        (reexport_barrel_uri, reexport_barrel_source),
                        (reexport_second_barrel_uri, reexport_second_barrel_source),
                        (reexport_consumer_uri, reexport_consumer_source),
                        (namespace_origin_uri, namespace_origin_source),
                        (namespace_barrel_uri, namespace_barrel_source),
                        (namespace_consumer_uri, namespace_consumer_source),
                        (dynamic_uri, dynamic_source),
                        (indexed_uri, indexed_source),
                        (nullable_uri, nullable_source),
                        (nested_nullable_uri, nested_nullable_source),
                        (union_uri, union_source),
                        (heterogeneous_union_uri, heterogeneous_union_source),
                        (disjoint_union_uri, disjoint_union_source),
                        (discriminant_uri, discriminant_source),
                        (subject_narrow_uri, subject_narrow_source),
                        (guarded_subject_uri, guarded_subject_source),
                        (null_narrow_uri, null_narrow_source),
                        (null_path_narrow_uri, null_path_narrow_source),
                        (tagged_common_uri, tagged_common_source),
                        (tag_comparison_uri, tag_comparison_source),
                        (local_applied_uri, local_applied_source),
                        (nested_literal_uri, nested_literal_source),
                        (object_cast_uri, object_cast_source),
                        (inline_method_uri, inline_method_source),
                        (incomplete_member_uri, incomplete_member_source),
                        (optional_incomplete_uri, optional_incomplete_source),
                        (bare_self_recover_uri, bare_self_recover_source),
                        (dynamic_call_uri, dynamic_call_source),
                        (applied_return_uri, applied_return_source),
                        (keyword_param_uri, keyword_param_source),
                        (nested_fold_uri, nested_fold_source),
                        (comment_fold_uri, comment_fold_source),
                        (match_fold_uri, match_fold_source),
                        (format_uri, format_source),
                        (interface_impl_uri, interface_impl_source),
                        (semantic_slice_uri, semantic_slice_source),
                        (call_uri, call_source), (constrained_uri, constrained_source),
                        (constrained_overload_uri, constrained_overload_source),
                        (ambiguous_uri, ambiguous_source),
                        (generic_member_uri, generic_member_source),
                        (multi_applied_uri, multi_applied_source),
                        (function_return_uri, function_return_source),
                        (direct_return_uri, direct_return_source),
                        (argument_return_uri, argument_return_source),
                        (interface_return_uri, interface_return_source),
                        (generic_interface_return_uri, generic_interface_return_source),
                        (applied_method_uri, applied_method_source),
                        (applied_map_uri, applied_map_source),
                        (nested_receiver_uri, nested_receiver_source),
                        (explicit_generic_method_uri, explicit_generic_method_source),
                        (constrained_method_uri, constrained_method_source),
                        (inferred_nested_uri, inferred_nested_source),
                        (ambiguous_inheritance_uri, ambiguous_inheritance_source)):
        messages.append({
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": uri, "version": 1, "languageId": "vj", "text": source
            }},
        })
    messages.extend([
        {"jsonrpc": "2.0", "id": 2, "method": "textDocument/documentSymbol",
         "params": {"textDocument": {"uri": feature_uri}}},
        {"jsonrpc": "2.0", "id": 3, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": feature_uri}, "position": member_completion}},
        {"jsonrpc": "2.0", "id": 4, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": feature_uri}, "position": widget}},
        {"jsonrpc": "2.0", "id": 5, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": feature_uri}, "position": answer}},
        {"jsonrpc": "2.0", "id": 6, "method": "textDocument/references",
         "params": {"textDocument": {"uri": feature_uri}, "position": local,
                    "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 7, "method": "workspace/symbol",
         "params": {"query": "Widget"}},
        {"jsonrpc": "2.0", "id": 8, "method": "textDocument/foldingRange",
         "params": {"textDocument": {"uri": feature_uri}}},
        {"jsonrpc": "2.0", "id": 9, "method": "textDocument/semanticTokens/full",
         "params": {"textDocument": {"uri": semantic_slice_uri}}},
        {"jsonrpc": "2.0", "id": 10, "method": "textDocument/selectionRange",
         "params": {"textDocument": {"uri": feature_uri}, "positions": [local, widget]}},
        {"jsonrpc": "2.0", "id": 11, "method": "textDocument/signatureHelp",
         "params": {"textDocument": {"uri": feature_uri}, "position": render_help}},
        {"jsonrpc": "2.0", "id": 13, "method": "textDocument/typeDefinition",
         "params": {"textDocument": {"uri": feature_uri}, "position": widget_binding}},
        {"jsonrpc": "2.0", "id": 14, "method": "textDocument/rename",
         "params": {"textDocument": {"uri": valid_uri},
                    "position": {"line": 0, "character": 11},
                    "newName": "renamedAnswer"}},
        {"jsonrpc": "2.0", "id": 15, "method": "textDocument/prepareCallHierarchy",
         "params": {"textDocument": {"uri": call_uri},
                    "position": {"line": 3, "character": 5}}},
        {"jsonrpc": "2.0", "id": 16, "method": "callHierarchy/incomingCalls",
         "params": {"item": {"name": "leaf", "uri": call_uri,
                              "data": {"symbolId": call_uri + "#scope=0:leaf"}}}},
        {"jsonrpc": "2.0", "id": 17, "method": "callHierarchy/outgoingCalls",
         "params": {"item": {"name": "root", "uri": call_uri,
                              "data": {"symbolId": call_uri + "#scope=0:root"}}}},
        {"jsonrpc": "2.0", "id": 18, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": constrained_uri},
                    "position": {
                        **position(constrained_source, "value.speak"),
                        "character": position(constrained_source, "value.speak")["character"]
                        + len("value.") + 2,
                    }}},
        {"jsonrpc": "2.0", "id": 19, "method": "textDocument/references",
         "params": {"textDocument": {"uri": constrained_uri},
                    "position": {
                        **position(constrained_source, "func name"),
                        "character": position(constrained_source, "func name")["character"]
                        + len("func ") + 2,
                    },
                    "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 20, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": constrained_overload_uri},
                    "position": {
                        **position(constrained_overload_source, "value.select"),
                        "character": position(constrained_overload_source, "value.select")["character"]
                        + len("value.") + 2,
                    }}},
        {"jsonrpc": "2.0", "id": 21, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": generic_member_uri},
                    "position": generic_member_completion}},
        {"jsonrpc": "2.0", "id": 22, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": multi_applied_uri},
                    "position": multi_applied_completion}},
        {"jsonrpc": "2.0", "id": 23, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": multi_applied_uri},
                    "position": multi_applied_definition}},
        {"jsonrpc": "2.0", "id": 24, "method": "textDocument/references",
         "params": {"textDocument": {"uri": feature_uri}, "position": answer,
                    "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 25, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": ambiguous_uri},
                    "position": {
                        **position(ambiguous_source, "value.ping"),
                        "character": position(ambiguous_source, "value.ping")["character"]
                        + len("value.") + 2,
                    }}},
        {"jsonrpc": "2.0", "id": 26, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": function_return_uri},
                    "position": function_return_completion}},
        {"jsonrpc": "2.0", "id": 27, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": direct_return_uri},
                    "position": direct_return_completion}},
        {"jsonrpc": "2.0", "id": 28, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": argument_return_uri},
                    "position": argument_return_completion}},
        {"jsonrpc": "2.0", "id": 29, "method": "textDocument/references",
         "params": {"textDocument": {"uri": argument_return_uri},
                    "position": argument_return_definition,
                    "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 30, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": interface_return_uri},
                    "position": interface_return_definition}},
        {"jsonrpc": "2.0", "id": 31, "method": "textDocument/references",
         "params": {"textDocument": {"uri": interface_return_uri},
                    "position": interface_return_definition,
                    "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 32, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": generic_interface_return_uri},
                    "position": generic_interface_return_completion}},
        {"jsonrpc": "2.0", "id": 33, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": applied_method_uri},
                    "position": applied_method_name}},
        {"jsonrpc": "2.0", "id": 34, "method": "textDocument/signatureHelp",
         "params": {"textDocument": {"uri": applied_method_uri},
                    "position": applied_method_help}},
        {"jsonrpc": "2.0", "id": 35, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": applied_map_uri},
                    "position": applied_map_hover}},
        {"jsonrpc": "2.0", "id": 36, "method": "textDocument/signatureHelp",
         "params": {"textDocument": {"uri": applied_map_uri},
                    "position": applied_map_help}},
        {"jsonrpc": "2.0", "id": 37, "method": "textDocument/signatureHelp",
         "params": {"textDocument": {"uri": nested_receiver_uri},
                    "position": nested_receiver_help}},
        {"jsonrpc": "2.0", "id": 38, "method": "textDocument/references",
         "params": {"textDocument": {"uri": nested_receiver_uri},
                    "position": nested_receiver_reference,
                    "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 39, "method": "textDocument/signatureHelp",
         "params": {"textDocument": {"uri": explicit_generic_method_uri},
                    "position": explicit_generic_method_help}},
        {"jsonrpc": "2.0", "id": 40, "method": "textDocument/signatureHelp",
         "params": {"textDocument": {"uri": constrained_method_uri},
                    "position": constrained_method_help}},
        {"jsonrpc": "2.0", "id": 41, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": inferred_nested_uri},
                    "position": inferred_nested_hover}},
        {"jsonrpc": "2.0", "id": 42, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": ambiguous_inheritance_uri},
                    "position": ambiguous_inheritance_definition}},
        {"jsonrpc": "2.0", "id": 43, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": ambiguous_inheritance_uri},
                    "position": ambiguous_inheritance_completion}},
        {"jsonrpc": "2.0", "id": 44, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": cross_consumer_uri},
                    "position": cross_completion}},
        {"jsonrpc": "2.0", "id": 45, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": cross_consumer_uri},
                    "position": cross_definition}},
        {"jsonrpc": "2.0", "id": 46, "method": "textDocument/references",
         "params": {"textDocument": {"uri": cross_consumer_uri},
                    "position": cross_references,
                    "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 47, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": cross_consumer_uri},
                    "position": cross_hover}},
        {"jsonrpc": "2.0", "id": 48, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": reexport_consumer_uri},
                    "position": reexport_completion}},
        {"jsonrpc": "2.0", "id": 49, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": reexport_consumer_uri},
                    "position": reexport_definition}},
        {"jsonrpc": "2.0", "id": 50, "method": "textDocument/references",
         "params": {"textDocument": {"uri": reexport_consumer_uri},
                    "position": reexport_references,
                    "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 51, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": reexport_consumer_uri},
                    "position": reexport_hover}},
        {"jsonrpc": "2.0", "id": 52, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": reexport_consumer_uri},
                    "position": inferred_reexport_completion}},
        {"jsonrpc": "2.0", "id": 53, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": reexport_consumer_uri},
                    "position": inferred_reexport_definition}},
        {"jsonrpc": "2.0", "id": 54, "method": "textDocument/references",
         "params": {"textDocument": {"uri": reexport_consumer_uri},
                    "position": inferred_reexport_references,
                    "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 55, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": reexport_consumer_uri},
                    "position": inferred_reexport_hover}},
        {"jsonrpc": "2.0", "id": 56, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": dynamic_uri},
                    "position": dynamic_completion}},
        {"jsonrpc": "2.0", "id": 57, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": dynamic_uri},
                    "position": dynamic_hover}},
        {"jsonrpc": "2.0", "id": 58, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": indexed_uri},
                    "position": indexed_completion}},
        {"jsonrpc": "2.0", "id": 59, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": indexed_uri},
                    "position": indexed_hover}},
        {"jsonrpc": "2.0", "id": 60, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": nullable_uri},
                    "position": nullable_completion}},
        {"jsonrpc": "2.0", "id": 61, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": nullable_uri},
                    "position": nullable_hover}},
        {"jsonrpc": "2.0", "id": 62, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": nested_nullable_uri},
                    "position": nested_nullable_completion}},
        {"jsonrpc": "2.0", "id": 63, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": nested_nullable_uri},
                    "position": nested_nullable_hover}},
        {"jsonrpc": "2.0", "id": 64, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": union_uri},
                    "position": union_completion}},
        {"jsonrpc": "2.0", "id": 65, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": union_uri},
                    "position": union_hover}},
        {"jsonrpc": "2.0", "id": 66, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": heterogeneous_union_uri},
                    "position": heterogeneous_union_completion}},
        {"jsonrpc": "2.0", "id": 67, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": heterogeneous_union_uri},
                    "position": heterogeneous_union_hover}},
        {"jsonrpc": "2.0", "id": 68, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": disjoint_union_uri},
                    "position": disjoint_union_completion}},
        {"jsonrpc": "2.0", "id": 69, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": discriminant_uri},
                    "position": discriminant_completion}},
        {"jsonrpc": "2.0", "id": 70, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": discriminant_uri},
                    "position": discriminant_hover}},
        {"jsonrpc": "2.0", "id": 71, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": discriminant_uri},
                    "position": discriminant_definition}},
        {"jsonrpc": "2.0", "id": 72, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": subject_narrow_uri},
                    "position": subject_narrow_completion}},
        {"jsonrpc": "2.0", "id": 73, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": subject_narrow_uri},
                    "position": subject_narrow_hover}},
        {"jsonrpc": "2.0", "id": 74, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": subject_narrow_uri},
                    "position": subject_narrow_definition}},
        {"jsonrpc": "2.0", "id": 75, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": namespace_consumer_uri},
                    "position": namespace_completion}},
        {"jsonrpc": "2.0", "id": 76, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": namespace_consumer_uri},
                    "position": namespace_definition}},
        {"jsonrpc": "2.0", "id": 77, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": namespace_consumer_uri},
                    "position": namespace_hover}},
        {"jsonrpc": "2.0", "id": 78, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": guarded_subject_uri},
                    "position": guarded_subject_completion}},
        {"jsonrpc": "2.0", "id": 79, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": guarded_subject_uri},
                    "position": guarded_subject_hover}},
        {"jsonrpc": "2.0", "id": 80, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": guarded_subject_uri},
                    "position": guarded_subject_definition}},
        {"jsonrpc": "2.0", "id": 81, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": null_narrow_uri},
                    "position": null_narrow_hover}},
        {"jsonrpc": "2.0", "id": 82, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": null_path_narrow_uri},
                    "position": null_path_narrow_hover}},
        {"jsonrpc": "2.0", "id": 83, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": tagged_common_uri},
                    "position": tagged_common_completion}},
        {"jsonrpc": "2.0", "id": 84, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": tagged_common_uri},
                    "position": tagged_common_hover}},
        {"jsonrpc": "2.0", "id": 85, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": tag_comparison_uri},
                    "position": tag_comparison_completion}},
        {"jsonrpc": "2.0", "id": 86, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": tag_comparison_uri},
                    "position": tag_comparison_hover}},
        {"jsonrpc": "2.0", "id": 87, "method": "textDocument/definition",
         "params": {"textDocument": {"uri": tag_comparison_uri},
                    "position": tag_comparison_definition}},
        {"jsonrpc": "2.0", "id": 88, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": local_applied_uri},
                    "position": local_applied_box_hover}},
        {"jsonrpc": "2.0", "id": 89, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": local_applied_uri},
                    "position": local_applied_result_hover}},
        {"jsonrpc": "2.0", "id": 90, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": local_applied_uri},
                    "position": local_applied_wrap_hover}},
        {"jsonrpc": "2.0", "id": 91, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": dynamic_uri},
                    "position": dynamic_binding_hover}},
        {"jsonrpc": "2.0", "id": 92, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": nested_literal_uri},
                    "position": nested_open_box_hover}},
        {"jsonrpc": "2.0", "id": 93, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": nested_literal_uri},
                    "position": nested_open_payload_hover}},
        {"jsonrpc": "2.0", "id": 94, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": nested_literal_uri},
                    "position": nested_box_hover}},
        {"jsonrpc": "2.0", "id": 95, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": nested_literal_uri},
                    "position": nested_result_hover}},
        {"jsonrpc": "2.0", "id": 96, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": object_cast_uri},
                    "position": object_cast_leaf_hover}},
        {"jsonrpc": "2.0", "id": 97, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": object_cast_uri},
                    "position": object_cast_result_hover}},
        {"jsonrpc": "2.0", "id": 98, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": object_cast_uri},
                    "position": object_optional_hover}},
        {"jsonrpc": "2.0", "id": 99, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": inline_method_uri},
                    "position": inline_method_result_hover}},
        {"jsonrpc": "2.0", "id": 100, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": incomplete_member_uri},
                    "position": incomplete_member_completion}},
        {"jsonrpc": "2.0", "id": 101, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": incomplete_member_uri},
                    "position": incomplete_member_hover}},
        {"jsonrpc": "2.0", "id": 102, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": optional_incomplete_uri},
                    "position": optional_incomplete_completion}},
        {"jsonrpc": "2.0", "id": 103, "method": "textDocument/documentSymbol",
         "params": {"textDocument": {"uri": bare_self_recover_uri}}},
        {"jsonrpc": "2.0", "id": 104, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": bare_self_recover_uri},
                    "position": bare_self_recover_completion}},
        {"jsonrpc": "2.0", "id": 105, "method": "textDocument/signatureHelp",
         "params": {"textDocument": {"uri": inline_method_uri},
                    "position": inline_method_signature_help}},
        {"jsonrpc": "2.0", "id": 106, "method": "textDocument/hover",
         "params": {"textDocument": {"uri": dynamic_call_uri},
                    "position": dynamic_call_result_hover}},
        {"jsonrpc": "2.0", "id": 107, "method": "textDocument/completion",
         "params": {"textDocument": {"uri": applied_return_uri},
                    "position": applied_return_completion}},
        {"jsonrpc": "2.0", "id": 108, "method": "textDocument/documentSymbol",
         "params": {"textDocument": {"uri": keyword_param_uri}}},
        {"jsonrpc": "2.0", "id": 109, "method": "textDocument/foldingRange",
         "params": {"textDocument": {"uri": nested_fold_uri}}},
        {"jsonrpc": "2.0", "id": 110, "method": "textDocument/foldingRange",
         "params": {"textDocument": {"uri": comment_fold_uri}}},
        {"jsonrpc": "2.0", "id": 111, "method": "textDocument/foldingRange",
         "params": {"textDocument": {"uri": match_fold_uri}}},
        {"jsonrpc": "2.0", "id": 112, "method": "textDocument/codeLens",
         "params": {"textDocument": {"uri": call_uri}}},
        {"jsonrpc": "2.0", "id": 113, "method": "textDocument/references",
         "params": {"textDocument": {"uri": call_uri},
                    "position": {"line": 0, "character": 5},
                    "context": {"includeDeclaration": False}}},
        {"jsonrpc": "2.0", "id": 114, "method": "textDocument/formatting",
         "params": {"textDocument": {"uri": format_uri},
                    "options": {"tabSize": 4, "insertSpaces": True}}},
        {"jsonrpc": "2.0", "id": 115, "method": "textDocument/prepareRename",
         "params": {"textDocument": {"uri": call_uri},
                    "position": {"line": 0, "character": 5}}},
        {"jsonrpc": "2.0", "id": 116, "method": "textDocument/implementation",
         "params": {"textDocument": {"uri": interface_impl_uri},
                    "position": {"line": 0, "character": 10}}},
        {"jsonrpc": "2.0", "id": 12, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ])

    native = run_server([sys.argv[1], "--stdio"], ROOT, messages)
    typescript = run_server(["node", "server/dist/server.js", "--stdio"], ROOT / "vscode-vj", messages)

    expected_semantic_legend = {
        "tokenTypes": [
            "namespace", "type", "class", "enum", "interface", "struct",
            "typeParameter", "parameter", "variable", "property", "enumMember",
            "function", "method", "macro", "keyword", "modifier", "comment",
            "string", "number", "regexp", "operator",
        ],
        "tokenModifiers": [
            "declaration", "definition", "readonly", "static", "deprecated",
            "abstract", "async", "modification", "documentation", "defaultLibrary",
        ],
    }
    for backend, responses in (("native", native), ("typescript", typescript)):
        capabilities = result(responses, 1).get("capabilities", {})
        legend = capabilities.get("semanticTokensProvider", {}).get("legend", {})
        if legend != expected_semantic_legend:
            raise AssertionError(f"{backend} semantic-token legend differs: {legend}")

    def core_projection(request_id: int, value: Any) -> Any:
        if request_id == 9 and isinstance(value, dict):
            # Native and TS do not yet expose the same lexical-token surface.
            # Compare a finite common slice instead of discarding `data`: the
            # absolute function declaration token must match in length, type
            # index, and declaration/definition modifiers.
            data = value.get("data")
            if not isinstance(data, list) or len(data) % 5 != 0:
                raise AssertionError(f"semantic token response has invalid data: {value}")
            line = 0
            character = 0
            tokens: list[tuple[int, int, int, int, int]] = []
            for index in range(0, len(data), 5):
                fields = data[index:index + 5]
                if not all(isinstance(item, int) for item in fields):
                    raise AssertionError(f"semantic token data is not integer encoded: {value}")
                delta_line, delta_character, length, token_type, modifiers = fields
                line += delta_line
                character = character + delta_character if delta_line == 0 else delta_character
                if token_type == 11 and modifiers & 3 == 3:
                    tokens.append((line, character, length, token_type, modifiers))
            expected = [(0, 5, 3, 11, 3)]
            if tokens != expected:
                raise AssertionError(
                    "semantic token function slice differs from the dedicated "
                    f"fixture: expected {expected}, got {tokens}"
                )
            return {"functionDeclarations": tokens}
        if request_id in {2, 103, 108} and isinstance(value, list):
            # Document-symbol detail/children presentation differs between
            # the two servers. Compare the declaration-name surface here;
            # field/method-specific ranges remain covered by their dedicated
            # navigation and hierarchy contracts.
            def names(items: list[Any]) -> set[str]:
                result: set[str] = set()
                for item in items:
                    if isinstance(item, dict) and isinstance(item.get("name"), str):
                        result.add(item["name"])
                        if isinstance(item.get("children"), list):
                            result.update(names(item["children"]))
                return result
            return sorted(names(value))
        if request_id in {3, 21, 22, 26, 27, 28, 32, 44, 48, 52, 56, 58, 60, 62, 64, 66, 68, 69, 72, 75, 78, 83, 85, 100, 102, 104, 107} and isinstance(value, dict):
            return {
                "isIncomplete": value.get("isIncomplete"),
                "items": sorted(
                    (item.get("label"), item.get("kind"))
                    for item in value.get("items", [])
                    if isinstance(item, dict)
                ),
            }
        if request_id in {3, 21, 22, 26, 27, 28, 32, 44, 48, 52, 56, 58, 60, 62, 64, 66, 68, 69, 72, 75, 78, 83, 85, 100, 102, 104, 107} and isinstance(value, list):
            return {
                "isIncomplete": False,
                "items": sorted(
                    (item.get("label"), item.get("kind"))
                    for item in value
                    if isinstance(item, dict)
                ),
            }
        if request_id == 7 and isinstance(value, list):
            # Workspace-symbol ordering and range shape are server policy;
            # compare the discoverable symbol identity and kind.
            return sorted(
                (item.get("name"), item.get("kind"), item.get("location", {}).get("uri"))
                for item in value
                if isinstance(item, dict)
            )
        if request_id in {8, 109, 110, 111} and isinstance(value, list):
            # Duplicate nested ranges are harmless LSP representations; the
            # capability contract compares the distinct foldable regions.
            return sorted({
                (item.get("startLine"), item.get("endLine"), item.get("kind"))
                for item in value
                if isinstance(item, dict)
            })
        if request_id == 112 and isinstance(value, list):
            # Both servers may include the declaration in the displayed title,
            # while the native/stdIO contract counts uses. Normalize the title
            # to use count before comparing by declaration anchor.
            def usage_count(item: dict[str, Any]) -> int:
                command = item.get("command")
                arguments = command.get("arguments") if isinstance(command, dict) else None
                locations = arguments[2] if isinstance(arguments, list) and len(arguments) >= 3 else []
                anchor = item.get("range", {}).get("start", {})
                return sum(
                    1
                    for location in locations
                    if not isinstance(location, dict) or
                    location.get("range", {}).get("start") != anchor
                )

            return sorted(
                (
                    usage_count(item),
                    tuple(
                        item.get("range", {}).get("start", {}).get(key, 0)
                        for key in ("line", "character")
                    ),
                )
                for item in value
                if isinstance(item, dict)
            )
        if request_id == 113 and isinstance(value, list):
            return sorted(
                (
                    item.get("uri"),
                    tuple(
                        item.get("range", {}).get("start", {}).get(key, 0)
                        for key in ("line", "character")
                    ),
                )
                for item in value
                if isinstance(item, dict)
            )
        if request_id == 114 and isinstance(value, list):
            return [
                item.get("newText")
                for item in value
                if isinstance(item, dict)
            ]
        if request_id == 115 and isinstance(value, dict):
            return {
                "placeholder": value.get("placeholder"),
                "start": value.get("range", {}).get("start")
                if isinstance(value.get("range"), dict)
                else None,
            }
        if request_id == 116 and isinstance(value, list):
            return sorted(
                (
                    Path(item.get("uri", "")).name if isinstance(item.get("uri"), str) else None,
                    tuple(
                        item.get("range", {}).get("start", {}).get(key, 0)
                        for key in ("line", "character")
                    ),
                    tuple(
                        item.get("range", {}).get("end", {}).get(key, 0)
                        for key in ("line", "character")
                    ),
                )
                for item in value
                if isinstance(item, dict)
            )
        if request_id == 9 and isinstance(value, dict):
            # resultId is an implementation-local cache token, not semantic
            # token content.
            return {key: item for key, item in value.items() if key != "resultId"}
        if request_id == 10 and isinstance(value, list):
            # Selection-range parent chains are intentionally server-specific;
            # compare the identifier anchors requested by the client.
            return [
                item.get("range", {}).get("start")
                for item in value
                if isinstance(item, dict)
            ]
        if request_id == 11 and isinstance(value, dict):
            signatures = value.get("signatures", [])
            return {
                "activeParameter": value.get("activeParameter"),
                "activeSignature": value.get("activeSignature"),
                "signatures": [
                    {
                        "label": signature.get("label", "").split("(", 1)[0].removeprefix("fn "),
                        "parameterCount": len(signature.get("parameters", [])),
                    }
                    for signature in signatures
                    if isinstance(signature, dict)
                ],
            }
        if request_id == 14 and isinstance(value, dict):
            return {
                uri: sorted(
                    (edit.get("range", {}).get("start"),
                     edit.get("range", {}).get("end"), edit.get("newText"))
                    for edit in edits
                    if isinstance(edit, dict)
                )
                for uri, edits in sorted(value.get("changes", {}).items())
            }
        if request_id == 15 and isinstance(value, list):
            return [
                {
                    key: item.get(key)
                    for key in ("name", "kind", "uri", "range", "selectionRange")
                }
                for item in value
                if isinstance(item, dict)
            ]
        if request_id == 43:
            if isinstance(value, dict):
                return value.get("items", [])
            return value
        if request_id in {16, 17} and isinstance(value, list):
            normalized = []
            for item in value:
                if not isinstance(item, dict):
                    continue
                entry = {"fromRanges": [
                    range_value.get("start")
                    for range_value in item.get("fromRanges", [])
                    if isinstance(range_value, dict)
                ]}
                side = item.get("from" if request_id == 16 else "to")
                if isinstance(side, dict):
                    entry["side"] = {
                        key: side.get(key) for key in ("name", "kind", "uri")
                    }
                normalized.append(entry)
            return normalized
        if request_id in {24, 29, 31, 38, 46, 50, 54} and isinstance(value, list):
            return sorted(
                (
                    item.get("uri"),
                    tuple(item.get("range", {}).get("start", {}).get(key, 0)
                          for key in ("line", "character")),
                    tuple(item.get("range", {}).get("end", {}).get(key, 0)
                          for key in ("line", "character")),
                )
                for item in value
                if isinstance(item, dict)
            )
        if request_id in {34, 36, 37, 39, 40, 105} and isinstance(value, dict):
            return {
                "activeParameter": value.get("activeParameter"),
                "activeSignature": value.get("activeSignature"),
                "labels": [
                    signature.get("label")
                    for signature in value.get("signatures", [])
                    if isinstance(signature, dict)
                ],
                "hasDocumentation": [
                    bool(signature.get("documentation"))
                    for signature in value.get("signatures", [])
                    if isinstance(signature, dict)
                ],
            }
        return value

    request_ids = list(range(2, 12)) + [13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116]
    for request_id in request_ids:
        native_value = comparable(
            core_projection(request_id, result(native, request_id)),
            strip_data=request_id != 9,
        )
        typescript_value = comparable(
            core_projection(request_id, result(typescript, request_id)),
            strip_data=request_id != 9,
        )
        if native_value != typescript_value:
            raise AssertionError(
                f"core response {request_id} differs\n"
                f"native={json.dumps(native_value, indent=2, sort_keys=True)}\n"
                f"typescript={json.dumps(typescript_value, indent=2, sort_keys=True)}"
            )
    for request_id in (34, 36, 37, 39, 40, 105):
        for backend, responses in (("native", native), ("typescript", typescript)):
            value = result(responses, request_id)
            if not isinstance(value, dict) or not value.get("signatures"):
                raise AssertionError(
                    f"{backend} signature-help request {request_id} returned no signatures"
                )
    if result(native, 25) is not None or result(typescript, 25) is not None:
        raise AssertionError("equal-score constrained receiver candidates must remain ambiguous")
    if result(native, 42) is not None or result(typescript, 42) is not None:
        raise AssertionError("ambiguous inherited interface members must not resolve to a definition")
    if comparable(core_projection(43, result(native, 43)), strip_data=True) != [] or \
       comparable(core_projection(43, result(typescript, 43)), strip_data=True) != []:
        raise AssertionError("ambiguous inherited interface completion must remain empty")
    for backend, responses in (("native", native), ("typescript", typescript)):
        completion = core_projection(44, result(responses, 44))
        labels = {item[0] for item in completion.get("items", [])}
        if "get" not in labels:
            raise AssertionError(f"{backend} cross-document generic completion lost get")
        if not result(responses, 45):
            raise AssertionError(f"{backend} cross-document generic definition is empty")
        if not result(responses, 46):
            raise AssertionError(f"{backend} cross-document generic references are empty")
        hover = result(responses, 47)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(f"{backend} cross-document generic hover lost int result")
    for backend, responses in (("native", native), ("typescript", typescript)):
        completion = core_projection(48, result(responses, 48))
        labels = {item[0] for item in completion.get("items", [])}
        if "get" not in labels:
            raise AssertionError(f"{backend} re-exported generic completion lost get")
        definitions = result(responses, 49)
        if not definitions or "reexportGenericOrigin.vj" not in json.dumps(definitions):
            raise AssertionError(f"{backend} re-exported generic definition did not reach origin")
        references = result(responses, 50)
        if not references or "reexportGenericOrigin.vj" not in json.dumps(references):
            raise AssertionError(f"{backend} re-exported generic references did not reach origin")
        hover = result(responses, 51)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(f"{backend} re-exported generic hover lost int result")
        completion = core_projection(52, result(responses, 52))
        labels = {item[0] for item in completion.get("items", [])}
        if "get" not in labels:
            raise AssertionError(f"{backend} inferred re-export completion lost get")
        definitions = result(responses, 53)
        if not definitions or "reexportGenericOrigin.vj" not in json.dumps(definitions):
            raise AssertionError(f"{backend} inferred re-export definition did not reach origin")
        references = result(responses, 54)
        if not references or "reexportGenericOrigin.vj" not in json.dumps(references):
            raise AssertionError(f"{backend} inferred re-export references did not reach origin")
        hover = result(responses, 55)
        if not hover or "inferredResult: int" not in json.dumps(hover):
            raise AssertionError(f"{backend} inferred re-export hover lost int result")
        completion = core_projection(56, result(responses, 56))
        if completion.get("items"):
            raise AssertionError(f"{backend} dynamic object completion invented members")
        hover = result(responses, 57)
        if not hover or "result: unknown" not in json.dumps(hover):
            raise AssertionError(f"{backend} dynamic object hover did not project unknown")
        completion = core_projection(58, result(responses, 58))
        labels = {item[0] for item in completion.get("items", [])}
        if "value" not in labels:
            raise AssertionError(f"{backend} indexed applied-generic completion lost value")
        hover = result(responses, 59)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(f"{backend} indexed applied-generic hover lost int result")
        completion = core_projection(60, result(responses, 60))
        labels = {item[0] for item in completion.get("items", [])}
        if "value" not in labels:
            raise AssertionError(f"{backend} nullable applied-generic completion lost value")
        hover = result(responses, 61)
        if not hover or "result: int?" not in json.dumps(hover):
            raise AssertionError(f"{backend} nullable applied-generic hover lost int? result")
        completion = core_projection(62, result(responses, 62))
        labels = {item[0] for item in completion.get("items", [])}
        if "value" not in labels:
            raise AssertionError(f"{backend} nested nullable completion lost value")
        hover = result(responses, 63)
        if not hover or "result: int?" not in json.dumps(hover):
            raise AssertionError(f"{backend} nested nullable hover lost int? result")
        completion = core_projection(64, result(responses, 64))
        labels = {item[0] for item in completion.get("items", [])}
        if "value" not in labels:
            raise AssertionError(f"{backend} union applied completion lost value")
        hover = result(responses, 65)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(f"{backend} union applied hover lost int result")
        completion = core_projection(66, result(responses, 66))
        labels = {item[0] for item in completion.get("items", [])}
        if "value" not in labels:
            raise AssertionError(f"{backend} heterogeneous union completion lost value")
        hover = result(responses, 67)
        if not hover or "result: int | string" not in json.dumps(hover):
            raise AssertionError(f"{backend} heterogeneous union hover lost int|string result")
        completion = core_projection(68, result(responses, 68))
        if completion.get("items"):
            raise AssertionError(f"{backend} disjoint union invented non-common members")
        completion = core_projection(69, result(responses, 69))
        labels = {item[0] for item in completion.get("items", [])}
        if "left" not in labels:
            raise AssertionError(f"{backend} discriminant narrowing completion lost left")
        if "right" in labels:
            raise AssertionError(f"{backend} discriminant narrowing leaked right")
        hover = result(responses, 70)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(f"{backend} discriminant narrowing hover lost int result")
        if not result(responses, 71):
            raise AssertionError(f"{backend} discriminant narrowing definition is empty")
        completion = core_projection(72, result(responses, 72))
        labels = {item[0] for item in completion.get("items", [])}
        if "left" not in labels:
            raise AssertionError(f"{backend} subject narrowing completion lost left")
        if "right" in labels:
            raise AssertionError(f"{backend} subject narrowing leaked right")
        hover = result(responses, 73)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(f"{backend} subject narrowing hover lost int result")
        if not result(responses, 74):
            raise AssertionError(f"{backend} subject narrowing definition is empty")
        completion = core_projection(75, result(responses, 75))
        labels = {item[0] for item in completion.get("items", [])}
        if "sourceValue" not in labels:
            raise AssertionError(f"{backend} namespace re-export completion lost sourceValue")
        definitions = result(responses, 76)
        if not definitions or "namespaceExportOrigin.vj" not in json.dumps(definitions):
            raise AssertionError(f"{backend} namespace re-export definition did not reach origin")
        hover = result(responses, 77)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(f"{backend} namespace re-export hover lost int result")
        completion = core_projection(78, result(responses, 78))
        labels = {item[0] for item in completion.get("items", [])}
        if "left" not in labels:
            raise AssertionError(f"{backend} guarded subject narrowing completion lost left")
        if "right" in labels:
            raise AssertionError(f"{backend} guarded subject narrowing leaked right")
        hover = result(responses, 79)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(f"{backend} guarded subject narrowing hover lost int result")
        if not result(responses, 80):
            raise AssertionError(f"{backend} guarded subject narrowing definition is empty")
        hover = result(responses, 81)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} null-check if-narrowing hover lost int result: {hover}"
            )
        if hover and "result: int?" in json.dumps(hover):
            raise AssertionError(
                f"{backend} null-check if-narrowing hover kept nullable result"
            )
        hover = result(responses, 82)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} null-check path if-narrowing hover lost int result: {hover}"
            )
        if hover and "result: int?" in json.dumps(hover):
            raise AssertionError(
                f"{backend} null-check path if-narrowing hover kept nullable result"
            )
        completion = core_projection(83, result(responses, 83))
        labels = {item[0] for item in completion.get("items", [])}
        if "tag" not in labels:
            raise AssertionError(f"{backend} tagged union common-field completion lost tag")
        if "left" in labels or "right" in labels:
            raise AssertionError(
                f"{backend} tagged union common-field completion leaked exclusive fields"
            )
        hover = result(responses, 84)
        if not hover or "result: string" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} tagged union common-field hover lost string result: {hover}"
            )
        completion = core_projection(85, result(responses, 85))
        labels = {item[0] for item in completion.get("items", [])}
        if "left" not in labels:
            raise AssertionError(f"{backend} tag-comparison if-narrowing completion lost left")
        if "right" in labels:
            raise AssertionError(f"{backend} tag-comparison if-narrowing leaked right")
        hover = result(responses, 86)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} tag-comparison if-narrowing hover lost int result: {hover}"
            )
        if not result(responses, 87):
            raise AssertionError(f"{backend} tag-comparison if-narrowing definition is empty")
        hover = result(responses, 88)
        if not hover or "box: BoxT<int>" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} local applied-generic binding hover lost BoxT<int>: {hover}"
            )
        hover = result(responses, 89)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} local applied-generic get hover lost int result: {hover}"
            )
        if hover and "result: T" in json.dumps(hover):
            raise AssertionError(
                f"{backend} local applied-generic get hover kept unsubstituted T"
            )
        hover = result(responses, 90)
        if not hover or "BoxT<int>" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} local applied-generic wrap hover lost BoxT<int>: {hover}"
            )
        if hover and "BoxT<T>" in json.dumps(hover):
            raise AssertionError(
                f"{backend} local applied-generic wrap hover kept unsubstituted BoxT<T>"
            )
        hover = result(responses, 91)
        if not hover or "value: object" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} open-object literal binding hover lost object: {hover}"
            )
        if hover and "value: unknown" in json.dumps(hover):
            raise AssertionError(
                f"{backend} open-object literal binding hover kept unknown"
            )
        hover = result(responses, 92)
        if not hover or "openBox: BoxT<object>" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} nested open-object applied hover lost BoxT<object>: {hover}"
            )
        hover = result(responses, 93)
        if not hover or "openPayload: object" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} nested open-object payload hover lost object: {hover}"
            )
        if hover and "openPayload: unknown" in json.dumps(hover):
            raise AssertionError(
                f"{backend} nested open-object payload hover kept unknown"
            )
        hover = result(responses, 94)
        if not hover or "box: BoxT<Leaf<int>>" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} nested struct-literal applied hover lost BoxT<Leaf<int>>: {hover}"
            )
        hover = result(responses, 95)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} nested struct-literal result hover lost int: {hover}"
            )
        if hover and "result: unknown" in json.dumps(hover):
            raise AssertionError(
                f"{backend} nested struct-literal result hover kept unknown"
            )
        hover = result(responses, 96)
        if not hover or "leaf: Leaf" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} object-as-cast binding hover lost Leaf: {hover}"
            )
        hover = result(responses, 97)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} object-as-cast result hover lost int: {hover}"
            )
        if hover and "result: unknown" in json.dumps(hover):
            raise AssertionError(
                f"{backend} object-as-cast result hover kept unknown"
            )
        hover = result(responses, 98)
        dumped = json.dumps(hover) if hover else ""
        if "result: unknown?" not in dumped:
            raise AssertionError(
                f"{backend} optional object field hover lost unknown?: {hover}"
            )
        hover = result(responses, 99)
        if not hover or "result: int" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} inline method return hover lost int: {hover}"
            )
        if hover and "result: unknown" in json.dumps(hover):
            raise AssertionError(
                f"{backend} inline method return hover kept unknown"
            )
        completion = result(responses, 100)
        labels = set()
        if isinstance(completion, dict):
            for item in completion.get("items", []):
                if isinstance(item, dict) and isinstance(item.get("label"), str):
                    labels.add(item["label"])
        elif isinstance(completion, list):
            for item in completion:
                if isinstance(item, dict) and isinstance(item.get("label"), str):
                    labels.add(item["label"])
        if not {"value", "name", "bump"}.issubset(labels):
            raise AssertionError(
                f"{backend} incomplete member-after-cast completion lost "
                f"fields/methods: {completion}"
            )
        # Member completion detail/insertText must stay product-useful on both
        # backends (field type + method signature with self stripped).
        items = completion.get("items", []) if isinstance(completion, dict) else completion
        if not isinstance(items, list):
            items = []
        by_label = {
            item.get("label"): item
            for item in items
            if isinstance(item, dict) and isinstance(item.get("label"), str)
        }
        value_item = by_label.get("value") or {}
        bump_item = by_label.get("bump") or {}
        if value_item.get("insertText") != "value" or "value: int" not in str(
            value_item.get("detail", "")
        ):
            raise AssertionError(
                f"{backend} incomplete member completion lost field detail: {value_item}"
            )
        if bump_item.get("insertText") != "bump" or "fn bump()" not in str(
            bump_item.get("detail", "")
        ) or "-> int" not in str(bump_item.get("detail", "")):
            raise AssertionError(
                f"{backend} incomplete member completion lost method detail: {bump_item}"
            )
        hover = result(responses, 101)
        if not hover or "leaf: CastLeaf" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} incomplete member-after-cast hover lost CastLeaf: {hover}"
            )
        completion = result(responses, 102)
        labels = set()
        if isinstance(completion, dict):
            for item in completion.get("items", []):
                if isinstance(item, dict) and isinstance(item.get("label"), str):
                    labels.add(item["label"])
        elif isinstance(completion, list):
            for item in completion:
                if isinstance(item, dict) and isinstance(item.get("label"), str):
                    labels.add(item["label"])
        if not {"value", "name"}.issubset(labels):
            raise AssertionError(
                f"{backend} incomplete optional-member completion lost fields: {completion}"
            )
        if any(label in labels for label in ("let", "func", "struct", "async")):
            raise AssertionError(
                f"{backend} incomplete optional-member completion fell back to keywords: "
                f"{completion}"
            )
        symbols = result(responses, 103)
        symbol_names: set[str] = set()
        def collect_names(items: Any) -> None:
            if not isinstance(items, list):
                return
            for item in items:
                if isinstance(item, dict) and isinstance(item.get("name"), str):
                    symbol_names.add(item["name"])
                    collect_names(item.get("children"))
        collect_names(symbols)
        if not {"BareSelfLeaf", "value", "name", "main"}.issubset(symbol_names):
            raise AssertionError(
                f"{backend} bare-self struct recovery lost declaration surface: {symbols}"
            )
        if "bump" in symbol_names:
            raise AssertionError(
                f"{backend} bare-self struct recovery kept illegal method symbol: {symbols}"
            )
        completion = result(responses, 104)
        labels = set()
        if isinstance(completion, dict):
            for item in completion.get("items", []):
                if isinstance(item, dict) and isinstance(item.get("label"), str):
                    labels.add(item["label"])
        elif isinstance(completion, list):
            for item in completion:
                if isinstance(item, dict) and isinstance(item.get("label"), str):
                    labels.add(item["label"])
        if not {"value", "name"}.issubset(labels):
            raise AssertionError(
                f"{backend} bare-self recovery completion lost fields: {completion}"
            )
        if "bump" in labels:
            raise AssertionError(
                f"{backend} bare-self recovery completion kept illegal method: {completion}"
            )
        signature_help = result(responses, 105)
        if not isinstance(signature_help, dict):
            raise AssertionError(
                f"{backend} inline-method signatureHelp missing: {signature_help}"
            )
        signatures = signature_help.get("signatures", [])
        labels = [
            signature.get("label")
            for signature in signatures
            if isinstance(signature, dict)
        ]
        if "fn bump() -> int" not in labels:
            raise AssertionError(
                f"{backend} inline-method signatureHelp lost bump label: {signature_help}"
            )
        if any(
            isinstance(signature, dict) and signature.get("documentation")
            for signature in signatures
        ):
            raise AssertionError(
                f"{backend} signatureHelp must not invent placeholder documentation: "
                f"{signature_help}"
            )
        hover = result(responses, 106)
        if not hover or "result: unknown" not in json.dumps(hover):
            raise AssertionError(
                f"{backend} dynamic callee call hover lost unknown: {hover}"
            )
        completion = result(responses, 107)
        details = set()
        labels = set()
        items = []
        if isinstance(completion, dict):
            items = completion.get("items", [])
        elif isinstance(completion, list):
            items = completion
        for item in items:
            if isinstance(item, dict):
                if isinstance(item.get("label"), str):
                    labels.add(item["label"])
                if isinstance(item.get("detail"), str):
                    details.add(item["detail"])
        if "value" not in labels:
            raise AssertionError(
                f"{backend} applied method-return completion lost value: {completion}"
            )
        if "y.value: int" not in details:
            raise AssertionError(
                f"{backend} applied method-return completion detail lost int: {completion}"
            )
        if any("y.value: T" == detail for detail in details):
            raise AssertionError(
                f"{backend} applied method-return completion detail kept unsubstituted T: "
                f"{completion}"
            )
        keyword_symbols = core_projection(108, result(responses, 108))
        if keyword_symbols:
            raise AssertionError(
                f"{backend} keyword parameter name must not keep a callable symbol surface: "
                f"{keyword_symbols}"
            )
        folds = core_projection(109, result(responses, 109))
        if (1, 3, "region") not in folds:
            raise AssertionError(
                f"{backend} nested if folding lost inner region: {folds}"
            )
        if (0, 4, "region") not in folds:
            raise AssertionError(
                f"{backend} nested if folding lost outer function region: {folds}"
            )
        comment_folds = core_projection(110, result(responses, 110))
        if (0, 2, "comment") not in comment_folds:
            raise AssertionError(
                f"{backend} comment folding lost /// run: {comment_folds}"
            )
        if (6, 7, "comment") not in comment_folds:
            raise AssertionError(
                f"{backend} comment folding lost block comment: {comment_folds}"
            )
        match_folds = core_projection(111, result(responses, 111))
        if (1, 4, "region") not in match_folds:
            raise AssertionError(
                f"{backend} match folding must include the closing brace line: {match_folds}"
            )
        if (0, 5, "region") not in match_folds:
            raise AssertionError(
                f"{backend} match folding lost outer function region: {match_folds}"
            )
        lenses = core_projection(112, result(responses, 112))
        if (1, (0, 5)) not in lenses:
            raise AssertionError(
                f"{backend} codeLens must count leaf uses: {lenses}"
            )
        if (0, (3, 5)) not in lenses:
            raise AssertionError(
                f"{backend} codeLens must count the unused root declaration as zero: {lenses}"
            )
        use_only = core_projection(113, result(responses, 113))
        if len(use_only) != 1:
            raise AssertionError(
                f"{backend} references with includeDeclaration=false must omit the "
                f"declaration: {use_only}"
            )
        formatted = core_projection(114, result(responses, 114))
        if not formatted or "func main() {" not in (formatted[0] or ""):
            raise AssertionError(
                f"{backend} formatting must expand compact function bodies: {formatted}"
            )
        prepared = core_projection(115, result(responses, 115))
        if prepared != {"placeholder": "leaf", "start": {"line": 0, "character": 5}}:
            raise AssertionError(
                f"{backend} prepareRename must return leaf range/placeholder: {prepared}"
            )
        impls = core_projection(116, result(responses, 116))
        if ("vjls-ts-native-interface-implementation.vj", (1, 7), (1, 11)) not in impls:
            raise AssertionError(
                f"{backend} implementation on interface I must reach Leaf: {impls}"
            )
    print(f"vjls TS/native core parity: PASS ({len(request_ids)} requests)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
