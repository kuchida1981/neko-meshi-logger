#include "send_logic.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace feeding {
namespace {

constexpr uint8_t kQueueFormatVersion = 1;
constexpr size_t kHeaderSize = 2;
constexpr size_t kEntrySize = 10;  // int64 epoch + int16 mV

void put_le(std::vector<uint8_t>& out, uint64_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
    }
}

uint64_t get_le(const uint8_t* data, int bytes) {
    uint64_t value = 0;
    for (int i = 0; i < bytes; ++i) {
        value |= static_cast<uint64_t>(data[i]) << (8 * i);
    }
    return value;
}

}  // namespace

size_t max_serialized_queue_size(size_t capacity) {
    return kHeaderSize + capacity * kEntrySize;
}

size_t enqueue(SendQueue& queue, const SendEvent& event, size_t capacity) {
    queue.push_back(event);
    size_t dropped = 0;
    while (queue.size() > capacity) {
        queue.erase(queue.begin());
        ++dropped;
    }
    return dropped;
}

std::vector<uint8_t> serialize_queue(const SendQueue& queue) {
    std::vector<uint8_t> out;
    out.reserve(kHeaderSize + queue.size() * kEntrySize);
    out.push_back(kQueueFormatVersion);
    out.push_back(static_cast<uint8_t>(queue.size()));
    for (const SendEvent& e : queue) {
        put_le(out, static_cast<uint64_t>(e.fed_epoch), 8);
        put_le(out, static_cast<uint16_t>(e.battery_mv), 2);
    }
    return out;
}

bool deserialize_queue(const uint8_t* data, size_t length, SendQueue& out, size_t capacity) {
    out.clear();
    if (data == nullptr || length < kHeaderSize || data[0] != kQueueFormatVersion) {
        return false;
    }
    const size_t count = data[1];
    if (count > capacity || length != kHeaderSize + count * kEntrySize) {
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* p = data + kHeaderSize + i * kEntrySize;
        SendEvent e;
        e.fed_epoch = static_cast<int64_t>(get_le(p, 8));
        e.battery_mv = static_cast<int16_t>(static_cast<uint16_t>(get_le(p + 8, 2)));
        out.push_back(e);
    }
    return true;
}

SendOutcome classify_response(int http_status) {
    if (http_status == 200) {
        return SendOutcome::kSent;
    }
    if (http_status == 400) {
        return SendOutcome::kDrop;
    }
    return SendOutcome::kKeepAndStop;
}

FlushResult flush_queue(
    SendQueue& queue,
    size_t max_items,
    uint32_t total_timeout_ms,
    const std::function<int(const SendEvent&, uint32_t remaining_ms)>& send,
    const std::function<uint32_t()>& now_ms) {
    FlushResult result;
    const uint32_t start = now_ms();
    size_t attempted = 0;

    while (!queue.empty()) {
        if (attempted >= max_items) {
            result.stopped_early = true;
            break;
        }
        const uint32_t elapsed = now_ms() - start;  // unsigned: safe across wrap-around
        if (elapsed >= total_timeout_ms) {
            result.stopped_early = true;
            break;
        }

        const int status = send(queue.front(), total_timeout_ms - elapsed);
        ++attempted;

        const SendOutcome outcome = classify_response(status);
        if (outcome == SendOutcome::kKeepAndStop) {
            result.stopped_early = true;
            break;
        }
        queue.erase(queue.begin());
        if (outcome == SendOutcome::kSent) {
            ++result.sent;
        } else {
            ++result.dropped;
        }
    }
    return result;
}

namespace {

bool is_sendable_text(const char* version, size_t max_length) {
    if (version == nullptr || version[0] == '\0' || std::strlen(version) > max_length) {
        return false;
    }
    for (const char* p = version; *p != '\0'; ++p) {
        const unsigned char c = static_cast<unsigned char>(*p);
        if (c <= 0x20 || c >= 0x7F || c == '"' || c == '\\') {
            return false;
        }
    }
    return true;
}

}  // namespace

bool build_event_json(const SendEvent& event, const char* device, std::string& out,
                      const char* fw_version, const char* diag) {
    out.clear();
    if (device == nullptr) {
        return false;
    }
    const size_t len = std::strlen(device);
    if (len < 1 || len > 32) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(device[i]);
        if (c < 0x20 || c == 0x7F || c == '"' || c == '\\') {
            return false;
        }
    }

    std::string json = "{\"fed_at\":\"" + format_iso_jst(event.fed_epoch) + "\",\"device\":\"" + device + "\"";
    if (event.battery_mv >= kBatteryMinMv && event.battery_mv <= kBatteryMaxMv) {
        const int centivolts = (event.battery_mv + 5) / 10;  // two decimals, rounded
        char buf[24];
        std::snprintf(buf, sizeof(buf), ",\"battery_v\":%d.%02d", centivolts / 100, centivolts % 100);
        json += buf;
    }
    if (is_sendable_text(fw_version, SIZE_MAX)) {
        json += ",\"fw_version\":\"";
        json += fw_version;
        json += "\"";
    }
    if (is_sendable_text(diag, kDiagMaxLength)) {
        json += ",\"diag\":\"";
        json += diag;
        json += "\"";
    }
    json += "}";
    out = json;
    return true;
}

bool should_send(BootAction action) {
    return action == BootAction::kRecord;
}

bool should_redraw_after_send(bool mark_shown, bool unsent_remaining) {
    return mark_shown != unsent_remaining;
}

BuzzerSound sound_after_send(bool unsent_remaining) {
    return unsent_remaining ? BuzzerSound::kRecordedUnsent : BuzzerSound::kRecorded;
}


std::string format_failure(const SendFailure& failure) {
    if (!failure.present) {
        return "";
    }
    char buf[32];
    if (failure.wifi) {
        std::snprintf(buf, sizeof(buf), "W/%lu", static_cast<unsigned long>(failure.ms));
    } else {
        std::snprintf(buf, sizeof(buf), "%d/%lu", failure.code, static_cast<unsigned long>(failure.ms));
    }
    return buf;
}

bool parse_failure(const char* text, SendFailure& out) {
    out = SendFailure{};
    if (text == nullptr || text[0] == '\0') {
        return false;
    }
    SendFailure parsed;
    const char* p = text;
    char* end = nullptr;
    if (*p == 'W') {
        parsed.wifi = true;
        ++p;
    } else {
        const long code = std::strtol(p, &end, 10);
        if (end == p || code < -100000 || code > 100000) {
            return false;
        }
        parsed.code = static_cast<int>(code);
        p = end;
    }
    if (*p != '/') {
        return false;
    }
    ++p;
    if (*p < '0' || *p > '9') {
        return false;
    }
    const unsigned long ms = std::strtoul(p, &end, 10);
    if (*end != '\0' || ms > 0xFFFFFFFFUL) {
        return false;
    }
    parsed.ms = static_cast<uint32_t>(ms);
    parsed.present = true;
    out = parsed;
    return true;
}

std::string format_diag(const DiagInfo& info) {
    std::string out;
    const auto add = [&out](const std::string& part) {
        if (!out.empty()) {
            out += ";";
        }
        out += part;
    };
    if (info.queue_depth >= 0) {
        add("q=" + std::to_string(info.queue_depth));
    }
    if (info.wifi_ms >= 0) {
        add("wifi=" + std::to_string(static_cast<long long>(info.wifi_ms)));
    }
    if (info.last_failure.present) {
        add("err=" + format_failure(info.last_failure));
    }
    return out.size() > kDiagMaxLength ? std::string() : out;
}

SessionResult flush_queue_with_diag(
    SendQueue& queue,
    size_t max_items,
    uint32_t total_timeout_ms,
    const std::string& diag,
    const std::function<int(const SendEvent&, const char* diag, uint32_t remaining_ms)>& send,
    const std::function<uint32_t()>& now_ms) {
    SessionResult session;
    bool first = true;
    session.flush = flush_queue(
        queue, max_items, total_timeout_ms,
        [&](const SendEvent& event, uint32_t remaining_ms) {
            const bool carries_diag = first && !diag.empty();
            const uint32_t t0 = now_ms();
            const int status = send(event, carries_diag ? diag.c_str() : nullptr, remaining_ms);
            const uint32_t took = now_ms() - t0;
            if (carries_diag && status == 200) {
                session.diag_delivered = true;
            }
            first = false;
            if (classify_response(status) == SendOutcome::kKeepAndStop) {
                session.failure.present = true;
                session.failure.wifi = false;
                session.failure.code = status;
                session.failure.ms = took;
            }
            return status;
        },
        now_ms);
    return session;
}

}  // namespace feeding
