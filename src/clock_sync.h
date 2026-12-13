#pragma once

#include <cstdint>

struct RtcStatus {
    bool voltage_ok = false;
    int64_t now_epoch = 0;
};

// Reads BM8563 voltage-low flag and current UTC epoch from RTC.
RtcStatus read_rtc_status();

// Connects to Wi-Fi, fetches UTC time via NTP within timeout_ms, updates RTC,
// and disconnects Wi-Fi. Returns true on success with out_epoch set.
bool sync_time_with_ntp(uint32_t timeout_ms, int64_t& out_epoch);
