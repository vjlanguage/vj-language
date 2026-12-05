"""Tests for concise historical documentation scope notices."""

import unittest

import check_historical_doc_scope as linter


class HistoricalDocScopeTest(unittest.TestCase):
    def test_short_historical_marker_is_allowed(self):
        text = "<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->\n> **Applicability:** Historical reference.\n"
        self.assertEqual(linter.scope_violations(text), [])

    def test_repeated_source_state_banner_is_rejected(self):
        text = "\n".join(
            [
                "<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->",
                "> **Applicability:** Historical reference. The retained body describes an earlier implementation.",
                "> Use the [current architecture reference](docs/design/vj-current-architecture-2026-11-09.md).",
            ]
        )
        self.assertEqual(
            linter.scope_violations(text),
            ["historical scope repeats obsolete guidance"],
        )

    def test_historical_scope_rejects_active_status_in_header(self):
        text = "\n".join(
            [
                "<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->",
                "> **Applicability:** Historical reference.",
                "Status: Active implementation contract.",
                "## Problem",
            ]
        )
        self.assertEqual(
            linter.scope_violations(text),
            ["historical scope contradicts active status"],
        )

    def test_historical_scope_rejects_current_applicability(self):
        text = "\n".join(
            [
                "<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->",
                "> **Applicability:** Current contributor contract.",
                "## Contract",
            ]
        )
        self.assertEqual(
            linter.scope_violations(text),
            ["historical scope contradicts active status"],
        )


    def test_repeated_product_direction_banner_is_rejected_everywhere(self):
        text = "\n".join(
            [
                "<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->",
                "> **Applicability:** Component snapshot.",
                "> Use the [accepted product direction](old-direction.md) for current entry points.",
            ]
        )
        self.assertEqual(
            linter.scope_violations(text),
            ["obsolete product-direction navigation banner"],
        )

    def test_active_document_is_unchanged(self):
        text = "# Current API\n\nUse the current source-state reference for history.\n"
        self.assertEqual(linter.scope_violations(text), [])

    def test_historical_body_may_quote_old_banner_text(self):
        text = (
            "<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->\n"
            "> **Applicability:** Historical reference.\n\n"
            "An archived note said [current source-state reference].\n"
        )
        self.assertEqual(linter.scope_violations(text), [])


if __name__ == "__main__":
    unittest.main()
