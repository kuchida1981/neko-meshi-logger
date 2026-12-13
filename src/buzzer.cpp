#include "buzzer.h"

#include <M5Unified.h>

#include "config.h"

void play_buzzer(feeding::BuzzerSound sound) {
    switch (sound) {
        case feeding::BuzzerSound::kRecorded:
            M5.Speaker.tone(config::kBeepRecordedHz, config::kBeepRecordedMs);
            break;
        case feeding::BuzzerSound::kIgnored:
            M5.Speaker.tone(config::kBeepIgnoredHz, config::kBeepIgnoredMs);
            break;
        case feeding::BuzzerSound::kNone:
            return;
    }

    while (M5.Speaker.isPlaying()) {
        delay(10);
    }
}
