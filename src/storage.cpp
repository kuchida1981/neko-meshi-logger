#include "storage.h"

#include <Arduino.h>
#include <Preferences.h>

#include <vector>

#include "config.h"

static_assert(config::kSendQueueCapacity > 0 &&
                  config::kSendQueueCapacity <= static_cast<int>(feeding::kMaxQueueCapacity),
              "config::kSendQueueCapacity must fit the 1-byte count of the stored queue (1..255)");

StoredState load_stored_state() {
    StoredState state;
    Preferences prefs;
    if (prefs.begin(config::kNvsNamespace, true)) {
        state.last_epoch = prefs.getLong64(config::kNvsKeyLastEpoch, 0);
        state.prev_epoch = prefs.getLong64(config::kNvsKeyPrevEpoch, 0);
        state.last_ntp_epoch = prefs.getLong64(config::kNvsKeyLastNtpEpoch, 0);
        prefs.end();
    }
    return state;
}

void save_feeding_epochs(int64_t last_epoch, int64_t prev_epoch) {
    Preferences prefs;
    if (prefs.begin(config::kNvsNamespace, false)) {
        const size_t last_written = prefs.putLong64(config::kNvsKeyLastEpoch, last_epoch);
        const size_t prev_written = prefs.putLong64(config::kNvsKeyPrevEpoch, prev_epoch);
        prefs.end();
        if (last_written == 0 || prev_written == 0) {
            Serial.println("[nvs] failed to write feeding epochs");
        }
    } else {
        Serial.println("[nvs] failed to open namespace for writing (feeding epochs)");
    }
}

void save_last_ntp_epoch(int64_t last_ntp_epoch) {
    Preferences prefs;
    if (prefs.begin(config::kNvsNamespace, false)) {
        const size_t written = prefs.putLong64(config::kNvsKeyLastNtpEpoch, last_ntp_epoch);
        prefs.end();
        if (written == 0) {
            Serial.println("[nvs] failed to write last NTP epoch");
        }
    } else {
        Serial.println("[nvs] failed to open namespace for writing (last NTP epoch)");
    }
}

feeding::SendQueue load_send_queue() {
    feeding::SendQueue queue;
    Preferences prefs;
    // Read-only open fails on the first boot, before the namespace exists; not an error.
    if (!prefs.begin(config::kNvsNamespace, true)) {
        return queue;
    }
    const size_t length = prefs.getBytesLength(config::kNvsKeySendQueue);
    if (length > feeding::max_serialized_queue_size(config::kSendQueueCapacity)) {
        Serial.printf("[queue] blob too large in NVS (%u bytes); treated as empty\n",
                      static_cast<unsigned>(length));
    } else if (length > 0) {
        std::vector<uint8_t> bytes(length);
        if (prefs.getBytes(config::kNvsKeySendQueue, bytes.data(), length) != length) {
            Serial.println("[queue] failed to read data from NVS; treated as empty");
        } else if (!feeding::deserialize_queue(bytes.data(), bytes.size(), queue,
                                               config::kSendQueueCapacity)) {
            Serial.println("[queue] malformed data in NVS; treated as empty");
        }
    }
    prefs.end();
    return queue;
}

void save_send_queue(const feeding::SendQueue& queue) {
    const std::vector<uint8_t> bytes = feeding::serialize_queue(queue);
    Preferences prefs;
    if (prefs.begin(config::kNvsNamespace, false)) {
        const size_t written = prefs.putBytes(config::kNvsKeySendQueue, bytes.data(), bytes.size());
        prefs.end();
        if (written != bytes.size()) {
            Serial.println("[nvs] failed to write send queue");
        }
    } else {
        Serial.println("[nvs] failed to open namespace for writing (send queue)");
    }
}

feeding::SendFailure load_last_failure() {
    feeding::SendFailure failure;
    Preferences prefs;
    if (prefs.begin(config::kNvsNamespace, true)) {
        const String text = prefs.getString(config::kNvsKeyLastErr, "");
        prefs.end();
        feeding::parse_failure(text.c_str(), failure);
    }
    return failure;
}

void save_last_failure(const feeding::SendFailure& failure) {
    const std::string text = feeding::format_failure(failure);
    if (text.empty()) {
        return;
    }
    Preferences prefs;
    if (prefs.begin(config::kNvsNamespace, false)) {
        prefs.putString(config::kNvsKeyLastErr, text.c_str());
        prefs.end();
    }
}

void clear_last_failure() {
    Preferences prefs;
    if (prefs.begin(config::kNvsNamespace, false)) {
        prefs.remove(config::kNvsKeyLastErr);
        prefs.end();
    }
}
