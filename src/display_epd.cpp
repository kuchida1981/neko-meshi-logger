#include "display_epd.h"

#include "cat_icon.h"

#include <M5Unified.h>

#include <string>
#include <vector>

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
    // Full-width weekdays (e.g. "日") can push the closing ")" past the 200px
    // panel at 24px, so fall back to 20px when the header does not fit.
    constexpr int kMarginX = 8;
    const int max_header_w = gfx.width() - kMarginX * 2;
    gfx.setFont(&fonts::lgfxJapanGothic_24);
    int header_y = 14;
    if (gfx.textWidth(text.header_label.c_str()) > max_header_w) {
        gfx.setFont(&fonts::lgfxJapanGothic_20);
        header_y = 16;
    }
    gfx.setTextDatum(textdatum_t::top_left);
    gfx.drawString(text.header_label.c_str(), kMarginX, header_y);

    gfx.drawFastHLine(8, 46, gfx.width() - 16, TFT_BLACK);

    // Main time: "13:43" (large bold) or "記録なし"
    gfx.setTextDatum(textdatum_t::top_center);
    if (text.has_record) {
        constexpr int kTimeY = 62;
        gfx.setFont(&fonts::FreeSansBold24pt7b);
        gfx.drawString(text.main_time.c_str(), gfx.width() / 2, kTimeY);

        // Cat faces on both sides of the time, vertically centered on it. They
        // are placed from the measured text width, and both are skipped when
        // either would leave the panel so the pair stays symmetric.
        constexpr int kCatGap = 4;
        const int time_w = gfx.textWidth(text.main_time.c_str());
        const int left_x = (gfx.width() - time_w) / 2 - kCatGap - kCatIconWidth;
        const int right_x = (gfx.width() + time_w) / 2 + kCatGap;
        if (left_x >= 0 && right_x + kCatIconWidth <= gfx.width()) {
            const int cat_y = kTimeY + gfx.fontHeight() / 2 - kCatIconHeight / 2;
            gfx.drawXBitmap(left_x, cat_y, kCatIcon, kCatIconWidth, kCatIconHeight, TFT_BLACK);
            gfx.drawXBitmap(right_x, cat_y, kCatIcon, kCatIconWidth, kCatIconHeight, TFT_BLACK);
        }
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

    // Status marks ("時計未設定", "未送信", "充電して"), separated by two spaces in
    // the text. They are packed into as few lines as fit the panel width, so
    // all three together wrap onto a second line instead of running off.
    if (!text.status_line.empty()) {
        gfx.setFont(&fonts::lgfxJapanGothic_16);
        gfx.setTextDatum(textdatum_t::bottom_left);
        const int max_w = gfx.width() - 16;
        std::vector<std::string> lines;
        std::string current;
        size_t pos = 0;
        const std::string& all = text.status_line;
        while (pos <= all.size()) {
            size_t end = all.find("  ", pos);
            if (end == std::string::npos) end = all.size();
            const std::string mark = all.substr(pos, end - pos);
            pos = end + 2;
            if (mark.empty()) continue;
            const std::string joined = current.empty() ? mark : current + "  " + mark;
            if (!current.empty() && gfx.textWidth(joined.c_str()) > max_w) {
                lines.push_back(current);
                current = mark;
            } else {
                current = joined;
            }
        }
        if (!current.empty()) lines.push_back(current);

        constexpr int kLineHeight = 20;
        int y = gfx.height() - 10;
        for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
            gfx.drawString(it->c_str(), 8, y);
            y -= kLineHeight;
        }
    }

    gfx.endWrite();
    gfx.display();
    gfx.waitDisplay();
}
