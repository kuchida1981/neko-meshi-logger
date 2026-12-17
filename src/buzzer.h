#pragma once

#include "feeding_logic.h"

// Starts the record-confirmed beep and returns at once; it does not wait for the
// beep to end. Any later play_buzzer() waits for it, so power-off is still safe.
void play_confirm_beep();

// Plays the sound and blocks until it finishes, so it is safe to power off after.
void play_buzzer(feeding::BuzzerSound sound);
