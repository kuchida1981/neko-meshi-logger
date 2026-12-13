#include <unity.h>

#include "feeding_logic.h"

namespace {

// 2026-12-08 00:00:00 JST = 2026-12-07 15:00:00 UTC
// Verified: 2026-12-08 is Tuesday (火).
constexpr int64_t k2026_12_08_00_00_JST = 1796655600LL;

int64_t jst_epoch(int day_offset, int hour, int min, int sec = 0) {
    return k2026_12_08_00_00_JST +
           static_cast<int64_t>(day_offset) * 86400LL +
           static_cast<int64_t>(hour) * 3600LL +
           static_cast<int64_t>(min) * 60LL +
           static_cast<int64_t>(sec);
}

}  // namespace

void setUp() {}
void tearDown() {}

// --- 2.1: Boot decision tests ---

void test_normal_button_wake_records_and_shifts_prev() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = true;
    in.last_ntp_epoch = jst_epoch(-1, 12, 0);
    in.last_epoch = jst_epoch(0, 7, 10);
    in.prev_epoch = jst_epoch(-1, 19, 0);
    in.rtc_now_epoch = jst_epoch(0, 13, 43);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kRecord),
                          static_cast<int>(out.action));
    TEST_ASSERT_TRUE(out.should_draw);
    TEST_ASSERT_FALSE(out.show_clock_unset);
    TEST_ASSERT_FALSE(out.save_ntp_state);
    TEST_ASSERT_EQUAL_INT64(in.rtc_now_epoch, out.new_last_epoch);
    TEST_ASSERT_EQUAL_INT64(in.last_epoch, out.new_prev_epoch);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BuzzerSound::kRecorded),
                          static_cast<int>(out.sound));
}

void test_first_button_wake_records_with_empty_prev() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = true;
    in.last_ntp_epoch = jst_epoch(0, 7, 0);
    in.last_epoch = 0;
    in.prev_epoch = 0;
    in.rtc_now_epoch = jst_epoch(0, 7, 10);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kRecord),
                          static_cast<int>(out.action));
    TEST_ASSERT_TRUE(out.should_draw);
    TEST_ASSERT_EQUAL_INT64(in.rtc_now_epoch, out.new_last_epoch);
    TEST_ASSERT_EQUAL_INT64(0, out.new_prev_epoch);
}

void test_repress_within_5_min_is_ignored() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = true;
    in.last_ntp_epoch = jst_epoch(0, 7, 0);
    in.last_epoch = jst_epoch(0, 13, 43);
    in.prev_epoch = jst_epoch(0, 7, 10);
    in.rtc_now_epoch = jst_epoch(0, 13, 46);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kIgnore),
                          static_cast<int>(out.action));
    TEST_ASSERT_FALSE(out.should_draw);
    TEST_ASSERT_EQUAL_INT64(in.last_epoch, out.new_last_epoch);
    TEST_ASSERT_EQUAL_INT64(in.prev_epoch, out.new_prev_epoch);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BuzzerSound::kIgnored),
                          static_cast<int>(out.sound));
}

void test_repress_at_exact_5_min_boundary_records() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = true;
    in.last_ntp_epoch = jst_epoch(0, 7, 0);
    in.last_epoch = jst_epoch(0, 13, 43);
    in.rtc_now_epoch = jst_epoch(0, 13, 48);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kRecord),
                          static_cast<int>(out.action));
}

void test_repress_after_5_min_records() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = true;
    in.last_ntp_epoch = jst_epoch(0, 7, 0);
    in.last_epoch = jst_epoch(0, 13, 43);
    in.rtc_now_epoch = jst_epoch(0, 13, 49);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kRecord),
                          static_cast<int>(out.action));
    TEST_ASSERT_EQUAL_INT64(in.rtc_now_epoch, out.new_last_epoch);
}

void test_clock_moved_backward_within_5_min_is_ignored() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = true;
    in.last_ntp_epoch = jst_epoch(0, 13, 43);
    in.last_epoch = jst_epoch(0, 13, 43, 30);
    in.prev_epoch = jst_epoch(0, 7, 10);
    in.rtc_now_epoch = jst_epoch(0, 13, 43, 0);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kIgnore),
                          static_cast<int>(out.action));
    TEST_ASSERT_FALSE(out.should_draw);
    TEST_ASSERT_EQUAL_INT64(in.last_epoch, out.new_last_epoch);
}

void test_clock_moved_backward_over_5_min_records() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = true;
    in.last_ntp_epoch = jst_epoch(0, 13, 30);
    in.last_epoch = jst_epoch(0, 13, 43);
    in.rtc_now_epoch = jst_epoch(0, 13, 30);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kRecord),
                          static_cast<int>(out.action));
    TEST_ASSERT_EQUAL_INT64(in.rtc_now_epoch, out.new_last_epoch);
    TEST_ASSERT_EQUAL_INT64(in.last_epoch, out.new_prev_epoch);
}

void test_non_button_wake_redraws_without_recording() {
    feeding::BootDecisionInput in;
    in.woken_by_button = false;
    in.rtc_voltage_ok = true;
    in.last_ntp_epoch = jst_epoch(0, 7, 0);
    in.last_epoch = jst_epoch(0, 7, 10);
    in.rtc_now_epoch = jst_epoch(0, 13, 43);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kRedrawOnly),
                          static_cast<int>(out.action));
    TEST_ASSERT_TRUE(out.should_draw);
    TEST_ASSERT_FALSE(out.show_clock_unset);
    TEST_ASSERT_EQUAL_INT64(in.last_epoch, out.new_last_epoch);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BuzzerSound::kNone),
                          static_cast<int>(out.sound));
}

void test_untrusted_clock_and_ntp_failure_shows_clock_unset() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = false;
    in.last_ntp_epoch = 0;
    in.last_epoch = jst_epoch(0, 7, 10);
    in.ntp_succeeded = false;

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kClockUnset),
                          static_cast<int>(out.action));
    TEST_ASSERT_TRUE(out.should_draw);
    TEST_ASSERT_TRUE(out.show_clock_unset);
    TEST_ASSERT_FALSE(out.save_ntp_state);
    TEST_ASSERT_EQUAL_INT64(in.last_epoch, out.new_last_epoch);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BuzzerSound::kNone),
                          static_cast<int>(out.sound));
}

void test_ntp_success_with_untrusted_rtc_records_and_saves_ntp_state() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = false;
    in.last_ntp_epoch = 0;
    in.last_epoch = jst_epoch(0, 7, 10);
    in.ntp_succeeded = true;
    in.ntp_epoch = jst_epoch(0, 13, 43);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kRecord),
                          static_cast<int>(out.action));
    TEST_ASSERT_TRUE(out.save_ntp_state);
    TEST_ASSERT_EQUAL_INT64(in.ntp_epoch, out.new_last_ntp_epoch);
    TEST_ASSERT_EQUAL_INT64(in.ntp_epoch, out.new_last_epoch);
    TEST_ASSERT_EQUAL_INT64(in.last_epoch, out.new_prev_epoch);
}

void test_ntp_success_followed_by_5min_ignore_still_saves_ntp_state() {
    feeding::BootDecisionInput in;
    in.woken_by_button = true;
    in.rtc_voltage_ok = false;
    in.last_ntp_epoch = 0;
    in.last_epoch = jst_epoch(0, 13, 40);
    in.ntp_succeeded = true;
    in.ntp_epoch = jst_epoch(0, 13, 43);

    const auto out = feeding::evaluate_boot(in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::BootAction::kIgnore),
                          static_cast<int>(out.action));
    TEST_ASSERT_FALSE(out.should_draw);
    TEST_ASSERT_TRUE(out.save_ntp_state);
    TEST_ASSERT_EQUAL_INT64(in.ntp_epoch, out.new_last_ntp_epoch);
    TEST_ASSERT_EQUAL_INT64(in.last_epoch, out.new_last_epoch);
}

// --- 2.2: NTP requirement tests ---

void test_ntp_not_needed_on_non_button_wake() {
    const auto req = feeding::decide_ntp_sync(
        false, false, jst_epoch(0, 10, 0), 0);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::NtpRequirement::kNotNeeded),
                          static_cast<int>(req));
}

void test_ntp_required_when_rtc_voltage_lost() {
    const auto req = feeding::decide_ntp_sync(
        true, false, jst_epoch(0, 10, 0), jst_epoch(-1, 10, 0));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::NtpRequirement::kRequired),
                          static_cast<int>(req));
}

void test_ntp_required_when_never_synced() {
    const auto req = feeding::decide_ntp_sync(
        true, true, jst_epoch(0, 10, 0), 0);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::NtpRequirement::kRequired),
                          static_cast<int>(req));
}

void test_ntp_optional_refresh_after_n_days() {
    const int64_t last_ntp = jst_epoch(0, 10, 0);
    const int64_t now_14d = last_ntp + 14 * 86400LL;
    const auto req = feeding::decide_ntp_sync(true, true, now_14d, last_ntp);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::NtpRequirement::kOptionalRefresh),
                          static_cast<int>(req));
}

void test_ntp_not_needed_before_n_days() {
    const int64_t last_ntp = jst_epoch(0, 10, 0);
    const int64_t now_before = last_ntp + 14 * 86400LL - 1;
    const auto req = feeding::decide_ntp_sync(true, true, now_before, last_ntp);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(feeding::NtpRequirement::kNotNeeded),
                          static_cast<int>(req));
}

// --- 2.3: Display formatting tests ---

void test_format_display_with_two_records() {
    const auto disp = feeding::format_display(
        jst_epoch(0, 13, 43), jst_epoch(0, 7, 10), false, false);
    TEST_ASSERT_TRUE(disp.has_record);
    TEST_ASSERT_EQUAL_STRING("ごはん  12/08(火)", disp.header_label.c_str());
    TEST_ASSERT_EQUAL_STRING("13:43", disp.main_time.c_str());
    TEST_ASSERT_EQUAL_STRING("その前  12/08 07:10", disp.prev_line.c_str());
    TEST_ASSERT_EQUAL_STRING("", disp.status_line.c_str());
}

void test_format_display_jst_midnight_boundary() {
    // 2026-12-07 23:59 JST -> 月曜, 2026-12-08 00:00 JST -> 火曜
    const auto disp = feeding::format_display(
        jst_epoch(0, 0, 0), jst_epoch(0, 0, -1), false, false);
    TEST_ASSERT_EQUAL_STRING("ごはん  12/08(火)", disp.header_label.c_str());
    TEST_ASSERT_EQUAL_STRING("00:00", disp.main_time.c_str());
    TEST_ASSERT_EQUAL_STRING("その前  12/07 23:59", disp.prev_line.c_str());
}

void test_format_display_without_prev() {
    const auto disp = feeding::format_display(
        jst_epoch(0, 13, 43), 0, false, false);
    TEST_ASSERT_TRUE(disp.has_record);
    TEST_ASSERT_EQUAL_STRING("", disp.prev_line.c_str());
}

void test_format_display_no_records() {
    const auto disp = feeding::format_display(0, 0, false, false);
    TEST_ASSERT_FALSE(disp.has_record);
    TEST_ASSERT_EQUAL_STRING("ごはん", disp.header_label.c_str());
    TEST_ASSERT_EQUAL_STRING("記録なし", disp.main_time.c_str());
    TEST_ASSERT_EQUAL_STRING("", disp.prev_line.c_str());
}

void test_format_display_status_flags_combinations() {
    TEST_ASSERT_EQUAL_STRING(
        "時計未設定",
        feeding::format_display(0, 0, true, false).status_line.c_str());
    TEST_ASSERT_EQUAL_STRING(
        "充電して",
        feeding::format_display(0, 0, false, true).status_line.c_str());
    TEST_ASSERT_EQUAL_STRING(
        "時計未設定  充電して",
        feeding::format_display(0, 0, true, true).status_line.c_str());
}

void test_battery_low_threshold() {
    TEST_ASSERT_TRUE(feeding::is_battery_low(3.49f, 3.5f));
    TEST_ASSERT_FALSE(feeding::is_battery_low(3.50f, 3.5f));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_normal_button_wake_records_and_shifts_prev);
    RUN_TEST(test_first_button_wake_records_with_empty_prev);
    RUN_TEST(test_repress_within_5_min_is_ignored);
    RUN_TEST(test_repress_at_exact_5_min_boundary_records);
    RUN_TEST(test_repress_after_5_min_records);
    RUN_TEST(test_clock_moved_backward_within_5_min_is_ignored);
    RUN_TEST(test_clock_moved_backward_over_5_min_records);
    RUN_TEST(test_non_button_wake_redraws_without_recording);
    RUN_TEST(test_untrusted_clock_and_ntp_failure_shows_clock_unset);
    RUN_TEST(test_ntp_success_with_untrusted_rtc_records_and_saves_ntp_state);
    RUN_TEST(test_ntp_success_followed_by_5min_ignore_still_saves_ntp_state);
    RUN_TEST(test_ntp_not_needed_on_non_button_wake);
    RUN_TEST(test_ntp_required_when_rtc_voltage_lost);
    RUN_TEST(test_ntp_required_when_never_synced);
    RUN_TEST(test_ntp_optional_refresh_after_n_days);
    RUN_TEST(test_ntp_not_needed_before_n_days);
    RUN_TEST(test_format_display_with_two_records);
    RUN_TEST(test_format_display_jst_midnight_boundary);
    RUN_TEST(test_format_display_without_prev);
    RUN_TEST(test_format_display_no_records);
    RUN_TEST(test_format_display_status_flags_combinations);
    RUN_TEST(test_battery_low_threshold);
    return UNITY_END();
}
