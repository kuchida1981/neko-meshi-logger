#pragma once

#include "feeding_logic.h"

// Plays the sound and blocks until it finishes, so it is safe to power off after.
void play_buzzer(feeding::BuzzerSound sound);
