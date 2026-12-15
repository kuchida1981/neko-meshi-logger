#pragma once

#include <cstdint>

struct RtcStatus {
    bool voltage_ok = false;
    int64_t now_epoch = 0;
};

// Reads BM8563 voltage-low flag and current UTC epoch from RTC.
RtcStatus read_rtc_status();

// One Wi-Fi connection per boot (spec: device-clock). NTP and sending share it.
// The connection is attempted at most once; later connect() calls return the
// first result, so a failed boot never retries.
class WifiSession {
public:
    bool connect(uint32_t timeout_ms);
    bool connected() const { return state_ == State::kConnected; }
    // How long the one connection attempt took (also when it timed out);
    // 0 until connect() has been called.
    uint32_t connect_ms() const { return connect_ms_; }
    // Disconnects and turns Wi-Fi off. Safe to call when never connected.
    void close();

private:
    enum class State { kNotTried, kConnected, kFailed, kClosed };
    State state_ = State::kNotTried;
    uint32_t connect_ms_ = 0;
};

// Connects the session if it was not tried yet, waits for a real SNTP answer
// within ntp_timeout_ms, and writes the result to the RTC. The session stays
// open. Returns true on success with out_epoch set.
bool sync_time_with_ntp(
    WifiSession& wifi,
    uint32_t connect_timeout_ms,
    uint32_t ntp_timeout_ms,
    int64_t& out_epoch);
