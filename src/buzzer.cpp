#include "buzzer.h"

#include <M5Unified.h>

#include "config.h"

void play_confirm_beep() {
    M5.Speaker.tone(config::kBeepConfirmHz, config::kBeepConfirmMs);
}

void play_buzzer(feeding::BuzzerSound sound) {
    // A confirm beep may still be playing; never cut it off or overlap with it.
    while (M5.Speaker.isPlaying()) {
        delay(10);
    }

    switch (sound) {
        case feeding::BuzzerSound::kRecorded:
            M5.Speaker.tone(config::kBeepRecordedHz, config::kBeepRecordedMs);
            break;
        case feeding::BuzzerSound::kRecordedUnsent:
            // Three short beeps, same pitch as a recorded beep, so it differs
            // from the single beep and from the falling ignored tone.
            for (int i = 0; i < config::kBeepUnsentCount; ++i) {
                M5.Speaker.tone(config::kBeepRecordedHz, config::kBeepRecordedMs);
                while (M5.Speaker.isPlaying()) {
                    delay(10);
                }
                if (i + 1 < config::kBeepUnsentCount) {
                    delay(config::kBeepUnsentGapMs);
                }
            }
            return;
        case feeding::BuzzerSound::kIgnored:
            for (int i = 0; i < config::kBeepIgnoredStepCount; ++i) {
                M5.Speaker.tone(config::kBeepIgnoredSteps[i].hz, config::kBeepIgnoredSteps[i].ms);
                while (M5.Speaker.isPlaying()) {
                    delay(10);
                }
            }
            return;
        case feeding::BuzzerSound::kNone:
            return;
    }

    while (M5.Speaker.isPlaying()) {
        delay(10);
    }
}
