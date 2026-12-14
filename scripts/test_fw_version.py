"""Unit tests for scripts/fw_version.py (run: python -m unittest discover -s scripts)."""
import os
import subprocess
import tempfile
import unittest

import fw_version

GOOD_SECRETS = 'constexpr const char* WEBHOOK_URL = "https://n8n.mydomain.net/webhook/cat";\n'


class IsReleaseTest(unittest.TestCase):
    def test_accepts_plain_semver(self):
        self.assertTrue(fw_version.is_release("0.2.0"))
        self.assertTrue(fw_version.is_release("10.20.30"))

    def test_rejects_non_release_versions(self):
        for v in ("v0.2.0", "0.2.0-dirty", "0.2.0-3-g1a2b3c4", "0.2.0-rc1", "unknown", ""):
            self.assertFalse(fw_version.is_release(v), v)


class DescribeTest(unittest.TestCase):
    def git(self, cwd, *args):
        subprocess.run(
            ["git", "-c", "user.name=t", "-c", "user.email=t@t", *args],
            cwd=cwd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )

    def test_unknown_without_git_repo(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertEqual(fw_version.describe(d), fw_version.UNKNOWN)

    def test_tag_dirty_and_ahead(self):
        with tempfile.TemporaryDirectory() as d:
            self.git(d, "init", "-q")
            with open(os.path.join(d, "f"), "w") as f:
                f.write("a")
            self.git(d, "add", "f")
            self.git(d, "commit", "-q", "-m", "c1")
            self.assertEqual(fw_version.describe(d), fw_version.UNKNOWN)  # no tag
            self.git(d, "tag", "-a", "0.2.0", "-m", "r")
            self.assertEqual(fw_version.describe(d), "0.2.0")
            with open(os.path.join(d, "f"), "w") as f:
                f.write("b")
            self.assertEqual(fw_version.describe(d), "0.2.0-dirty")
            self.git(d, "commit", "-q", "-am", "c2")
            self.assertTrue(fw_version.describe(d).startswith("0.2.0-1-g"))


class SecretsProblemTest(unittest.TestCase):
    def check(self, content):
        with tempfile.TemporaryDirectory() as d:
            if content is not None:
                os.makedirs(os.path.join(d, "include"))
                with open(os.path.join(d, "include", "secrets.h"), "w") as f:
                    f.write(content)
            return fw_version.secrets_problem(d)

    def test_missing_file(self):
        self.assertIn("does not exist", self.check(None))

    def test_good_file(self):
        self.assertIsNone(self.check(GOOD_SECRETS))

    def test_placeholder_url(self):
        self.assertIn("placeholder", self.check(
            'constexpr const char* WEBHOOK_URL = "https://n8n.example.com/webhook/cat-feeding";'))

    def test_non_https_url(self):
        self.assertIn("https://", self.check(
            'constexpr const char* WEBHOOK_URL = "http://n8n.mydomain.net/x";'))

    def test_missing_url(self):
        self.assertIn("does not define", self.check("// nothing\n"))


if __name__ == "__main__":
    unittest.main()
