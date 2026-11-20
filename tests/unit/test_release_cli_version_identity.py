from __future__ import annotations

import runpy
from pathlib import Path
import unittest


CHECKER = Path(__file__).resolve().parents[2] / "scripts/checks/release/check_release_cli_version_identity.py"
identity_failures = runpy.run_path(str(CHECKER))["identity_failures"]


class ReleaseCliVersionIdentityTest(unittest.TestCase):
    def test_current_release_identity_matches_all_surfaces(self) -> None:
        header = '''
#define VJ_VERSION_STRING "1.0.0-rc.1"
#define VJ_RELEASE_TAG "v1.0.0-rc.1"
#define VJ_CLI_VERSION_LINE "vjlanguage v1.0.0-rc.1"
'''
        self.assertEqual(
            [],
            identity_failures(
                "v1.0.0-rc.1\n", header, ["v1.0.0-rc.1"], "vjlanguage v1.0.0-rc.1"
            ),
        )

    def test_ga_tag_cannot_publish_a_beta_binary(self) -> None:
        header = '''
#define VJ_VERSION_STRING "1.0.0-beta.1"
#define VJ_RELEASE_TAG "v1.0.0-beta.1"
#define VJ_CLI_VERSION_LINE "vjlanguage v1.0.0-beta.1"
'''
        failures = identity_failures(
            "v1.0.0-ga1\n", header, ["v1.0.0-ga1"], "vjlanguage v1.0.0-beta.1"
        )
        self.assertIn("VERSION must match VJ_VERSION_STRING as v<version>", failures)
        self.assertIn("VJ_RELEASE_TAG must match VERSION", failures)
        self.assertIn("VJ_CLI_VERSION_LINE must match VERSION", failures)
        self.assertIn("built CLI version must match VERSION and VJ_RELEASE_TAG", failures)

    def test_every_tag_at_head_must_match_release_identity(self) -> None:
        header = '''
#define VJ_VERSION_STRING "1.0.0-rc.1"
#define VJ_RELEASE_TAG "v1.0.0-rc.1"
#define VJ_CLI_VERSION_LINE "vjlanguage v1.0.0-rc.1"
'''
        failures = identity_failures(
            "v1.0.0-rc.1", header, ["v1.0.0-rc.1", "v1.0.0-ga1"]
        )
        self.assertIn(
            "every tag at HEAD must match VERSION and VJ_RELEASE_TAG", failures
        )


if __name__ == "__main__":
    unittest.main()
