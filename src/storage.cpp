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
        prefs.putLong64(config::kNvsKeyLastEpoch, last_epoch);
        prefs.putLong64(config::kNvsKeyPrevEpoch, prev_epoch);
        prefs.end();
    }
}

void save_last_ntp_epoch(int64_t last_ntp_epoch) {
    Preferences prefs;
    if (prefs.begin(config::kNvsNamespace, false)) {
        prefs.putLong64(config::kNvsKeyLastNtpEpoch, last_ntp_epoch);
        prefs.end();
    }
}

feeding::SendQueue load_send_queue() {
    feeding::SendQueue queue;
    Preferences prefs;
    if (!prefs.begin(config::kNvsNamespace, true)) {
        return queue;
    }
    const size_t length = prefs.getBytesLength(config::kNvsKeySendQueue);
    if (length > 0 && length <= feeding::max_serialized_queue_size(config::kSendQueueCapacity)) {
        std::vector<uint8_t> bytes(length);
        if (prefs.getBytes(config::kNvsKeySendQueue, bytes.data(), length) == length) {
            if (!feeding::deserialize_queue(bytes.data(), bytes.size(), queue,
                                            config::kSendQueueCapacity)) {
                Serial.println("[queue] malformed data in NVS; treated as empty");
            }
        }
    }
    prefs.end();
    return queue;
}

void save_send_queue(const feeding::SendQueue& queue) {
    const std::vector<uint8_t> bytes = feeding::serialize_queue(queue);
    Preferences prefs;
    if (prefs.begin(config::kNvsNamespace, false)) {
        prefs.putBytes(config::kNvsKeySendQueue, bytes.data(), bytes.size());
        prefs.end();
    }
}
