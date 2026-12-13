#include "feeding_logic.h"

#include <cstdio>
#include <cstdlib>

namespace feeding {
namespace {

constexpr int64_t kJstOffsetSec = 9 * 3600;
constexpr int64_t kSecondsPerDay = 86400;

struct JstDateTime {
    int year;
    int month;    // 1-12
    int day;      // 1-31
    int hour;     // 0-23
    int minute;   // 0-59
    int second;   // 0-59
    int weekday;  // 0=Sun .. 6=Sat
};

// Converts UTC epoch seconds to JST calendar fields without relying on host TZ.
JstDateTime epoch_to_jst(int64_t utc_epoch) {
    const int64_t jst_sec = utc_epoch + kJstOffsetSec;
    int64_t days = jst_sec / kSecondsPerDay;
    int64_t rem = jst_sec % kSecondsPerDay;
    if (rem < 0) {
        rem += kSecondsPerDay;
        days -= 1;
    }

    const int hour = static_cast<int>(rem / 3600);
    const int minute = static_cast<int>((rem % 3600) / 60);
    const int second = static_cast<int>(rem % 60);

    // 1970-01-01 was Thursday (4).
    int weekday = static_cast<int>((days + 4) % 7);
    if (weekday < 0) {
        weekday += 7;
    }

    // Howard Hinnant's civil-from-days algorithm.
    const int64_t z = days + 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t y = static_cast<int64_t>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const unsigned d = doy - (153 * mp + 2) / 5 + 1;
    const unsigned m = mp + (mp < 10 ? 3 : -9);
    const int year = static_cast<int>(y + (m <= 2 ? 1 : 0));

    return JstDateTime{
        year,
        static_cast<int>(m),
        static_cast<int>(d),
        hour,
        minute,
        second,
        weekday,
    };
}

const char* weekday_ja(int weekday) {
    static constexpr const char* kNames[] = {"日", "月", "火", "水", "木", "金", "土"};
    if (weekday < 0 || weekday > 6) {
        return "?";
    }
    return kNames[weekday];
}

int64_t abs_diff(int64_t a, int64_t b) {
    return a >= b ? (a - b) : (b - a);
}

}  // namespace

NtpRequirement decide_ntp_sync(
    bool woken_by_button,
    bool rtc_voltage_ok,
    int64_t rtc_now_epoch,
    int64_t last_ntp_epoch,
    int64_t resync_interval_sec) {
    if (!woken_by_button) {
        return NtpRequirement::kNotNeeded;
    }
    if (!rtc_voltage_ok || last_ntp_epoch <= 0) {
        return NtpRequirement::kRequired;
    }
    if (rtc_now_epoch < last_ntp_epoch ||
        (rtc_now_epoch - last_ntp_epoch) >= resync_interval_sec) {
        return NtpRequirement::kOptionalRefresh;
    }
    return NtpRequirement::kNotNeeded;
}

BootDecision evaluate_boot(const BootDecisionInput& input) {
    BootDecision decision;
    decision.new_last_epoch = input.last_epoch;
    decision.new_prev_epoch = input.prev_epoch;
    decision.new_last_ntp_epoch = input.last_ntp_epoch;

    if (!input.woken_by_button) {
        decision.action = BootAction::kRedrawOnly;
        decision.should_draw = true;
        return decision;
    }

    const bool rtc_trusted = input.rtc_voltage_ok && (input.last_ntp_epoch > 0);
    int64_t effective_now = input.rtc_now_epoch;
    bool clock_valid = rtc_trusted;

    if (input.ntp_succeeded) {
        decision.save_ntp_state = true;
        decision.new_last_ntp_epoch = input.ntp_epoch;
        effective_now = input.ntp_epoch;
        clock_valid = true;
    }

    if (!clock_valid) {
        decision.action = BootAction::kClockUnset;
        decision.should_draw = true;
        decision.show_clock_unset = true;
        return decision;
    }

    if (input.last_epoch > 0 &&
        abs_diff(effective_now, input.last_epoch) < input.ignore_window_sec) {
        decision.action = BootAction::kIgnore;
        decision.should_draw = false;
        decision.sound = BuzzerSound::kIgnored;
        return decision;
    }

    decision.action = BootAction::kRecord;
    decision.sound = BuzzerSound::kRecorded;
    decision.should_draw = true;
    decision.new_prev_epoch = input.last_epoch;
    decision.new_last_epoch = effective_now;
    return decision;
}

DisplayText format_display(
    int64_t last_epoch,
    int64_t prev_epoch,
    bool clock_unset,
    bool low_battery,
    bool unsent) {
    DisplayText out;

    if (last_epoch > 0) {
        out.has_record = true;
        const JstDateTime last_jst = epoch_to_jst(last_epoch);
        char buf[64];

        std::snprintf(
            buf,
            sizeof(buf),
            "ごはん  %02d/%02d(%s)",
            last_jst.month,
            last_jst.day,
            weekday_ja(last_jst.weekday));
        out.header_label = buf;

        std::snprintf(buf, sizeof(buf), "%02d:%02d", last_jst.hour, last_jst.minute);
        out.main_time = buf;

        if (prev_epoch > 0) {
            const JstDateTime prev_jst = epoch_to_jst(prev_epoch);
            std::snprintf(
                buf,
                sizeof(buf),
                "その前  %02d/%02d %02d:%02d",
                prev_jst.month,
                prev_jst.day,
                prev_jst.hour,
                prev_jst.minute);
            out.prev_line = buf;
        }
    } else {
        out.has_record = false;
        out.header_label = "ごはん";
        out.main_time = "記録なし";
    }

    const auto add_mark = [&out](const char* mark) {
        if (!out.status_line.empty()) {
            out.status_line += "  ";
        }
        out.status_line += mark;
    };
    if (clock_unset) {
        add_mark("時計未設定");
    }
    if (unsent) {
        add_mark("未送信");
    }
    if (low_battery) {
        add_mark("充電して");
    }

    return out;
}

std::string format_iso_jst(int64_t utc_epoch) {
    const JstDateTime t = epoch_to_jst(utc_epoch);
    char buf[40];
    std::snprintf(
        buf,
        sizeof(buf),
        "%04d-%02d-%02dT%02d:%02d:%02d+09:00",
        t.year,
        t.month,
        t.day,
        t.hour,
        t.minute,
        t.second);
    return buf;
}

bool is_battery_low(float voltage_v, float threshold_v) {
    return voltage_v < threshold_v;
}

}  // namespace feeding
