"""Shared selected C++ build and staging data contracts."""
from typing import Literal, TypedDict
from cpp_release_content import ObservedFile


class BuildConfiguration(TypedDict):
    target: str
    targetTriple: str
    optimization: Literal['Debug', 'ReleaseFast', 'ReleaseSafe', 'ReleaseSmall']
    linkage: Literal['static', 'dynamic']
    sanitizer: Literal['none', 'asan', 'ubsan', 'asan,ubsan', 'tsan']
    llvmAvailable: bool


class IdentityConfiguration(TypedDict, total=False):
    buildConfiguration: BuildConfiguration


class Identity(IdentityConfiguration):
    schema: str
    executionSolution: str
    startupPolicy: str


class BuildIdentity(TypedDict):
    schema: str
    executionSolution: str
    startupPolicy: str
    buildConfiguration: BuildConfiguration


class BuildInputEntry(TypedDict):
    target: str
    contentRoot: str
    buildReceipt: str
    buildReceiptSha256: str
    sourceLayout: Literal['installed', 'release']
    identity: BuildIdentity
    files: list[ObservedFile]


class BuildInputReceipt(TypedDict):
    schema: str
    scope: str
    formalReleaseAccepted: bool
    sourceProvenanceAccepted: bool
    contentRoot: str
    sourceLayout: Literal['installed', 'release']
    identity: BuildIdentity
    files: list[ObservedFile]


class BuildInputMap(TypedDict):
    schema: str
    entries: list[BuildInputEntry]
