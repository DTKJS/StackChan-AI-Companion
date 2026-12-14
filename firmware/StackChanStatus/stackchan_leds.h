// Status lights for the single DSH agent: all 12 LEDs share the blue channel.
// Idle is dark; an active agent breathes in its own colour; an approval request
// turns that side into a flowing light. Driven through the PY32 IO expander.
#pragma once
#include <Arduino.h>
#include <M5StackChan.h>   // BSP library: also puts its drivers on the include path
#include "protocol.h"
#include "drivers/PY32IOExpander/PY32IOExpander.hpp"

namespace leds {
constexpr int kPerSide = 6;
constexpr int kCount = 12;
constexpr uint32_t kBreathMs = 2200;
constexpr uint32_t kUpdateMs = 40;
constexpr uint32_t kReconfigureMs = 5000;   // self-healing cadence for the PY32 expander
constexpr float kPeak = 0.80f;
constexpr uint8_t kDshR = 26, kDshG = 92, kDshB = 230;
constexpr uint8_t kDoneR = 24, kDoneG = 200, kDoneB = 60;    // green: success
constexpr uint8_t kErrorR = 210, kErrorG = 28, kErrorB = 22; // red: failure
constexpr uint8_t kWaitR = 225, kWaitG = 180, kWaitB = 26;   // yellow: waiting

inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

inline void put(uint8_t* buffer, int index, float level, uint8_t r, uint8_t g, uint8_t b) {
    if (level <= 0.0f) return;
    if (level > kPeak) level = kPeak;
    const uint16_t colour = rgb565(static_cast<uint8_t>(r * level),
                                   static_cast<uint8_t>(g * level),
                                   static_cast<uint8_t>(b * level));
    buffer[index * 2] = static_cast<uint8_t>(colour & 0xFF);
    buffer[index * 2 + 1] = static_cast<uint8_t>(colour >> 8);
}

// Soft pulse: dim, swell, dim.
inline void breathe(uint8_t* buffer, int side, uint32_t now, uint8_t r, uint8_t g, uint8_t b) {
    const float phase = static_cast<float>(now % kBreathMs) / kBreathMs;
    const float level = 0.12f + 0.88f * (0.5f - 0.5f * cosf(phase * 6.2831853f));
    for (int i = 0; i < kPerSide; ++i) put(buffer, side * kPerSide + i, level, r, g, b);
}

// Steady light: every LED of the side at full strength (success / failure).
inline void solid(uint8_t* buffer, int side, uint8_t r, uint8_t g, uint8_t b) {
    for (int i = 0; i < kPerSide; ++i) put(buffer, side * kPerSide + i, 1.0f, r, g, b);
}

// A bright head travelling along the six LEDs, with a short fading tail.
inline void flow(uint8_t* buffer, int side, uint32_t now, uint8_t r, uint8_t g, uint8_t b) {
    const float head = fmodf(static_cast<float>(now) * 0.0045f, static_cast<float>(kPerSide));
    for (int i = 0; i < kPerSide; ++i) {
        float d = fabsf(static_cast<float>(i) - head);
        if (d > kPerSide * 0.5f) d = kPerSide - d;
        float level = 1.0f - d / 2.4f;
        if (level < 0.0f) level = 0.0f;
        if (level < 0.10f) level = 0.10f;   // faint trail so the strip reads as "flowing"
        put(buffer, side * kPerSide + i, level, r, g, b);
    }
}

class StatusLights {
public:
    bool begin() {
        for (int attempt = 0; attempt < 8 && !ready_; ++attempt) {
            ready_ = expander_.begin();
            if (!ready_) delay(150);
        }
        if (!ready_) return false;
        expander_.setDirection(13, true);            // LED data pin out
        expander_.setPullMode(13, true);             // pull-up
        expander_.setDriveMode(13, false);           // push-pull
        expander_.setLedCount(kCount);
        uint8_t dark[kCount * 2] = {};
        expander_.setLedData(dark, sizeof(dark));
        expander_.refreshLeds();
        delay(20);
        expander_.setLedData(dark, sizeof(dark));
        expander_.refreshLeds();
        return true;
    }

    bool ready() const { return ready_; }

    // Servo power rail (PY32 pin 0). Only ever switched on after the expander is up.
    bool setServoPower(bool on) {
        if (!ready_) return false;
        expander_.setDirection(0, true);   // output
        expander_.setPullMode(0, true);    // pull-up
        return expander_.digitalWrite(0, on);
    }

    void update(uint32_t now, bool online, status::State dsh) {
        if (!ready_ || now - lastUpdate_ < kUpdateMs) return;
        lastUpdate_ = now;

        // The PY32 reports nothing when an I2C write fails, and it can silently reset
        // (losing the LED pin setup) after a power dip on the servo rail. Re-apply the
        // configuration and repaint the last frame every few seconds so a wedged or
        // reset expander heals itself instead of freezing the strip.
        if (now - lastReconfigure_ >= kReconfigureMs) {
            lastReconfigure_ = now;
            reconfigure(now);
            return;
        }

        uint8_t buffer[kCount * 2] = {};
        bool lit = false;
        if (online && dsh != status::Idle) {
            for (int side = 0; side < 2; ++side) {
                switch (dsh) {
                    case status::Waiting: flow(buffer, side, now, kWaitR, kWaitG, kWaitB); break;
                    case status::Done: solid(buffer, side, kDoneR, kDoneG, kDoneB); break;
                    case status::Error: solid(buffer, side, kErrorR, kErrorG, kErrorB); break;
                    default: breathe(buffer, side, now, kDshR, kDshG, kDshB); break;
                }
            }
            lit = true;
        }
        // Skip redundant frames once everything is dark again.
        if (!lit && !litLast_) return;
        litLast_ = lit;
        memcpy(lastBuffer_, buffer, sizeof(buffer));
        expander_.setLedData(lastBuffer_, sizeof(lastBuffer_));
        expander_.refreshLeds();
    }

private:
    // Re-arm the expander from scratch and repaint whatever was on the strip.
    void reconfigure(uint32_t now) {
        if (!expander_.begin()) {
            ready_ = false;                 // probe failed: try a full begin() next time
            for (int attempt = 0; attempt < 3 && !ready_; ++attempt) {
                ready_ = expander_.begin();
                if (!ready_) delay(50);
            }
            if (!ready_) return;
        }
        expander_.setDirection(13, true);
        expander_.setPullMode(13, true);
        expander_.setDriveMode(13, false);
        expander_.setLedCount(kCount);
        expander_.setLedData(lastBuffer_, sizeof(lastBuffer_));
        expander_.refreshLeds();
        (void)now;
    }

    m5::PY32IOExpander_Class expander_;
    bool ready_ = false;
    bool litLast_ = false;
    uint32_t lastUpdate_ = 0;
    uint32_t lastReconfigure_ = 0;
    uint8_t lastBuffer_[kCount * 2] = {};
};

}  // namespace leds
