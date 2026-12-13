#pragma once

#include <cstdint>

#include "send_logic.h"

struct StoredState {
    int64_t last_epoch = 0;
    int64_t prev_epoch = 0;
    int64_t last_ntp_epoch = 0;
};

StoredState load_stored_state();
void save_feeding_epochs(int64_t last_epoch, int64_t prev_epoch);
void save_last_ntp_epoch(int64_t last_ntp_epoch);

// Unsent feedings (spec: feeding-send). A missing or malformed blob reads as empty.
feeding::SendQueue load_send_queue();
void save_send_queue(const feeding::SendQueue& queue);
