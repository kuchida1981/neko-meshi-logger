"""PlatformIO pre-script: embed the firmware version as -DFW_VERSION.

The version comes from `git describe --tags --dirty`. When it cannot be
determined (no tags, no .git, no git command) it is "unknown" and the build
still succeeds.

With `custom_require_release = yes` (the coreink-release env) the build is
aborted unless the version is a clean release: MAJOR.MINOR.PATCH, no "v", and
include/secrets.h exists with a real https:// WEBHOOK_URL (not the placeholder
from secrets.example.h).
"""
import os
import re
import subprocess
import sys

UNKNOWN = "unknown"
RELEASE_FORMAT = "MAJOR.MINOR.PATCH"
_RELEASE_RE = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+")


_WEBHOOK_URL_RE = re.compile(r'WEBHOOK_URL\s*=\s*"([^"]*)"')
_PLACEHOLDER_HOSTS = ("example.com", "example.org", "example.net")


def secrets_problem(project_dir):
    """Return why include/secrets.h is unusable for a release build, or None."""
    path = os.path.join(project_dir, "include", "secrets.h")
    try:
        with open(path, encoding="utf-8") as f:
            text = f.read()
    except OSError:
        return (
            "include/secrets.h does not exist (the build would embed the dummy "
            "credentials of secrets.example.h). Copy include/secrets.example.h "
            "to include/secrets.h and fill in the real values."
        )
    match = _WEBHOOK_URL_RE.search(text)
    if match is None:
        return "include/secrets.h does not define WEBHOOK_URL."
    url = match.group(1)
    if not url.startswith("https://"):
        return "WEBHOOK_URL in include/secrets.h must start with https:// (got '%s')." % url
    host = url[len("https://"):].split("/", 1)[0].split(":", 1)[0].lower()
    if any(host == h or host.endswith("." + h) for h in _PLACEHOLDER_HOSTS):
        return "WEBHOOK_URL in include/secrets.h is still the placeholder '%s'." % url
    return None


def describe(project_dir):
    try:
        out = subprocess.run(
            ["git", "describe", "--tags", "--dirty"],
            cwd=project_dir,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            universal_newlines=True,
            timeout=10,
        )
    except (OSError, subprocess.SubprocessError):
        return UNKNOWN
    version = out.stdout.strip()
    if out.returncode != 0 or not version:
        return UNKNOWN
    return version


def is_release(version):
    return _RELEASE_RE.fullmatch(version) is not None


try:
    Import("env")  # noqa: F821 -- provided by PlatformIO/SCons
except NameError:
    pass  # imported outside PlatformIO (e.g. for a manual check)
else:
    version = describe(env["PROJECT_DIR"])  # noqa: F821
    print("Firmware version: " + version)
    require_release = str(
        env.GetProjectOption("custom_require_release", "no")  # noqa: F821
    ).strip().lower() in ("yes", "true", "1")
    if require_release and not is_release(version):
        sys.stderr.write(
            "error: the release build needs a clean tagged version "
            "(%s, e.g. 0.2.0), but the version is '%s'.\n"
            "Commit your changes, tag the commit, check the tag out, then build again. "
            "For a debug install use the coreink env.\n" % (RELEASE_FORMAT, version)
        )
        env.Exit(1)  # noqa: F821
    if require_release:
        problem = secrets_problem(env["PROJECT_DIR"])  # noqa: F821
        if problem is not None:
            sys.stderr.write("error: the release build cannot use this secrets.h: %s\n" % problem)
            env.Exit(1)  # noqa: F821
    env.Append(CPPDEFINES=[("FW_VERSION", env.StringifyMacro(version))])  # noqa: F821
