#include "clock_sync.h"

#include <M5Unified.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <atomic>
#include <cstdlib>
#include <ctime>

#include "config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h not found; falling back to secrets.example.h"
#include "secrets.example.h"
#endif

namespace {

constexpr int64_t kMinValidEpoch = 1700000000LL;  // 2023-11-14 UTC

void ensure_utc_tz() {
    setenv("TZ", "UTC0", 1);
    tzset();
}

int64_t rtc_datetime_to_epoch(const m5::rtc_datetime_t& dt) {
    if (dt.date.year < 2000 || dt.date.month < 1 || dt.date.month > 12 ||
        dt.date.date < 1 || dt.date.date > 31) {
        return 0;
    }

    ensure_utc_tz();
    std::tm t{};
    t.tm_year = dt.date.year - 1900;
    t.tm_mon = dt.date.month - 1;
    t.tm_mday = dt.date.date;
    t.tm_hour = dt.time.hours;
    t.tm_min = dt.time.minutes;
    t.tm_sec = dt.time.seconds;
    t.tm_isdst = 0;

    const std::time_t epoch = std::mktime(&t);
    return epoch > 0 ? static_cast<int64_t>(epoch) : 0;
}

}  // namespace

RtcStatus read_rtc_status() {
    RtcStatus status;
    const bool volt_low = M5.Rtc.getVoltLow();

    const auto dt = M5.Rtc.getDateTime();
    status.now_epoch = rtc_datetime_to_epoch(dt);
    // A failed I2C read yields epoch 0; trusting it would record 0 as the last feeding.
    status.voltage_ok = !volt_low && (status.now_epoch >= kMinValidEpoch);

    Serial.printf("[rtc] volt_low=%d, epoch=%lld\n",
                  volt_low ? 1 : 0,
                  static_cast<long long>(status.now_epoch));
    return status;
}

namespace {

std::atomic<bool> g_sntp_synced{false};

void on_sntp_synced(struct timeval*) {
    g_sntp_synced = true;
}

}  // namespace

bool WifiSession::connect(uint32_t timeout_ms) {
    if (state_ != State::kNotTried) {
        return connected();
    }

    Serial.println("[wifi] connecting...");
    // Keep the credentials in RAM only. By default the Arduino core stores the
    // Wi-Fi config in NVS on every begin(). This must come before the first
    // WiFi.mode(), which initializes the driver.
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    const uint32_t start_ms = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start_ms) < timeout_ms) {
        delay(100);
    }

    connect_ms_ = millis() - start_ms;
    if (WiFi.status() == WL_CONNECTED) {
        state_ = State::kConnected;
        Serial.printf("[wifi] connected (%lu ms)\n", static_cast<unsigned long>(connect_ms_));
    } else {
        state_ = State::kFailed;
        Serial.println("[wifi] connect timed out");
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    }
    return connected();
}

void WifiSession::close() {
    // Wi-Fi was never started (kNotTried) or was already shut down (kFailed).
    if (state_ == State::kConnected) {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    }
    if (state_ == State::kConnected || state_ == State::kNotTried) {
        state_ = State::kClosed;
    }
}

bool sync_time_with_ntp(
    WifiSession& wifi,
    uint32_t connect_timeout_ms,
    uint32_t ntp_timeout_ms,
    int64_t& out_epoch) {
    out_epoch = 0;
    ensure_utc_tz();

    if (!wifi.connect(connect_timeout_ms)) {
        Serial.println("[ntp] no Wi-Fi; sync skipped");
        return false;
    }

    // The system clock is already seeded from the RTC at boot, so "time looks
    // valid" proves nothing. Wait for the SNTP callback instead.
    g_sntp_synced = false;
    sntp_set_time_sync_notification_cb(on_sntp_synced);
    configTzTime("UTC0", config::kNtpServerPrimary, config::kNtpServerSecondary);

    const uint32_t start_ms = millis();
    while (!g_sntp_synced && (millis() - start_ms) < ntp_timeout_ms) {
        delay(50);
    }
    if (!g_sntp_synced) {
        Serial.println("[ntp] sync timed out or failed");
        return false;
    }

    const std::time_t now = std::time(nullptr);
    if (now < kMinValidEpoch) {
        Serial.println("[ntp] implausible time from NTP; ignored");
        return false;
    }
    std::tm utc_tm{};
    gmtime_r(&now, &utc_tm);
    if (!M5.Rtc.setDateTime(&utc_tm)) {
        Serial.println("[ntp] failed to write RTC");
        return false;
    }
    out_epoch = static_cast<int64_t>(now);
    Serial.printf("[ntp] synced epoch=%lld\n", static_cast<long long>(out_epoch));
    return true;
}
