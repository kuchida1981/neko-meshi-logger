#pragma once

#include <cstdint>
#include <string>

namespace feeding {

constexpr int64_t kDefaultIgnoreWindowSec = 5 * 60;
constexpr int64_t kDefaultNtpResyncIntervalSec = 14 * 24 * 60 * 60;

enum class NtpRequirement {
    kNotNeeded,
    kRequired,
    kOptionalRefresh,
};

enum class BootAction {
    kRecord,
    kIgnore,
    kRedrawOnly,
    kClockUnset,
};

enum class BuzzerSound {
    kNone,
    kRecorded,         // one short beep: everything was sent
    kRecordedUnsent,   // three short beeps: unsent feedings remain
    kIgnored,
};

struct BootDecisionInput {
    bool woken_by_button = false;
    bool rtc_voltage_ok = false;
    int64_t rtc_now_epoch = 0;
    int64_t last_epoch = 0;
    int64_t prev_epoch = 0;
    int64_t last_ntp_epoch = 0;
    bool ntp_succeeded = false;
    int64_t ntp_epoch = 0;
    int64_t ignore_window_sec = kDefaultIgnoreWindowSec;
};

struct BootDecision {
    BootAction action = BootAction::kRedrawOnly;
    bool save_ntp_state = false;
    int64_t new_last_ntp_epoch = 0;
    int64_t new_last_epoch = 0;
    int64_t new_prev_epoch = 0;
    bool should_draw = true;
    bool show_clock_unset = false;
    BuzzerSound sound = BuzzerSound::kNone;
};

struct DisplayText {
    bool has_record = false;
    std::string header_label;  // e.g. "ごはん  12/08(火)" or "ごはん"
    std::string main_time;     // e.g. "13:43" or "記録なし"
    std::string prev_line;     // e.g. "その前  12/08 07:10" or ""
    std::string status_line;   // e.g. "時計未設定  充電して" or ""
};

// Determines whether NTP synchronization is needed on this boot.
NtpRequirement decide_ntp_sync(
    bool woken_by_button,
    bool rtc_voltage_ok,
    int64_t rtc_now_epoch,
    int64_t last_ntp_epoch,
    int64_t resync_interval_sec = kDefaultNtpResyncIntervalSec);

// Evaluates the boot decision from wake reason, clock state, NTP result, and stored epochs.
BootDecision evaluate_boot(const BootDecisionInput& input);

// Formats JST display strings from UTC epoch seconds and status flags.
// Status marks are joined in the order: 時計未設定, 未送信, 充電して.
DisplayText format_display(
    int64_t last_epoch,
    int64_t prev_epoch,
    bool clock_unset,
    bool low_battery,
    bool unsent = false);

// Formats a UTC epoch as JST ISO 8601 with offset, e.g. "2026-12-08T13:43:00+09:00".
std::string format_iso_jst(int64_t utc_epoch);

// Returns true if battery voltage is below threshold.
bool is_battery_low(float voltage_v, float threshold_v);

}  // namespace feeding
