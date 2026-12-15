#pragma once

#include <cstdint>

namespace config {

// Minimum interval between feedings; presses closer than this are treated as accidental.
constexpr int64_t kFeedingIgnoreWindowSec = 5 * 60;

// Currently unused: the clock is resynced on every send session instead of
// every N days. Kept as a placeholder for a future periodic refresh.
// Days between periodic NTP resyncs when the RTC is otherwise trusted.
constexpr int64_t kNtpResyncDays = 14;
constexpr int64_t kNtpResyncIntervalSec = kNtpResyncDays * 24 * 60 * 60;

// Battery voltage threshold (V) below which "充電して" is shown.
constexpr float kBatteryLowThresholdV = 3.5f;

// Timeout (ms) for the one Wi-Fi connection attempt per boot.
constexpr uint32_t kWifiConnectTimeoutMs = 10000;
// Timeout (ms) for the NTP query once Wi-Fi is connected.
constexpr uint32_t kNtpSyncTimeoutMs = 5000;

// Buzzer tones. A short high beep for a recorded feeding, a falling tone for
// an ignored repress (told apart by its shape, not by pitch alone; chosen by
// listening on the device, see #11).
constexpr float kBeepRecordedHz = 2000.0f;
constexpr uint32_t kBeepRecordedMs = 150;
// Unsent feedings remain: three short beeps with a gap between them.
constexpr int kBeepUnsentCount = 3;
constexpr uint32_t kBeepUnsentGapMs = 120;
// Ignored repress: three steps falling from 2000Hz to 1000Hz, no gap between them.
struct BeepStep {
    float hz;
    uint32_t ms;
};
constexpr BeepStep kBeepIgnoredSteps[] = {{2000.0f, 250}, {1500.0f, 250}, {1000.0f, 350}};
constexpr int kBeepIgnoredStepCount = sizeof(kBeepIgnoredSteps) / sizeof(kBeepIgnoredSteps[0]);

// Sending to the n8n webhook (feeding-send).
// Device name sent as "device" (1-32 chars, plain ASCII, no quotes or backslashes).
constexpr const char* kDeviceName = "logger 1";
// Unsent feedings kept on the device; the oldest are dropped beyond this.
constexpr int kSendQueueCapacity = 64;
// At most this many queued feedings are sent per boot, oldest first.
constexpr int kSendMaxItemsPerBoot = 8;
// Total time budget (ms) for all POSTs in one boot.
constexpr uint32_t kSendTotalTimeoutMs = 15000;
// Time limit (ms) for a single POST.
constexpr uint32_t kSendRequestTimeoutMs = 5000;

// NTP servers (primary + fallback).
constexpr const char* kNtpServerPrimary = "ntp.nict.jp";
constexpr const char* kNtpServerSecondary = "pool.ntp.org";

// NVS namespace and keys.
constexpr const char* kNvsNamespace = "neko_meshi";
constexpr const char* kNvsKeyLastEpoch = "last_epoch";
constexpr const char* kNvsKeyPrevEpoch = "prev_epoch";
constexpr const char* kNvsKeyLastNtpEpoch = "last_ntp_epoch";
constexpr const char* kNvsKeySendQueue = "send_queue";
// The last failed send ("-11/5003" or "W/10000"), reported in diag on the next send.
constexpr const char* kNvsKeyLastErr = "last_err";

}  // namespace config
