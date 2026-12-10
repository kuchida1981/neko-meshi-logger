#include <M5Unified.h>

#include "buzzer.h"
#include "clock_sync.h"
#include "config.h"
#include "display_epd.h"
#include "feeding_logic.h"
#include "storage.h"
#include "wake_reason.h"

void setup() {
    Serial.begin(115200);

    auto cfg = M5.config();
    // The e-paper keeps its image without power. Clearing it on boot would wipe
    // the last feeding time even when nothing is redrawn (ignored repress).
    cfg.clear_display = false;
    M5.begin(cfg);
    M5.update();

    const bool woken_by_button = is_woken_by_power_button();

    const int16_t batt_mv = M5.Power.getBatteryVoltage();
    const float batt_v = static_cast<float>(batt_mv) / 1000.0f;
    const bool low_battery = feeding::is_battery_low(batt_v, config::kBatteryLowThresholdV);
    Serial.printf("[power] battery=%.3fV (low=%d)\n", batt_v, low_battery ? 1 : 0);

    const StoredState stored = load_stored_state();
    const RtcStatus rtc = read_rtc_status();

    const auto ntp_req = feeding::decide_ntp_sync(
        woken_by_button,
        rtc.voltage_ok,
        rtc.now_epoch,
        stored.last_ntp_epoch,
        config::kNtpResyncIntervalSec);

    bool ntp_succeeded = false;
    int64_t ntp_epoch = 0;
    if (ntp_req != feeding::NtpRequirement::kNotNeeded) {
        ntp_succeeded = sync_time_with_ntp(config::kWifiConnectTimeoutMs, ntp_epoch);
    }

    feeding::BootDecisionInput input;
    input.woken_by_button = woken_by_button;
    input.rtc_voltage_ok = rtc.voltage_ok;
    input.rtc_now_epoch = rtc.now_epoch;
    input.last_epoch = stored.last_epoch;
    input.prev_epoch = stored.prev_epoch;
    input.last_ntp_epoch = stored.last_ntp_epoch;
    input.ntp_succeeded = ntp_succeeded;
    input.ntp_epoch = ntp_epoch;
    input.ignore_window_sec = config::kFeedingIgnoreWindowSec;

    const feeding::BootDecision decision = feeding::evaluate_boot(input);

    if (decision.save_ntp_state) {
        save_last_ntp_epoch(decision.new_last_ntp_epoch);
    }

    if (decision.action == feeding::BootAction::kRecord) {
        save_feeding_epochs(decision.new_last_epoch, decision.new_prev_epoch);
    }

    if (decision.should_draw) {
        const auto display_text = feeding::format_display(
            decision.new_last_epoch,
            decision.new_prev_epoch,
            decision.show_clock_unset,
            low_battery);
        render_feeding_display(display_text);
    }

    play_buzzer(decision.sound);

    Serial.printf("[boot] action=%d, should_draw=%d, powering off\n",
                  static_cast<int>(decision.action),
                  decision.should_draw ? 1 : 0);
    Serial.flush();

    M5.Power.powerOff();
}

void loop() {
    // When USB-powered, CoreInk cannot turn off completely; stay idle.
    delay(1000);
}
