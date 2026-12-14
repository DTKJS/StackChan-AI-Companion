#pragma once
#include <stdint.h>

namespace hud {
// This is a display estimate, never a charger input. Keep the existing voltage
// scale; the first measurement is taken only after power setup has settled.
class Battery {
    int window_[3]{};
    unsigned next_ = 0, count_ = 0, failures_ = 0;
    int level_ = -1, bars_ = -1;
public:
    int bars() const { return bars_; }
    int sample(float volts) {
        if (!(volts >= 2.8f && volts <= 4.35f)) {
            if (++failures_ >= 3) *this = Battery{};
            return level_;
        }
        failures_ = 0;
        const int pct = static_cast<int>((volts - 3.40f) * 125.0f + 0.5f);
        window_[next_] = pct < 0 ? 0 : pct > 100 ? 100 : pct;
        next_ = (next_ + 1) % 3;
        if (count_ < 3) ++count_;
        if (count_ < 3) return level_;
        int a = window_[0], b = window_[1], c = window_[2];
        if (a > b) { const int t = a; a = b; b = t; }
        const int median = c < a ? a : c > b ? b : c;
        // Ignore isolated spikes. Persistent critical readings must not wait
        // behind the normal display slew limit. Settle exactly on flat input.
        const bool steady = a == b && b == c;
        if (level_ < 0 || (median <= 10 && median < level_)) level_ = median;
        else if (median > level_ + 1 || (steady && median > level_)) ++level_;
        else if (median < level_ - 1 || (steady && median < level_)) --level_;
        if (!level_) bars_ = 0;
        else if (bars_ <= 0) bars_ = (level_ + 19) / 20;
        else {
            // A two-point margin on either side prevents flicker at a boundary.
            while (bars_ < 5 && level_ > 20 * bars_ + 2) ++bars_;
            while (bars_ > 1 && level_ <= 20 * (bars_ - 1) - 2) --bars_;
            if (level_ <= 20) bars_ = 1;
        }
        return level_;
    }
};

enum class Link { Offline, Usb, Bluetooth };
// 11x11 two-pixel glyphs, drawn only on a change in transport. The player
// reserves the two 64x32 corner areas even during full-screen blinks.
template<class Screen> void drawLink(Screen& lcd, Link link) {
    static constexpr uint16_t usb[] = {
        0b00000100000,0b00001110000,0b00000100111,0b01110100111,
        0b01110100010,0b00100100100,0b00010111000,0b00001100000,
        0b00000100000,0b00001110000,0b00001110000};
    static constexpr uint16_t bluetooth[] = {
        0b00000100000,0b00000110000,0b00100101000,0b00010100100,
        0b00001101000,0b00000110000,0b00001101000,0b00010100100,
        0b00100101000,0b00000110000,0b00000100000};
    static constexpr uint16_t offline[] = {
        0b00000000000,0b00001110000,0b00110001100,0b00100001100,
        0b01000010010,0b01000100010,0b01001000010,0b00110000100,
        0b00110001100,0b00001110000,0b00000000000};
    const auto* rows = link == Link::Usb ? usb : link == Link::Bluetooth ? bluetooth : offline;
    const uint16_t ink = link == Link::Usb ? 0x65B4 : link == Link::Bluetooth ? 0x54DF : 0x632E;
    lcd.fillRect(284, 4, 26, 24, 0);
    for (int y = 0; y < 11; ++y) for (int x = 0; x < 11; ++x)
        if (rows[y] & (1024 >> x)) lcd.fillRect(286 + x*2, 5 + y*2, 2, 2, ink);
}

inline uint16_t batteryInk(int percent) {
    return percent < 0 ? 0x632E : percent <= 10 ? 0xFB4E : percent <= 20 ? 0xFDCA : 0x7658;
}
template<class Screen> void drawBattery(Screen& lcd, int bars, uint16_t ink) {
    const uint16_t edge = 0x532D;
    lcd.fillRect(12, 9, 36, 14, 0);
    lcd.fillRect(14, 9, 28, 14, edge);
    lcd.fillRect(12, 11, 32, 10, edge);
    lcd.fillRect(14, 11, 28, 10, 0);
    lcd.fillRect(45, 13, 2, 6, edge);
    if (bars < 0) { lcd.fillRect(24, 15, 8, 2, ink); return; }
    for (int i = 0; i < 5; ++i)
        lcd.fillRect(15 + 5*i, 12, 4, 8, i < bars ? ink : 0x18E4);
    if (!bars) lcd.fillRect(15, 12, 2, 8, ink);
}
} // namespace hud
