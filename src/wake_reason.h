#pragma once

// Returns true if the device booted due to a power button press.
// Isolated in one function so hardware verification (tasks 4.1) can adjust
// the detection strategy without touching the rest of the boot sequence.
bool is_woken_by_power_button();
