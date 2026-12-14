#include "send_logic.h"

#include <cstdio>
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

bool is_sendable_fw_version(const char* version) {
    if (version == nullptr || version[0] == '\0') {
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
                      const char* fw_version) {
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
    if (is_sendable_fw_version(fw_version)) {
        json += ",\"fw_version\":\"";
        json += fw_version;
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

}  // namespace feeding
