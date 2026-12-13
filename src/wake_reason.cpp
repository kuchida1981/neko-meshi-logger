#include "wake_reason.h"

#include <M5Unified.h>
#include <esp_system.h>

bool is_woken_by_power_button() {
    const esp_reset_reason_t reason = esp_reset_reason();
    const bool pwr_pressed = M5.BtnPWR.isPressed();

    Serial.printf("[wake] reset_reason=%d, btn_pwr_pressed=%d\n",
                  static_cast<int>(reason), pwr_pressed ? 1 : 0);

    // Verified on hardware (task 4.1, design Decision 5): both a flash-time reset
    // and a button press report POWERON, so the held button is what tells them apart.
    return (reason == ESP_RST_POWERON) && pwr_pressed;
}
