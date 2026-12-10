#include "storage.h"

#include <Preferences.h>

#include "config.h"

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
