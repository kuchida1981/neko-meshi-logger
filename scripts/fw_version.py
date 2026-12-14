"""PlatformIO pre-script: embed the firmware version as -DFW_VERSION.

The version comes from `git describe --tags --dirty`. When it cannot be
determined (no tags, no .git, no git command) it is "unknown" and the build
still succeeds.
"""
import subprocess

UNKNOWN = "unknown"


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


try:
    Import("env")  # noqa: F821 -- provided by PlatformIO/SCons
except NameError:
    pass  # imported outside PlatformIO (e.g. for a manual check)
else:
    version = describe(env["PROJECT_DIR"])  # noqa: F821
    print("Firmware version: " + version)
    env.Append(CPPDEFINES=[("FW_VERSION", env.StringifyMacro(version))])  # noqa: F821
