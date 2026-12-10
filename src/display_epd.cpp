#include "display_epd.h"

#include <M5Unified.h>

void render_feeding_display(const feeding::DisplayText& text) {
    auto& gfx = M5.Display;

    // M5.begin skips the panel reset when clear_display is false, so a panel left
    // in deep sleep (USB powered) would ignore us. This resets it without refreshing.
    gfx.wakeup();
    gfx.setEpdMode(epd_mode_t::epd_quality);
    gfx.startWrite();
    gfx.fillScreen(TFT_WHITE);
    gfx.setTextColor(TFT_BLACK, TFT_WHITE);

    // Header: "ごはん  12/08(火)" or "ごはん"
    gfx.setFont(&fonts::lgfxJapanGothic_24);
    gfx.setTextDatum(textdatum_t::top_left);
    gfx.drawString(text.header_label.c_str(), 8, 14);

    gfx.drawFastHLine(8, 46, gfx.width() - 16, TFT_BLACK);

    // Main time: "13:43" (large bold) or "記録なし"
    gfx.setTextDatum(textdatum_t::top_center);
    if (text.has_record) {
        gfx.setFont(&fonts::FreeSansBold24pt7b);
        gfx.drawString(text.main_time.c_str(), gfx.width() / 2, 62);
    } else {
        gfx.setFont(&fonts::lgfxJapanGothic_24);
        gfx.drawString(text.main_time.c_str(), gfx.width() / 2, 68);
    }

    // Previous feeding line: "その前  12/08 07:10"
    if (!text.prev_line.empty()) {
        gfx.setFont(&fonts::lgfxJapanGothic_16);
        gfx.setTextDatum(textdatum_t::top_left);
        gfx.drawString(text.prev_line.c_str(), 8, 126);
    }

    // Status line: "時計未設定" / "充電して" / both
    if (!text.status_line.empty()) {
        gfx.setFont(&fonts::lgfxJapanGothic_16);
        gfx.setTextDatum(textdatum_t::bottom_left);
        gfx.drawString(text.status_line.c_str(), 8, gfx.height() - 10);
    }

    gfx.endWrite();
    gfx.display();
    gfx.waitDisplay();
}
