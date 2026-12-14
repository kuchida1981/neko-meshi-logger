// Sound audition firmware for issue #11. NOT the production firmware.
//
// Plays candidate buzzer patterns so they can be compared in the real place.
// It never touches NVS or the RTC, so the logged state survives. To go back to
// production, flash the tagged release (see tools/sound_audition/README.md).
//
// Controls: side button (BtnEXT) / BtnA = next candidate, BtnB = previous,
// BtnC = volume step. Every change plays the candidate once.
#include <M5Unified.h>

namespace {

struct Step {
    float hz;
    uint32_t ms;
    uint32_t gap_ms;  // silence after the tone
};

struct Candidate {
    const char* name;
    Step steps[4];
    int count;
};

// 0-2 are the current sounds; the rest are the proposals from issue #11.
const Candidate kCandidates[] = {
    {"0 recorded (now) 2000Hz 150ms x1", {{2000, 150, 0}}, 1},
    {"1 unsent (now) 2000Hz 150ms x3",
     {{2000, 150, 120}, {2000, 150, 120}, {2000, 150, 0}}, 3},
    {"2 ignored (now) 500Hz 800ms", {{500, 800, 0}}, 1},
    {"A 2000Hz 800ms long x1", {{2000, 800, 0}}, 1},
    {"B 2000Hz 150ms short x2", {{2000, 150, 120}, {2000, 150, 0}}, 2},
    {"C 1000Hz 800ms", {{1000, 800, 0}}, 1},
    {"D 800Hz 800ms", {{800, 800, 0}}, 1},
    {"E falling 2000>1000Hz", {{2000, 250, 0}, {1500, 250, 0}, {1000, 350, 0}}, 3},
    {"F 2000Hz long then low 1000Hz", {{2000, 400, 80}, {1000, 500, 0}}, 2},
};
constexpr int kCount = sizeof(kCandidates) / sizeof(kCandidates[0]);

const uint8_t kVolumes[] = {64, 128, 192, 255};
constexpr int kVolumeCount = sizeof(kVolumes) / sizeof(kVolumes[0]);

int g_index = 0;
int g_volume = 1;

void show() {
    M5.Display.clear();
    M5.Display.setCursor(0, 0);
    M5.Display.setTextSize(1);
    M5.Display.printf("sound audition\nvolume %u\n\n", kVolumes[g_volume]);
    for (int i = 0; i < kCount; ++i) {
        M5.Display.printf("%c %s\n", i == g_index ? '>' : ' ', kCandidates[i].name);
    }
    M5.Display.display();
}

void play() {
    M5.Speaker.setVolume(kVolumes[g_volume]);
    const Candidate& c = kCandidates[g_index];
    Serial.printf("[audition] %s volume=%u\n", c.name, kVolumes[g_volume]);
    for (int i = 0; i < c.count; ++i) {
        M5.Speaker.tone(c.steps[i].hz, c.steps[i].ms);
        while (M5.Speaker.isPlaying()) {
            delay(10);
        }
        if (c.steps[i].gap_ms > 0) {
            delay(c.steps[i].gap_ms);
        }
    }
}

}  // namespace

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    Serial.begin(115200);
    M5.Display.setEpdMode(epd_mode_t::epd_fastest);
    show();
}

void loop() {
    M5.update();
    bool changed = false;
    if (M5.BtnEXT.wasClicked() || M5.BtnA.wasClicked()) {
        g_index = (g_index + 1) % kCount;
        changed = true;
    } else if (M5.BtnB.wasClicked()) {
        g_index = (g_index + kCount - 1) % kCount;
        changed = true;
    } else if (M5.BtnC.wasClicked()) {
        g_volume = (g_volume + 1) % kVolumeCount;
        changed = true;
    }
    if (changed) {
        show();
        play();
    }
    delay(10);
}
