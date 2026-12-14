#pragma once
#include <M5Unified.hpp>
#include <miniz.h>
#include <initializer_list>
#include "neon_state.h"

namespace neon {
struct Clip {
    Face face;
    const char* name;
    uint16_t first, count, tint, x0, y0, x1, y1, palette[80];
};
struct Record {
    uint32_t offset;
    uint16_t size;
    bool delta;
};
#include "neon_data.h"
static_assert(sizeof(records) == sizeof(midRecords));
static_assert(sizeof(clips) / sizeof(Clip) == static_cast<unsigned>(Face::count));
static_assert([] {
    for (unsigned i = 0; i < static_cast<unsigned>(Face::count); ++i) {
        if (static_cast<unsigned>(clips[i].face) != i || records[clips[i].first].delta) return false;
    }
    return true;
}(), "Face order or keyframes differ from the packed data");

class Player {
public:
    Timeline timeline;
    Face face() const { return face_; }
    const Clip& clip() const { return clips[static_cast<unsigned>(face_)]; }

    // The optional second stream is mapped and checked once at startup.
    void attachMidpoints(const uint8_t* data) { extra_ = data; }
    unsigned targetFps() const { return extra_ ? 30 : 15; }
    uint32_t takeDraws() { const auto n = draws_; draws_ = 0; return n; }

    bool update(uint32_t now, Face wanted, bool repaint) {
        if (!started_ || wanted != face_) {
            // Publish the target to the footer now, not after the blink. A second
            // change preempts the animation instead of queueing another blink.
            const bool animate = started_ && !blinking_ && !repaint &&
                                 canBlink(face_) && canBlink(wanted);
            from_ = face_;
            face_ = wanted;
            started_ = true;
            held_ = false;
            blinking_ = animate;
            if (animate) {
                blinkAt_ = now;
                blinkStep_ = 0;
            } else {
                firstFrame(now);
            }
            return true;
        }
        if (blinking_) {
            const uint32_t step = (now - blinkAt_) / 30;
            if (repaint || step >= 8) {
                blinking_ = false;
                firstFrame(now);
            } else if (step != blinkStep_) {
                if (step >= 4 && blinkStep_ < 4) {
                    mid_ = false;
                    if (!decode(clip().first, false)) {
                        blinking_ = false;
                        started_ = false;
                        return false;
                    }
                }
                blinkStep_ = step;
                draw(true, step);
            }
            return false;
        }
        if (!held_ && static_cast<int32_t>(now - due_) >= 0) {
            // Even slots are the original frames. Late midpoint slots may be
            // dropped without breaking the XOR chain or slowing down the action.
            if ((slot_ & 1) && (!extra_ || static_cast<int32_t>(now - due_) >= 33)) {
                advance();
            }
            if (slot_ == 2 * clip().count) {
                if (face_ == Face::done) return update(now, Face::idle, repaint);
                if (face_ == Face::error) held_ = true;
                slot_ = 0;
            }
            if (!held_) {
                const bool half = slot_ & 1;
                if (!decode(clip().first + slot_ / 2, half)) {
                    if (half) extra_ = nullptr;
                    firstFrame(now);
                    return false;
                }
                mid_ = half;
                advance();
                if (!extra_) advance();
                if (static_cast<int32_t>(now - due_) >= 0) due_ = now + (extra_ ? 33 : 67);
                draw(repaint);
                return false;
            }
        }
        if (repaint) draw(true);
        return false;
    }

private:
    static constexpr int width = 320, height = 200, rows = 8;
    tinfl_decompressor inflater_{};
    uint8_t image_[width * height]{}, diff_[width * height]{};
    // Explicit native RGB565, not M5GFX's default panel-order uint16_t buffer.
    lgfx::rgb565_t pixels_[width * rows]{};
    const uint8_t* extra_ = nullptr;
    Face face_ = Face::idle, from_ = Face::idle;
    bool started_ = false, held_ = false, blinking_ = false, mid_ = false;
    uint32_t due_ = 0, blinkAt_ = 0, draws_ = 0;
    uint16_t slot_ = 0, blinkStep_ = 0;

    static bool canBlink(Face f) {
        // Alerts appear and disappear immediately. Power poses have their own animation.
        return f < Face::boot && f != Face::waiting && f != Face::error;
    }

    void advance() {
        due_ += (slot_ % 3 == 2) ? 34 : 33;
        ++slot_;
    }

    void firstFrame(uint32_t now) {
        slot_ = 0;
        due_ = now;
        mid_ = false;
        if (!decode(clip().first, false)) { started_ = false; return; }
        advance();
        if (!extra_) advance();
        draw(true);
    }

    bool decode(unsigned index, bool half) {
        const Record& r = half ? midRecords[index] : records[index];
        auto* dst = (half || r.delta) ? diff_ : image_;
        size_t input = r.size, output = sizeof(image_);
        tinfl_init(&inflater_);
        const auto result = tinfl_decompress(&inflater_, (half ? extra_ : payload) + r.offset,
            &input, dst, dst, &output,
            TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
        if (result != TINFL_STATUS_DONE || output != sizeof(image_)) {
            Serial.println("NEON frame decode failed");
            return false;
        }
        // For a midpoint, diff_ doubles as the display buffer; preserve the base.
        if (r.delta) {
            auto* target = half ? diff_ : image_;
            for (size_t i = 0; i < sizeof(image_); ++i) target[i] = image_[i] ^ diff_[i];
        }
        return true;
    }

    static uint16_t mix(uint16_t a, uint16_t b, int weight) {
        const int inv = 256 - weight;
        const int r = ((a >> 11) * inv + (b >> 11) * weight) >> 8;
        const int blue = ((a & 31) * inv + (b & 31) * weight) >> 8;
        const int g = ((a & 0x07e0) * inv + (b & 0x07e0) * weight) >> 8;
        return (r << 11) | (g & 0x07e0) | blue;
    }

    void draw(bool full, int step = 0) {
        // Cosine ease: flatten the old expression, show two glowing lids, open
        // the new one. Reuse the scanline buffer; no extra framebuffer or delay.
        static constexpr int sizes[] = {200, 172, 104, 36, 8, 36, 104, 172};
        static constexpr int lids[] = {0, 6, 64, 186, 256, 186, 64, 6};
        const int h = sizes[step], top = 94 - (47 * h + 50) / 100;
        const Clip& old = clips[static_cast<unsigned>(from_)];
        const Clip& c = step && step < 4 ? old : clip();
        const auto* source = mid_ ? diff_ : image_;
        uint16_t darkened[80];
        const uint16_t* palette = c.palette;
        if (step) {
            for (int i = 0; i < 80; ++i) darkened[i] = mix(c.palette[i], 0, lids[step]);
            palette = darkened;
        }
        const uint16_t tint = mix(old.tint, clip().tint, step * 32);
        auto& lcd = M5.Display;
        lcd.startWrite();
        for (int y = full ? 0 : (c.y0 / rows) * rows; y < (full ? height : c.y1); y += rows) {
            const int margin = y < 32 ? 64 : 0;
            const int left = full || c.x0 < margin ? margin : c.x0;
            const int right = full || c.x1 > width - margin ? width - margin : c.x1;
            const int span = right - left;
            if (span <= 0) continue;
            for (int row = 0; row < rows; ++row) {
                const int sy = y + row - top;
                auto* dst = pixels_ + row * span;
                if (sy >= 0 && sy < h) {
                    const auto* src = source + (sy * height / h) * width + left;
                    for (int x = 0; x < span; ++x) dst[x] = palette[src[x]];
                } else {
                    for (int x = 0; x < span; ++x) dst[x] = uint16_t(0);
                }
                const int dy = y + row - 94;
                if (step && dy >= -13 && dy <= 13) {
                    for (int centre : {106, 214}) {
                        for (int dx = -36; dx <= 36; ++dx) {
                            const int edge = dx < -23 ? dx+23 : dx > 23 ? dx-23 : 0;
                            const int d = dy*dy + edge*edge;
                            if (d > 169) continue;
                            const int glow = d <= 16 ? 256 : 1024 / (d/4 + 1);
                            auto& pixel = dst[centre + dx]; // blink always repaints full width
                            pixel = mix(pixel.raw, tint, glow * lids[step] / 256);
                        }
                    }
                }
            }
            lcd.pushImage(left, y, span, rows, pixels_);
        }
        lcd.endWrite();
        ++draws_;
    }
};
} // namespace neon
