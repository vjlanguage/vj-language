"""Pair observations from balanced four-run ABBA blocks."""

from collections.abc import Sequence


def candidate_control_pairs(arms: Sequence[str]) -> list[tuple[int, int]]:
    """Return zero-based (candidate, control) pairs for C-A-A-C/A-C-C-A blocks."""
    if len(arms) == 0 or len(arms) % 4:
        raise ValueError("ABBA observations must contain complete four-run blocks")

    pairs: list[tuple[int, int]] = []
    for start in range(0, len(arms), 4):
        block = tuple(arms[start : start + 4])
        if block == ("control", "candidate", "candidate", "control"):
            pairs.extend(((start + 1, start), (start + 2, start + 3)))
        elif block == ("candidate", "control", "control", "candidate"):
            pairs.extend(((start, start + 1), (start + 3, start + 2)))
        else:
            raise ValueError(f"invalid balanced ABBA block at run {start + 1}: {block!r}")
    return pairs
