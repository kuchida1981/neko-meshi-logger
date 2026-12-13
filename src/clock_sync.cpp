#include "clock_sync.h"

#include <M5Unified.h>
#include <WiFi.h>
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

bool sync_time_with_ntp(uint32_t timeout_ms, int64_t& out_epoch) {
    out_epoch = 0;
    ensure_utc_tz();

    Serial.println("[ntp] starting Wi-Fi connection...");
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    const uint32_t start_ms = millis();
    bool ntp_configured = false;
    bool synced = false;

    while ((millis() - start_ms) < timeout_ms) {
        if (WiFi.status() == WL_CONNECTED) {
            if (!ntp_configured) {
                Serial.println("[ntp] Wi-Fi connected, querying NTP...");
                configTzTime("UTC0", config::kNtpServerPrimary, config::kNtpServerSecondary);
                ntp_configured = true;
            }
            const std::time_t now = std::time(nullptr);
            if (now >= kMinValidEpoch) {
                std::tm utc_tm{};
                gmtime_r(&now, &utc_tm);
                if (M5.Rtc.setDateTime(&utc_tm)) {
                    out_epoch = static_cast<int64_t>(now);
                    synced = true;
                    Serial.printf("[ntp] synced epoch=%lld\n",
                                  static_cast<long long>(out_epoch));
                } else {
                    Serial.println("[ntp] failed to write RTC");
                }
                break;
            }
        }
        delay(100);
    }

    if (!synced) {
        Serial.println("[ntp] sync timed out or failed");
    }

    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    return synced;
}
