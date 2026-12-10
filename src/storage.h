#pragma once

#include <cstdint>

struct StoredState {
    int64_t last_epoch = 0;
    int64_t prev_epoch = 0;
    int64_t last_ntp_epoch = 0;
};

StoredState load_stored_state();
void save_feeding_epochs(int64_t last_epoch, int64_t prev_epoch);
void save_last_ntp_epoch(int64_t last_ntp_epoch);
