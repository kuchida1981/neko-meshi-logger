#pragma once

// FW_VERSION is injected at build time by scripts/fw_version.py (coreink env).
// Builds that do not run the script (e.g. native tests) fall back to "unknown".
#ifndef FW_VERSION
#define FW_VERSION "unknown"
#endif
