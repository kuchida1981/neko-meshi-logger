#include <M5Unified.h>

#include "buzzer.h"
#include "clock_sync.h"
#include "config.h"
#include "display_epd.h"
#include "feeding_logic.h"
#include "firmware_version.h"
#include "send_logic.h"
#include "storage.h"
#include "wake_reason.h"
#include "webhook_client.h"

namespace {

// The device name sent to the webhook. A build flag can override it so that
// test sends do not look like real feedings (e.g. -DDEVICE_NAME_OVERRIDE='"dev"').
#ifdef DEVICE_NAME_OVERRIDE
constexpr const char* kSendDeviceName = DEVICE_NAME_OVERRIDE;
#else
constexpr const char* kSendDeviceName = config::kDeviceName;
#endif

// Sends the queue oldest first (spec: feeding-send). Wi-Fi must be connected.
// `diag` goes with the first record only (spec: feeding-send, "診断情報").
feeding::SessionResult send_queued(feeding::SendQueue& queue, const std::string& diag) {
    WebhookClient client;
    const auto session = feeding::flush_queue_with_diag(
        queue,
        config::kSendMaxItemsPerBoot,
        config::kSendTotalTimeoutMs,
        diag,
        [&client](const feeding::SendEvent& event, const char* event_diag, uint32_t remaining_ms) {
            std::string body;
            if (!feeding::build_event_json(event, kSendDeviceName, body, FW_VERSION, event_diag)) {
                Serial.println("[send] invalid device name; nothing sent");
                return -1;
            }
            const uint32_t timeout_ms =
                remaining_ms < config::kSendRequestTimeoutMs ? remaining_ms : config::kSendRequestTimeoutMs;
            const uint32_t t0 = millis();
            const int status = client.post(body.c_str(), timeout_ms);
            Serial.printf("[send] fed_epoch=%lld status=%d (%lu ms)\n",
                          static_cast<long long>(event.fed_epoch), status,
                          static_cast<unsigned long>(millis() - t0));
            if (status == 400) {
                Serial.println("[send] 400: the record is dropped");
            }
            return status;
        },
        []() { return static_cast<uint32_t>(millis()); });
    client.stop();
    const auto& result = session.flush;
    Serial.printf("[send] sent=%u dropped=%u remaining=%u stopped_early=%d\n",
                  static_cast<unsigned>(result.sent), static_cast<unsigned>(result.dropped),
                  static_cast<unsigned>(queue.size()), result.stopped_early ? 1 : 0);
    return session;
}

}  // namespace

void setup() {
    Serial.begin(115200);
    Serial.printf("[boot] version=%s\n", FW_VERSION);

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
    feeding::SendQueue queue = load_send_queue();
    Serial.printf("[queue] %u unsent\n", static_cast<unsigned>(queue.size()));

    const auto ntp_req = feeding::decide_ntp_sync(
        woken_by_button,
        rtc.voltage_ok,
        rtc.now_epoch,
        stored.last_ntp_epoch,
        config::kNtpResyncIntervalSec);

    // One Wi-Fi connection per boot, shared by the time sync and the sending.
    WifiSession wifi;

    // A clock that cannot be trusted must be fixed before anything is recorded.
    // kOptionalRefresh (periodic resync) is currently unused; the clock is
    // resynced during the sending session below.
    bool ntp_succeeded = false;
    int64_t ntp_epoch = 0;
    if (ntp_req == feeding::NtpRequirement::kRequired) {
        ntp_succeeded = sync_time_with_ntp(
            wifi, config::kWifiConnectTimeoutMs, config::kNtpSyncTimeoutMs, ntp_epoch);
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

    // Unsent feedings that were already waiting before this press decide the
    // mark of the first draw.
    const bool backlog_before = !queue.empty();

    if (decision.action == feeding::BootAction::kRecord) {
        save_feeding_epochs(decision.new_last_epoch, decision.new_prev_epoch);
        // Queue the feeding before sending, so it survives a power loss mid-send.
        const size_t dropped = feeding::enqueue(
            queue, feeding::SendEvent{decision.new_last_epoch, batt_mv},
            config::kSendQueueCapacity);
        if (dropped > 0) {
            Serial.printf("[queue] full: dropped %u oldest\n", static_cast<unsigned>(dropped));
        }
        save_send_queue(queue);
        // The record is safe on the device: acknowledge the press now, before the
        // slow display refresh and Wi-Fi. Not waited for (spec: feeding-sound).
        play_confirm_beep();
    }

    const bool will_send = feeding::should_send(decision.action);
    // For a recorded feeding the first draw shows the earlier backlog; the new
    // record counts only after the send attempt. Other draws show the queue as is.
    const bool mark_first_draw = will_send ? backlog_before : !queue.empty();

    if (decision.should_draw) {
        render_feeding_display(feeding::format_display(
            decision.new_last_epoch,
            decision.new_prev_epoch,
            decision.show_clock_unset,
            low_battery,
            mark_first_draw));
    }

    feeding::BuzzerSound sound = decision.sound;

    if (will_send) {
        if (wifi.connect(config::kWifiConnectTimeoutMs)) {
            // The failure of an earlier send goes out with this one (diag "err").
            const feeding::SendFailure earlier_failure = load_last_failure();
            feeding::DiagInfo info;
            info.queue_depth = static_cast<int>(queue.size());
            info.wifi_ms = wifi.connect_ms();
            info.last_failure = earlier_failure;
            const std::string diag = feeding::format_diag(info);
            Serial.printf("[diag] %s\n", diag.c_str());

            const feeding::SessionResult session = send_queued(queue, diag);
            save_send_queue(queue);

            // NVS is written only after a failure, or to drop a failure that arrived.
            if (session.failure.present) {
                save_last_failure(session.failure);
            } else if (session.diag_delivered && earlier_failure.present) {
                clear_last_failure();
            }

            // Time sync rides on the same connection (spec: device-clock,
            // "送信でつないだときも時刻を合わせる"). It runs on every send session,
            // regardless of the N-day interval, because the connection is already
            // open. It runs after the send so a slow NTP never delays the record.
            if (!ntp_succeeded) {
                int64_t epoch = 0;
                if (sync_time_with_ntp(
                        wifi, config::kWifiConnectTimeoutMs, config::kNtpSyncTimeoutMs, epoch)) {
                    save_last_ntp_epoch(epoch);
                }
            }
        } else {
            feeding::SendFailure failure;
            failure.present = true;
            failure.wifi = true;
            failure.ms = wifi.connect_ms();
            save_last_failure(failure);
        }

        const bool unsent_remaining = !queue.empty();
        if (feeding::should_redraw_after_send(mark_first_draw, unsent_remaining)) {
            render_feeding_display(feeding::format_display(
                decision.new_last_epoch,
                decision.new_prev_epoch,
                decision.show_clock_unset,
                low_battery,
                unsent_remaining));
        }
        sound = feeding::sound_after_send(unsent_remaining);
    }
    wifi.close();

    play_buzzer(sound);

    Serial.printf("[boot] action=%d, should_draw=%d, elapsed=%lu ms, powering off\n",
                  static_cast<int>(decision.action),
                  decision.should_draw ? 1 : 0,
                  static_cast<unsigned long>(millis()));
    Serial.flush();

    M5.Power.powerOff();
}

void loop() {
    // When USB-powered, CoreInk cannot turn off completely; stay idle.
    delay(1000);
}
