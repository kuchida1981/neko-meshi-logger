"""PlatformIO pre-script: embed the firmware version as -DFW_VERSION.

The version comes from `git describe --tags --dirty`. When it cannot be
determined (no tags, no .git, no git command) it is "unknown" and the build
still succeeds.

With `custom_require_release = yes` (the coreink-release env) the build is
aborted unless the version is a clean release: MAJOR.MINOR.PATCH, no "v".
"""
import re
import subprocess
import sys

UNKNOWN = "unknown"
RELEASE_FORMAT = "MAJOR.MINOR.PATCH"
_RELEASE_RE = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+")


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
    env.Append(CPPDEFINES=[("FW_VERSION", env.StringifyMacro(version))])  # noqa: F821
