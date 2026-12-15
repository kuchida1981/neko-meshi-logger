#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "feeding_logic.h"

// Pure logic for sending recorded feedings to the webhook (spec: feeding-send).
// Nothing here touches Wi-Fi, NVS or the clock, so it runs in native tests.

namespace feeding {

// One recorded feeding waiting to be sent.
struct SendEvent {
    int64_t fed_epoch = 0;    // UTC epoch seconds of the press
    int16_t battery_mv = 0;   // battery voltage at the press in mV; <= 0 when unknown
};

// Unsent feedings, oldest first.
using SendQueue = std::vector<SendEvent>;

constexpr size_t kDefaultQueueCapacity = 64;
// The serialized count is one byte, so a queue never holds more than this.
constexpr size_t kMaxQueueCapacity = 255;
constexpr size_t kDefaultMaxItemsPerBoot = 8;
constexpr uint32_t kDefaultTotalTimeoutMs = 15000;

// Webhook schema bounds for battery_v (mV).
constexpr int kBatteryMinMv = 2500;
constexpr int kBatteryMaxMv = 4500;

// Appends an event; while the queue is over capacity the oldest events are
// dropped. Returns how many were dropped.
size_t enqueue(SendQueue& queue, const SendEvent& event, size_t capacity = kDefaultQueueCapacity);

// Largest serialized size of a queue holding `capacity` events (header + entries).
size_t max_serialized_queue_size(size_t capacity);

// Byte layout: [version=1][count] then per event int64 epoch + int16 mV, little endian.
std::vector<uint8_t> serialize_queue(const SendQueue& queue);

// Restores a queue. Returns false and leaves `out` empty when the data is
// malformed (wrong version, count above capacity, or a length mismatch).
bool deserialize_queue(
    const uint8_t* data,
    size_t length,
    SendQueue& out,
    size_t capacity = kDefaultQueueCapacity);

// What to do with a queued event after the server answered.
enum class SendOutcome {
    kSent,         // 200: remove it and go on
    kDrop,         // 400: retrying cannot fix it; remove it and go on
    kKeepAndStop,  // anything else (403, 5xx, transport failure, unexpected): keep it, stop
};

// `http_status` is the HTTP status, or a negative value for transport failures.
SendOutcome classify_response(int http_status);

struct FlushResult {
    size_t sent = 0;
    size_t dropped = 0;
    bool stopped_early = false;  // a failure, the item limit, or the time limit ended the run
};

// Sends queued events oldest first. `send` returns the HTTP status (or a
// negative value) and receives the time left in the total budget so the caller
// can bound a single request. `now_ms` is a monotonic millisecond clock.
// At most `max_items` events are attempted, within `total_timeout_ms`.
FlushResult flush_queue(
    SendQueue& queue,
    size_t max_items,
    uint32_t total_timeout_ms,
    const std::function<int(const SendEvent&, uint32_t remaining_ms)>& send,
    const std::function<uint32_t()>& now_ms);

// Builds the JSON body for one event. battery_v is left out when unknown or
// outside the schema range. Returns false (and an empty `out`) when `device`
// is not 1-32 plain characters without quotes, backslashes or control chars.
// fw_version is added when it is non-empty printable ASCII without spaces,
// quotes or backslashes (e.g. "0.3.0", "unknown", "0.2.1-3-g1a2b3c4-dirty");
// otherwise it is left out and the record is still sent.
// diag (spec: feeding-send) is added under the same rules, and only when it is
// at most kDiagMaxLength characters; otherwise it is left out too.
bool build_event_json(const SendEvent& event, const char* device, std::string& out,
                      const char* fw_version = nullptr, const char* diag = nullptr);

// --- Diagnostics (spec: feeding-send, "診断情報") ---

// The webhook schema allows 1-128 characters; a longer value would be a 400.
constexpr size_t kDiagMaxLength = 128;

// A failed attempt to send, kept in NVS until it can be reported.
struct SendFailure {
    bool present = false;
    bool wifi = false;  // Wi-Fi did not connect; `code` is not used
    int code = 0;       // HTTP status, or a negative HTTP client error
    uint32_t ms = 0;    // how long the attempt took
};

struct DiagInfo {
    int queue_depth = -1;      // unsent feedings before the send; < 0 when unknown
    int64_t wifi_ms = -1;      // Wi-Fi connect time; < 0 when unknown
    SendFailure last_failure;  // the earlier failure, if any
};

// "q=2;wifi=3400;err=-11/5003". Unknown parts are left out. Returns "" when
// nothing is known or the text would exceed kDiagMaxLength.
std::string format_diag(const DiagInfo& info);

// "-11/5003", or "W/10000" for a Wi-Fi failure. "" when not present.
std::string format_failure(const SendFailure& failure);

// Reads what format_failure wrote. Returns false (and an absent `out`) when
// the text is empty or malformed.
bool parse_failure(const char* text, SendFailure& out);

struct SessionResult {
    FlushResult flush;
    SendFailure failure;         // the last failed attempt of this session, if any
    bool diag_delivered = false; // the first event, which carried diag, got a 200
};

// Like flush_queue, but `diag` (when not empty) goes with the first attempted
// event only. `send` receives it as a C string, or nullptr for the others.
// A failure is an answer other than 200 or 400, or no answer.
SessionResult flush_queue_with_diag(
    SendQueue& queue,
    size_t max_items,
    uint32_t total_timeout_ms,
    const std::string& diag,
    const std::function<int(const SendEvent&, const char* diag, uint32_t remaining_ms)>& send,
    const std::function<uint32_t()>& now_ms);

// Sending is only attempted for a recorded feeding.
bool should_send(BootAction action);

// Redraw only when the "未送信" mark has to change after sending.
bool should_redraw_after_send(bool mark_shown, bool unsent_remaining);

// One beep when nothing is left unsent, three when unsent feedings remain.
BuzzerSound sound_after_send(bool unsent_remaining);

}  // namespace feeding
