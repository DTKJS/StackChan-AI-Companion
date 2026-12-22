#include <Arduino.h>
#include <M5Unified.hpp>
#include <esp_partition.h>
#include <esp_random.h>
#include <esp_system.h>
#include <miniz.h>
#include <utility/power/INA226_Class.hpp>
#include "protocol.h"
#include "status_hud.h"
#ifdef STACKCHAN_BLE
#include "stackchan_ble.h"
#endif
#include "sound_samples.inc"
#include "stackchan_leds.h"
#include "stackchan_motion.h"
#ifdef STACKCHAN_NEON
#include "neon_player.h"
#include <esp_rom_crc.h>
#endif

using namespace status;

namespace {
constexpr uint32_t kLinkTimeout = 4500;
constexpr uint32_t kOfflineSleep = 8000;   // no host for this long -> sleep like idle
constexpr int kSize = 200;
constexpr int kStrip = 10;
constexpr uint32_t kFrameMs = 33;       // the atlas is authored at 30 FPS
constexpr int kFadeFrames = 9;          // legacy cross-fade length (kept for reference)
constexpr int kDipSteps = 12;           // block dissolve: 12 steps, ~0.4 s
constexpr int kPacked = kSize * kSize / 2;
constexpr int kMaxClips = 64;
constexpr size_t kPayload = 4096;      // largest compressed frame in the atlas is 2437 bytes
constexpr int kMaxPool = 8;
constexpr int kMaxReactions = 20;
constexpr uint32_t kIdleDelay = 30000;  // first idle aside after this quiet period
constexpr uint32_t kIdleSpread = 10000; // then every 30-40 s
constexpr uint32_t kBlinkGap = 2500;    // blink every 2.5-5.5 s
constexpr uint32_t kBlinkGapSpread = 3000;
constexpr uint32_t kIdleMoveGap = 12000;    // idle head glance every 12-18 s
constexpr uint32_t kIdleMoveSpread = 6000;
constexpr uint32_t kSleepBobPeriod = 5200;   // slow breathing while asleep
constexpr float kSleepBobPixels = 2.6f;
constexpr float kSleepDropPixels = 8.0f;     // the face sinks a little while asleep
constexpr int kClosedEyeHeight = 7;          // closed eye = a long rounded bar
constexpr int kClosedEyeWiden = 8;           // ...27 px wide vs the 19 px open hole
constexpr int kSleepEyeDrop = 22;            // shut eyes sit low: the head is bowed
constexpr int kIdleYawDeg = 6;              // +-6 degrees, deliberately small
constexpr int kIdlePitchUp = 4;
constexpr int kIdlePitchDown = 2;
constexpr uint32_t kSleepAfter = 5UL * 60UL * 1000UL;   // 5 minutes without interaction
constexpr int kBlinkSteps = 10;         // ~0.33 s: four closing, one held, five opening
constexpr uint32_t kBobPeriod = 3600;   // slow breathing cycle
constexpr float kBobPixels = 1.6f;      // +-1-2 px
constexpr uint16_t kPanel = 0x10C4;
constexpr uint16_t kWhite = 0xEF9E;
constexpr uint16_t kColors[] = {
    0x94B5, 0x7DFF, 0x45FD, 0xBD9F, 0x5D9F,
    0xFD20, 0xF608, 0x46F3, 0xF96D, 0x9CF3
};
const char* const kLabels[] = {
    "IDLE", "THINKING", "READING", "SEARCHING", "CODING",
    "RUNNING", "WAITING", "DONE", "ERROR", "OTHER"
};

uint32_t readLE(const uint8_t* p, int n = 4) {
    uint32_t result = 0;
    for (int i = 0; i < n; ++i) result |= static_cast<uint32_t>(p[i]) << (8 * i);
    return result;
}

struct ClipInfo {
    uint16_t frames = 0;
    uint16_t start = 0;
    uint32_t offset = 0;
    uint32_t size = 0;
    uint32_t packed = 0;
};

struct EyeBox { int x, y, w, h; };

// The 53-clip atlas lives in the "assets" data partition, so the app image stays small.
class Atlas {
public:
    bool begin() {
        partition_ = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                              static_cast<esp_partition_subtype_t>(0x40), "assets");
        if (!partition_) return false;
        uint8_t head[16] = {};
        if (!read(0, head, sizeof(head))) return false;
        if (memcmp(head, "GBZ1", 4) != 0 || head[4] != 1) return false;
        const int width = head[6] | (head[7] << 8);
        const int height = head[8] | (head[9] << 8);
        count_ = head[11];
        if (width != kSize || height != kSize || count_ < 1 || count_ > kMaxClips) return false;
        tableSize_ = 16 + 32 * count_;
        return read(16, table_, 32 * count_);
    }

    bool read(uint32_t offset, void* out, size_t length) const {
        return partition_ && offset + length <= partition_->size &&
               esp_partition_read(partition_, offset, out, length) == ESP_OK;
    }

    int count() const { return count_; }

    int find(const char* name) const {
        if (!name) return -1;
        for (int i = 0; i < count_; ++i) {
            if (strncmp(reinterpret_cast<const char*>(table_ + 32 * i), name, 16) == 0) return i;
        }
        return -1;
    }

    bool clip(int index, ClipInfo& info) const {
        if (index < 0 || index >= count_) return false;
        const uint8_t* entry = table_ + 32 * index;
        info.frames = readLE(entry + 16, 2);
        info.start = readLE(entry + 18, 2);
        info.offset = readLE(entry + 20);
        info.size = readLE(entry + 24);
        info.packed = readLE(entry + 28);
        return info.frames > 0 && info.start < info.frames && info.packed == kPacked &&
               info.offset >= tableSize_ && info.frames * 8 <= info.size &&
               info.size <= partition_->size - info.offset;
    }

private:
    const esp_partition_t* partition_ = nullptr;
    uint8_t table_[32 * kMaxClips] = {};
    int count_ = 0;
    uint32_t tableSize_ = 0;
};

// GBZ1: first frame is complete, later frames are reversible XOR deltas.
class GrokBot {
public:
    bool attach(Atlas& atlas) { atlas_ = &atlas; return true; }

    bool select(int clipIndex) {
        if (!beginClip(clipIndex, packed, cur)) return false;
        index = start = cur.start;
        clipIndex_ = clipIndex;
        staged_ = false;
        fadeSteps = 0;
        return true;
    }

    // Decode another clip's first frame into the staging buffer for a cross-fade.
    bool stage(int clipIndex) {
        if (!beginClip(clipIndex, staged, next)) return false;
        nextClip = clipIndex;
        staged_ = true;
        return true;
    }

    bool beginFade(int steps) {
        if (!staged_ || steps < 1) return false;
        fadeSteps = steps;
        fadeStep = 0;
        applyFade(0);
        return true;
    }

    bool fading() const { return staged_ && fadeSteps > 0; }

    void advanceFade() {
        if (!fading()) return;
        if (++fadeStep >= fadeSteps) {
            promote();
            return;
        }
        applyFade(fadeStep);
    }

    bool forward() { return index + 1 < cur.frames && decodeFrame(cur, ++index, packed); }
    bool backward() { return index > start && decodeFrame(cur, --index, packed); }
    bool atEnd() const { return index + 1 >= cur.frames; }
    int framesLeft() const { return cur.frames - 1 - index; }
    int clipIndex() const { return clipIndex_; }

    // Ordered-dither dissolve: each pixel shows either the old or the new frame, never
    // a dimmed value, so nothing can be tinted by the panel's low-level behaviour.
    bool beginDip(int steps) {
        if (!staged_ || steps < 2) return false;
        dipSteps_ = steps;
        dipStep_ = 0;
        dipMode_ = true;
        return true;
    }

    bool dipping() const { return dipMode_; }

    void advanceDip() {
        if (!dipMode_) return;
        if (++dipStep_ >= dipSteps_) {
            promote();
            dipMode_ = false;
            dipSteps_ = 0;
            dipStep_ = 0;
        }
    }

    // 4-bit grayscale level of the frame currently in the buffer.
    int level(int x, int y) const {
        const uint8_t byte = packed[y * kSize / 2 + x / 2];
        return (x & 1) ? (byte & 15) : (byte >> 4);
    }

    // Squash the eyes inside the frame buffer, so the whole sprite shifts as one
    // piece and the lids can never drift against the sub-pixel bob.
    void applyBlink(const EyeBox* boxes, int count, float visible, int drop) {
        memcpy(staged, packed, kPacked);
        for (int i = 0; i < count; ++i) {
            const EyeBox& e = boxes[i];
            const int w = e.w + static_cast<int>((1.0f - visible) * kClosedEyeWiden + 0.5f);
            const int left = e.x - (w - e.w) / 2;
            // Clear the open hole as well as the lowered position it slides into.
            fillBox(staged, left - 2, e.y - 2, w + 4, e.h + 4 + drop, 15);
            const int h = max(kClosedEyeHeight, static_cast<int>(e.h * visible + 0.5f));
            fillStadium(staged, left, e.y + drop + (e.h - h) / 2, w, h, 0);
        }
        blinkFrame = true;
    }

    void clearBlink() { blinkFrame = false; }

    void draw(float offset = 0.0f) const {
        if (dipMode_) {
            drawDip(offset);
            return;
        }
        if (fading()) {
            drawFade();
            return;
        }
        drawShifted(blinkFrame ? staged : packed, offset);
    }

    void drawDip(float offset) const {
        auto& lcd = M5.Display;
        const int x0 = (lcd.width() - kSize) / 2;
        const int whole = static_cast<int>(lroundf(offset));
        const int threshold = (dipStep_ * 16) / (dipSteps_ > 0 ? dipSteps_ : 1);
        static const uint8_t bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
        static const uint8_t blackRow[kSize / 2] = {};
        constexpr int kBlock = 4;              // 4x4 pixel tiles flip as one unit
        lcd.startWrite();
        for (int y = 0; y < kSize; y += kStrip) {
            for (int r = 0; r < kStrip; ++r) {
                const int sy = y + r - whole;
                const uint8_t* a = (sy >= 0 && sy < kSize) ? packed + sy * (kSize / 2) : blackRow;
                const uint8_t* b = (sy >= 0 && sy < kSize) ? staged + sy * (kSize / 2) : blackRow;
                const int blockRow = ((y + r) / kBlock) & 3;
                uint16_t* out = pixels + r * kSize;
                for (int i = 0; i < kSize / 2; ++i) {
                    // Each byte is one 4-px block's worth of two pixels, so one test
                    // per byte keeps every tile perfectly coherent.
                    const int t = bayer[(blockRow << 2) | ((i / (kBlock / 2)) & 3)];
                    const uint8_t src = (t < threshold) ? b[i] : a[i];
                    out[2 * i] = palette[src >> 4];
                    out[2 * i + 1] = palette[src & 15];
                }
            }
            lcd.pushImage(x0, y, kSize, kStrip, pixels);
        }
        lcd.endWrite();
    }

    void drawShifted(const uint8_t* src, float offset) const {
        auto& lcd = M5.Display;
        const int x = (lcd.width() - kSize) / 2;
        const int whole = static_cast<int>(floorf(offset));
        const int frac = static_cast<int>((offset - whole) * 255.0f + 0.5f);
        static const uint8_t blackRow[kSize / 2] = {};
        uint8_t lut[256] = {};
        if (frac > 0) {
            for (int a = 0; a < 16; ++a) {
                for (int b = 0; b < 16; ++b) {
                    lut[(a << 4) | b] = static_cast<uint8_t>((a * (255 - frac) + b * frac) / 255);
                }
            }
        }
        lcd.startWrite();
        for (int y = 0; y < kSize; y += kStrip) {
            for (int r = 0; r < kStrip; ++r) {
                // Sample at (y - offset) so a positive offset moves the body down.
                const int sy = y + r - whole;
                const uint8_t* a = (sy >= 0 && sy < kSize) ? src + sy * (kSize / 2) : blackRow;
                uint16_t* out = pixels + r * kSize;
                if (frac == 0) {
                    for (int i = 0; i < kSize / 2; ++i) {
                        out[2 * i] = palette[a[i] >> 4];
                        out[2 * i + 1] = palette[a[i] & 15];
                    }
                } else {
                    const uint8_t* b = (sy - 1 >= 0 && sy - 1 < kSize)
                                           ? src + (sy - 1) * (kSize / 2) : blackRow;
                    for (int i = 0; i < kSize / 2; ++i) {
                        const uint8_t pa = a[i], pb = b[i];
                        out[2 * i] = palette[lut[(pa & 0xF0) | (pb >> 4)]];
                        out[2 * i + 1] = palette[lut[((pa & 0x0F) << 4) | (pb & 0x0F)]];
                    }
                }
            }
            lcd.pushImage(x, y, kSize, kStrip, pixels);
        }
        lcd.endWrite();
    }

    void drawFade() const {
        auto& lcd = M5.Display;
        const int x = (lcd.width() - kSize) / 2;
        lcd.startWrite();
        for (int y = 0; y < kSize; y += kStrip) {
            const uint8_t* p = packed + y * kSize / 2;
            const uint8_t* q = staged + y * kSize / 2;
            const int count = kSize * kStrip / 2;
            for (int i = 0; i < count; ++i) {
                // Per-frame 16x16 level table: dissolve the outgoing frame into the staged one.
                const uint8_t a = p[i], b = q[i];
                pixels[2 * i] = palette[fadeLut[(a & 0xF0) | (b >> 4)]];
                pixels[2 * i + 1] = palette[fadeLut[((a & 0x0F) << 4) | (b & 0x0F)]];
            }
            lcd.pushImage(x, y, kSize, kStrip, pixels);
        }
        lcd.endWrite();
    }

    void begin() {
        refreshPalette();
    }

    // Rebuild the 16-level grey palette. Cheap enough to call every frame, which also
    // masks any stray write that lands on this array.
    void refreshPalette() {
        for (int i = 0; i < 16; ++i) palette[i] = M5.Display.color565(i * 17, i * 17, i * 17);
    }

    uint32_t paletteChecksum() const {
        uint32_t sum = 0;
        for (int i = 0; i < 16; ++i) sum += palette[i];
        return sum;
    }

private:
    static void setCell(uint8_t* buf, int x, int y, int level) {
        if (x < 0 || x >= kSize || y < 0 || y >= kSize) return;
        uint8_t& cell = buf[y * (kSize / 2) + x / 2];
        cell = static_cast<uint8_t>((x & 1) ? ((cell & 0xF0) | level) : ((cell & 0x0F) | (level << 4)));
    }

    static void fillBox(uint8_t* buf, int x, int y, int w, int h, int level) {
        for (int j = 0; j < h; ++j) {
            for (int i = 0; i < w; ++i) setCell(buf, x + i, y + j, level);
        }
    }

    // Rounded-rectangle (stadium) fill in the 4-bit buffer.
    static void fillStadium(uint8_t* buf, int x, int y, int w, int h, int level) {
        const float hh = h * 0.5f, ww = w * 0.5f;
        const float rr = (h < w ? hh : ww);
        for (int row = 0; row < h; ++row) {
            const float dy = (row + 0.5f) - hh;
            float half = ww;
            if (fabsf(dy) > hh - rr) {
                const float t = fabsf(dy) - (hh - rr);
                const float s = rr * rr - t * t;
                half = (ww - rr) + (s > 0.0f ? sqrtf(s) : 0.0f);
            }
            const int first = static_cast<int>(ww - half + 0.5f);
            const int last = static_cast<int>(ww + half - 0.5f);
            for (int i = first; i <= last; ++i) setCell(buf, x + i, y + row, level);
        }
    }

    bool beginClip(int clipIndex, uint8_t* target, ClipInfo& info) {
        if (!atlas_ || !atlas_->clip(clipIndex, info)) return false;
        for (int i = 0; i <= info.start; ++i) {
            if (!decodeFrame(info, i, target)) return false;
        }
        return true;
    }

    void promote() {
        memcpy(packed, staged, kPacked);
        cur = next;
        index = start = cur.start;
        clipIndex_ = nextClip;
        staged_ = false;
        fadeSteps = 0;
    }

    void applyFade(int step) {
        const uint32_t t = static_cast<uint32_t>(step) * 255 / fadeSteps;
        for (int a = 0; a < 16; ++a) {
            for (int b = 0; b < 16; ++b) {
                fadeLut[(a << 4) | b] = static_cast<uint8_t>((a * (255 - t) + b * t) / 255);
            }
        }
    }

    bool decodeFrame(const ClipInfo& info, int frame, uint8_t* target) {
        if (frame < 0 || frame >= info.frames) return false;
        uint8_t entry[8] = {};
        if (!atlas_->read(info.offset + frame * 8, entry, sizeof(entry))) return false;
        const uint32_t pos = readLE(entry);
        const uint32_t flags = readLE(entry + 4);
        const uint32_t bytes = flags & 0x7fffffff;
        const bool delta = flags >> 31;
        if (pos < info.frames * 8 || pos > info.size || info.size - pos < 8 ||
            delta != (frame != 0) || bytes > kPayload || bytes > info.size - pos - 8) return false;
        uint8_t record[8] = {};
        if (!atlas_->read(info.offset + pos, record, sizeof(record))) return false;
        if (readLE(record) != bytes) return false;
        if (!atlas_->read(info.offset + pos + 8, payload_, bytes)) return false;
        // The roughly 18 KiB inflater state is a member, not loopTask's small stack.
        tinfl_init(&inflater);
        size_t inputBytes = bytes;
        size_t outputBytes = kPacked;
        const auto status = tinfl_decompress(&inflater, payload_, &inputBytes, diff, diff, &outputBytes,
                                             TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
        if (status != TINFL_STATUS_DONE || outputBytes != kPacked) return false;
        if (delta) {
            for (int i = 0; i < kPacked; ++i) target[i] ^= diff[i];
        } else {
            memcpy(target, diff, kPacked);
        }
        return true;
    }

    mutable uint16_t pixels[kSize * kStrip] = {};
    uint16_t palette[16] = {};
    tinfl_decompressor inflater = {};
    uint8_t packed[kPacked] = {};
    uint8_t staged[kPacked] = {};
    uint8_t diff[kPacked] = {};
    uint8_t payload_[kPayload] = {};
    uint8_t fadeLut[256] = {};
    ClipInfo cur = {}, next = {};
    Atlas* atlas_ = nullptr;
    int index = 0, start = 0, clipIndex_ = -1, nextClip = -1;
    int fadeStep = 0, fadeSteps = 0;
    bool staged_ = false;
    bool blinkFrame = false;
    bool dipMode_ = false;
    int dipStep_ = 0, dipSteps_ = 0;
};

// Distinct clips per agent phase: one phase is a small pool, not one frozen loop.
const char* const kIds[10][kMaxPool] = {
    {"idle", nullptr},                                                                         // Idle
    {"thinking", nullptr},                                                                     // Thinking
    {"reading", "working", nullptr},                                                           // Reading
    {"searching", "radar", nullptr},                                                           // Searching
    {"coding", "writing", nullptr},                                                            // Coding
    {"running", "progress", "streaming", "uploading", nullptr},                                // Running
    {"waiting", "blocked", "alerting", "notifying", "dictating", nullptr},                     // Waiting
    {"finished", "laughing", "celebrate", nullptr},                                            // Done
    {"failed", "sad", "angry", "confused", "scared", nullptr},                                 // Error
    {"working", "computing", "controlling", "loading", "receiving", "sending", "dragging", nullptr}, // Other
};
const char* const kReactionNames[] = {
    "happy", "curious", "surprised", "laughing", "shy", "drowsy", "bored", "excited",
    "proud", "playful", "suspicious", "waking", "sleeping", "listening", "orbit", "radar",
    "humming", "showcase", "turntable",
};
constexpr int kReactionCandidates = sizeof(kReactionNames) / sizeof(kReactionNames[0]);

#ifdef STACKCHAN_NEON
neon::Player eyesPlayer;
#endif
Atlas atlas;
GrokBot grok;
leds::StatusLights lights;
posture::Servos head;
Frame current;
LineReader reader;
#ifdef STACKCHAN_BLE
blelink::Link radio;
bool viaBle = false, bleReady = false;
uint32_t displayedPin = 0;
#endif
int pools[10][kMaxPool] = {};
int poolSize[10] = {};
int reactions[kMaxReactions] = {};
int reactionSize = 0;
uint32_t rng = 0;
bool online = false, dashboard = false, ready = false, overlay = false;
bool asleep = false;
int bootStep = 0;          // index into kBootClips while the intro plays
const char* const kBootClips[] = {"logo", "spawning"};
constexpr int kBootCount = sizeof(kBootClips) / sizeof(kBootClips[0]);
State focus = Idle, animState = Idle;
int sleepClip = -1, wakingClip = -1;
uint32_t lastFrame = 0, lastTouch = 0, nextDraw = 0, nextReactionAt = 0, nextIdleMoveAt = 0;
uint32_t idleSince = 0;
uint16_t chargeLimitMv = 0;    // 0 when the charger was left untouched
uint32_t lastChargeLog = 0;
m5::TouchSensor_Class headTouch;
m5::INA226_Class battery(0x41);
bool batteryReady = false;
hud::Battery batteryDisplay;
int batteryPercent = -1;
uint32_t lastBatteryRead = 0;
int sleepMarkY = -1;   // last drawn row of the sleeping "z", -1 when not shown

// Idle programme: one still pose, a slow vertical bob and a synthesised blink.
EyeBox eyes[2] = {};
int eyeCount = 0;
int blinkStep = -1;
uint32_t nextBlinkAt = 0;
int lastWorkDir = -1;          // so the next swing never repeats this direction
bool headOut = false;          // true while the head holds a swung-out pose
// Diagonal-only poses with varied amplitude: never a pure up/down or left/right. The
// angles stay small so a short travel time still reads as a crisp move.
constexpr float kWorkDirs[8][2] = {{10.0f, 6.0f},  {6.0f, 3.0f},  {-10.0f, 6.0f},
                                   {-6.0f, 4.0f},  {-9.0f, -6.0f}, {-5.0f, -3.0f},
                                   {9.0f, -6.0f},  {6.0f, -4.0f}};
float eyeClosure = 0.0f;   // 0 = open, 1 = shut; ramp used by sleep/wake
float eyeTarget = 0.0f;
// Visible eye height per blink frame: four closing frames, one held closed, five opening.
const float kBlinkCurve[kBlinkSteps] = {0.80f, 0.52f, 0.24f, 0.06f, 0.0f,
                                        0.12f, 0.26f, 0.44f, 0.66f, 0.86f};

uint32_t nextRandom() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

// Choose a variant outside the pool slot that is playing right now.
int pickVariant(int state, int avoidClip) {
    const int count = poolSize[state];
    if (count <= 1) return 0;
    int choice = nextRandom() % count;
    for (int attempt = 0; attempt < 8 && pools[state][choice] == avoidClip; ++attempt) {
        choice = nextRandom() % count;
    }
    return pools[state][choice] == avoidClip ? (choice + 1) % count : choice;
}

void resolvePools() {
    int missing = 0;
    for (int state = 0; state < 10; ++state) {
        poolSize[state] = 0;
        for (int i = 0; i < kMaxPool && kIds[state][i]; ++i) {
            const int index = atlas.find(kIds[state][i]);
            if (index >= 0) pools[state][poolSize[state]++] = index;
            else ++missing;
        }
    }
    reactionSize = 0;
    for (int i = 0; i < kReactionCandidates && reactionSize < kMaxReactions; ++i) {
        const int index = atlas.find(kReactionNames[i]);
        if (index >= 0) reactions[reactionSize++] = index;
    }
    Serial.printf("BOOT atlas clips=%d pools=%d/%d/%d/%d/%d/%d/%d/%d/%d/%d reactions=%d missing=%d\n",
                  atlas.count(), poolSize[0], poolSize[1], poolSize[2], poolSize[3], poolSize[4],
                  poolSize[5], poolSize[6], poolSize[7], poolSize[8], poolSize[9], reactionSize, missing);
}

// Hard cut: used at boot and as a fallback when staging is unavailable.
bool startClip(State state, int avoidClip) {
    if (poolSize[state] < 1) return false;
    return grok.select(pools[state][pickVariant(state, avoidClip)]);
}

bool startClip(State state) { return startClip(state, -1); }

// Soft cut: decode the next clip into the staging buffer and dissolve over it.
// On each STATE change the head moves once: a random direction on one change, back to
// centre on the next. Clip variants inside a state leave the head alone.
void scheduleWorkLook() {
    if (focus == Idle || focus == Waiting || focus == Done || focus == Error) return;
    if (!headOut) {
        int pick = static_cast<int>(nextRandom() % 8);
        if (pick == lastWorkDir) pick = (pick + 1) % 8;
        lastWorkDir = pick;
        head.glide(kWorkDirs[pick][0], kWorkDirs[pick][1], 260);
        headOut = true;
    } else {
        head.centre(360);
        headOut = false;
    }
}

bool transitionTo(State state, int avoidClip) {
    if (poolSize[state] < 1) return false;
    const int choice = pools[state][pickVariant(state, avoidClip)];
    if (grok.stage(choice) && grok.beginDip(kDipSteps)) return true;
    return grok.select(choice);
}

bool transitionTo(State state) { return transitionTo(state, -1); }

// Cross-fade to a specific atlas clip (used by the sleep programme).
bool fadeToClip(int clip) {
    if (clip < 0) return false;
    if (grok.stage(clip) && grok.beginDip(kDipSteps)) return true;
    return grok.select(clip);
}

// Play one named clip once as a one-shot overlay, then fall back to animState.
bool startOverlay(const char* name) {
    if (!ready) return false;
    const int index = atlas.find(name);
    if (index < 0) return false;
    overlay = true;
    blinkStep = -1;
    if (!grok.stage(index)) { overlay = false; return false; }
    grok.beginDip(kDipSteps);
    return true;
}

// `ready` skips the power-down clip and enters the sleep pose directly; the overlay
// end passes it so the clip is never restarted in a loop.
void enterSleep() {
    asleep = true;
    overlay = false;
    blinkStep = -1;
    eyeTarget = 1.0f;      // eyes drift shut
    sleepMarkY = -1;       // redraw the floating "z" from scratch
    head.sleep();
    Serial.println("POWER sleep");
}

void clearSleepMark();

void wakeUp(uint32_t now) {
    asleep = false;
    idleSince = now;
    blinkStep = -1;
    eyeTarget = 0.0f;      // eyes drift open
    head.home();
#ifdef STACKCHAN_NEON
    eyesPlayer.timeline.intro(neon::Face::waking, now);
#else
    clearSleepMark();
    fadeToClip(pools[Idle][0]);
#endif
    Serial.println("POWER wake");
}

// Locate the two eye holes of the current pose so a blink can close them.
// The body is a bright blob; the eyes are dark holes well inside its rim.
void findEyes() {
    int bx0 = kSize, by0 = kSize, bx1 = -1, by1 = -1;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            if (grok.level(x, y) <= 8) continue;
            if (x < bx0) bx0 = x;
            if (x > bx1) bx1 = x;
            if (y < by0) by0 = y;
            if (y > by1) by1 = y;
        }
    }
    eyeCount = 0;
    if (bx1 - bx0 < 40 || by1 - by0 < 40) return;
    const float cx = (bx0 + bx1) * 0.5f, cy = (by0 + by1) * 0.5f;
    constexpr float kScan = 56.0f;   // eyes sit well inside the rim
    int minX[2] = {kSize, kSize}, minY[2] = {kSize, kSize}, maxX[2] = {-1, -1}, maxY[2] = {-1, -1};
    for (int y = static_cast<int>(cy - kScan); y <= static_cast<int>(cy + kScan); ++y) {
        if (y < 0 || y >= kSize) continue;
        for (int x = static_cast<int>(cx - kScan); x <= static_cast<int>(cx + kScan); ++x) {
            if (x < 0 || x >= kSize) continue;
            const float dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy > kScan * kScan) continue;
            if (grok.level(x, y) > 3) continue;
            const int side = x < cx ? 0 : 1;
            if (x < minX[side]) minX[side] = x;
            if (x > maxX[side]) maxX[side] = x;
            if (y < minY[side]) minY[side] = y;
            if (y > maxY[side]) maxY[side] = y;
        }
    }
    for (int i = 0; i < 2; ++i) {
        const int w = maxX[i] - minX[i] + 1, h = maxY[i] - minY[i] + 1;
        if (w < 6 || h < 6 || w > 60 || h > 70) continue;   // sanity: a real eye, not a rim
        eyes[eyeCount++] = {minX[i], minY[i], w, h};
    }
    Serial.printf("BOOT eyes=%d", eyeCount);
    for (int i = 0; i < eyeCount; ++i) {
        Serial.printf(" [%d,%d %dx%d]", eyes[i].x, eyes[i].y, eyes[i].w, eyes[i].h);
    }
    Serial.println();
}

float bobOffset(uint32_t now) {
    const float phase = static_cast<float>(now % kBobPeriod) * (6.2831853f / kBobPeriod);
    return kBobPixels * sinf(phase);
}

float sleepBob(uint32_t now) {
    const float phase = static_cast<float>(now % kSleepBobPeriod) * (6.2831853f / kSleepBobPeriod);
    return kSleepBobPixels * sinf(phase);
}

// A chunky "z" built from rounded bars. Drawn twice: a 1 px halo in a dim grey
// first, then the white core, which softens the otherwise razor-sharp pixel edge.
void drawZShape(int x, int y, int w, int h, int thick, uint16_t colour) {
    auto& lcd = M5.Display;
    const int radius = thick / 2;
    lcd.fillRoundRect(x, y, w, thick, radius, colour);
    lcd.fillRoundRect(x, y + h - thick, w, thick, radius, colour);
    const int steps = h - 2 * thick;
    for (int i = 0; i < steps; ++i) {
        const int px = x + (w - thick) * (steps - 1 - i) / (steps - 1);
        lcd.fillRect(px, y + thick + i, thick, 1, colour);
    }
}

void drawZ(int x, int y) {
    drawZShape(x - 1, y - 1, 18, 24, 7, 0x4208);   // soft edge
    drawZShape(x, y, 16, 22, 5, 0xFFFF);            // white core
}

// The mark lives in the empty strip right of the 200 px animation (the sprite never
// repaints there), and is only redrawn when its pixel row changes. Drawing it inside
// the sprite area made it vanish for a few ms every frame, i.e. a 30 Hz flicker.
void clearSleepMark() {
    if (sleepMarkY < 0) return;
    M5.Display.fillRect(258, sleepMarkY - 2, 22, 28, TFT_BLACK);
    sleepMarkY = -1;
}

void drawSleepMarks(uint32_t now) {
    // One "z" hovers beside the head and drifts opposite to the body's breathing.
    const int y = 64 - static_cast<int>(sleepBob(now) * 1.9f);
    if (y == sleepMarkY) return;
    if (sleepMarkY >= 0) M5.Display.fillRect(258, sleepMarkY - 2, 22, 28, TFT_BLACK);
    drawZ(262, y);
    sleepMarkY = y;
}

void drawLinkBadge(bool force) {
    static int shown = -1;
    auto link = online ? hud::Link::Usb : hud::Link::Offline;
#ifdef STACKCHAN_BLE
    if (online && viaBle) link = hud::Link::Bluetooth;
#endif
    if (!force && shown == static_cast<int>(link)) return;
    shown = static_cast<int>(link);
    hud::drawLink(M5.Display, link);
}

void drawBattery(bool force) {
    static int shown = -2;
    static uint16_t colour = 0;
    const auto ink = hud::batteryInk(batteryPercent);
    if (!force && shown == batteryDisplay.bars() && colour == ink) return;
    shown = batteryDisplay.bars();
    colour = ink;
    hud::drawBattery(M5.Display, shown, colour);
}

void drawDashboardBattery() {
    auto& lcd = M5.Display;
    lcd.fillRect(13, 45, 170, 18, TFT_BLACK);
    lcd.setCursor(13, 46);
    lcd.setTextColor(hud::batteryInk(batteryPercent), TFT_BLACK);
    lcd.setTextSize(2);
    if (batteryPercent >= 0) lcd.printf("BATT ~%d%%", batteryPercent);
    else lcd.print("BATT --");
    lcd.setTextSize(1);
}

template <size_t N>
void playCue(const int16_t (&samples)[N], const char* name) {
    const bool queued = M5.Speaker.isEnabled() &&
        M5.Speaker.playRaw(samples, N, stackchan_sounds::kSampleRate, false, 1, 0, true);
    Serial.printf("SOUND %s enabled=%d queued=%d\n", name,
                  M5.Speaker.isEnabled() ? 1 : 0, queued ? 1 : 0);
}

void notifyStateChange(const Frame& before, const Frame& after) {
    const bool waiting = after.phase == Waiting && before.phase != Waiting;
    const bool error = after.phase == Error && before.phase != Error;
    const bool done = after.phase == Done && before.phase != Done;
    const bool started = before.phase == Idle && after.phase != Idle;
    if (waiting) playCue(stackchan_sounds::kWaiting, "waiting");
    else if (error) playCue(stackchan_sounds::kError, "error");
    else if (done) playCue(stackchan_sounds::kDone, "done");
    else if (started) playCue(stackchan_sounds::kStart, "start");
}

// One wide bubble: the agent name in white, then what it is doing right now — the
// live tool name when the bridge sends one, otherwise the coarse phase label.
void bubble(const char* agent, const char* detail, uint16_t color) {
    auto& lcd = M5.Display;
    const int x = 13;
    const int w = lcd.width() - 26;
    lcd.fillRoundRect(x, 201, w, 37, 9, kPanel);
    lcd.drawRoundRect(x, 201, w, 37, 9, color);
    lcd.fillCircle(x + 17, 219, 5, color);
    lcd.setTextSize(2);
    lcd.setTextColor(kWhite, kPanel);
    lcd.setCursor(x + 30, 211);
    lcd.print(agent);
    lcd.setTextColor(color, kPanel);
    lcd.print("  ");
    lcd.print(detail);
    lcd.setTextSize(1);
}

// The live tool name is rendered in caps so it matches the phase labels.
const char* upperLabel() {
    static char buffer[16] = {};
    for (int i = 0; i < 15; ++i) {
        const char c = current.label[i];
        if (!c) { buffer[i] = '\0'; return buffer; }
        buffer[i] = (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
    }
    buffer[15] = '\0';
    return buffer;
}

const char* agentShortName(Agent agent) {
    switch (agent) {
        case Agent::Codex: return "CODEX";
        case Agent::Antigravity: return "AGY";
        default: return "DSH";
    }
}

const char* agentLongName(Agent agent) {
    switch (agent) {
        case Agent::Codex: return "CODEX";
        case Agent::Antigravity: return "ANTIGRAVITY";
        default: return "DEEPSEEK HARNESS";
    }
}

void drawBubbles() {
    auto& lcd = M5.Display;
    lcd.fillRect(0, kSize, lcd.width(), lcd.height() - kSize, TFT_BLACK);
#ifdef STACKCHAN_NEON
    const auto& clip = eyesPlayer.clip();
    // An unlabelled SC 0 contains no agent identity. Do not invent a DSH session.
    const bool device = !online || asleep || current.phase == Idle;
    const char* agent = device ? "DEVICE" : agentShortName(current.agent);
    const char* detail = device ? clip.name : (current.label[0] ? upperLabel() : kLabels[current.phase]);
    bubble(agent, detail, clip.tint);
#else
    if (online && current.phase != Idle) {
        bubble(agentShortName(current.agent), current.label[0] ? upperLabel() : kLabels[current.phase],
               kColors[current.phase]);
    }
#endif
}

void drawDashboard() {
    auto& lcd = M5.Display;
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(kWhite, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(13, 18);
    lcd.print(!online || current.phase == Idle ? "AGENT STATUS" : agentLongName(current.agent));
    lcd.setTextSize(1);
    lcd.setTextColor(online ? kColors[Done] : kColors[Idle], TFT_BLACK);
    lcd.setCursor(248, 23);
#ifdef STACKCHAN_BLE
    lcd.print(!online ? "OFFLINE" : viaBle ? "BLE LIVE" : "USB LIVE");
    lcd.setCursor(15, 171);
    lcd.setTextSize(2);
    if (displayedPin) lcd.printf("PAIR PIN: %06lu", (unsigned long)displayedPin);
    else if (bleReady) lcd.printf("BT: %s", radio.address.c_str());
    else lcd.print("BLE NOT READY");
#else
    lcd.print(online ? "USB LIVE" : "OFFLINE");
#endif
    {
        const State state = current.phase;
        lcd.fillRoundRect(13, 75, lcd.width() - 26, 76, 9, kPanel);
        lcd.setTextColor(kWhite, kPanel);
        lcd.setTextSize(1);
        lcd.setCursor(24, 91);
        lcd.print("CURRENT PHASE");
        lcd.setTextColor(kColors[online ? state : Idle], kPanel);
        lcd.setTextSize(2);
        lcd.setCursor(24, 116);
        lcd.print(online ? kLabels[state] : "--");
        if (online && current.label[0]) {
            lcd.setTextColor(kWhite, kPanel);
            lcd.setTextSize(2);
            lcd.setCursor(24, 138);
            lcd.print(upperLabel());
            lcd.setTextSize(1);
        }
    }
    lcd.setTextColor(kColors[Idle], TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(107, 215);
    lcd.print("TAP TO GO BACK");
    drawDashboardBattery();
}

void drawAnimation(float offset, int blink) {
    if (!ready) {
        auto& lcd = M5.Display;
        lcd.setTextSize(1);
        lcd.setTextColor(kColors[Error], TFT_BLACK);
        lcd.setCursor(108, 96);
        lcd.print("ANIMATION ERROR");
        return;
    }
    // Visible eye height: a blink overrides, otherwise the sleep ramp decides.
    float visible = 1.0f - eyeClosure;
    if (blink >= 0 && blink < kBlinkSteps) visible = kBlinkCurve[blink];
    const int drop = asleep ? static_cast<int>(kSleepEyeDrop * (1.0f - visible) + 0.5f) : 0;
    if (!grok.dipping() && visible < 0.999f && eyeCount > 0) {
        grok.applyBlink(eyes, eyeCount, visible, drop);
    } else {
        grok.clearBlink();
    }
    grok.refreshPalette();   // re-assert grey levels in case a stray write lands here
    grok.draw(offset);
    if (asleep) drawSleepMarks(millis());
}

// One animation step. Returns true when a new frame was produced.
bool stepAnimation(uint32_t now) {
    if (!ready) return false;
    if (grok.dipping()) {
        grok.advanceDip();
        return true;
    }
    if (overlay) {
        if (grok.framesLeft() <= kFadeFrames) {
            overlay = false;
            if (bootStep < kBootCount && startOverlay(kBootClips[bootStep++])) return true;
            transitionTo(animState);
            return true;
        }
        return grok.forward();
    }
    if (asleep) {
        // Sleep holds a still pose: the eyes are shut by the closure ramp, and the
        // breathing bob plus the "z" marks are drawn every frame without new sprites.
        return false;
    }
    if (animState == Idle && !asleep) {
        // Still pose; the bob is drawn every frame, the blink is a short overlay.
        if (blinkStep >= 0) {
            if (++blinkStep >= kBlinkSteps) {
                blinkStep = -1;
                // Sometimes blink twice in a row; otherwise wait 2.5-5.5 s.
                nextBlinkAt = (nextRandom() & 3) == 0
                                  ? now + 190 + nextRandom() % 120
                                  : now + kBlinkGap + nextRandom() % kBlinkGapSpread;
            }
            return true;
        }
        if (static_cast<int32_t>(now - nextBlinkAt) >= 0) {
            blinkStep = 0;
            return true;
        }
        return false;
    }
    if (animState == Error) return grok.forward();   // play once, then hold the last frame
    // Start the next clip slightly before this one ends so motion flows into the dissolve.
    if (grok.framesLeft() <= kFadeFrames) {
        if (animState == Done) {                     // celebrate once, then idle
            animState = Idle;
            return transitionTo(Idle);
        }
        return poolSize[animState] > 1 ? transitionTo(animState, grok.clipIndex())
                                       : transitionTo(animState);
    }
    return grok.forward();
}
} // namespace

void setup() {
    Serial.begin(115200);
    delay(120);
    Serial.printf("BOOT reset_reason=%d\n", static_cast<int>(esp_reset_reason()));
    Serial.println("BOOT before M5.begin");
    auto config = M5.config();
    config.internal_mic = false;
    config.internal_spk = true;
    M5.begin(config);
    Serial.printf("BOOT M5.begin ok; display=%dx%d\n", M5.Display.width(), M5.Display.height());
    M5.Display.setRotation(1);
    if (M5.Display.width() < M5.Display.height()) M5.Display.setRotation(0);
    M5.Display.setBrightness(110);
    M5.Speaker.setVolume(190);
    M5.Display.fillScreen(TFT_BLACK);
    rng = esp_random() | 1;
#ifndef STACKCHAN_NEON
    grok.begin();
    const bool loaded = atlas.begin();
    Serial.printf("BOOT atlas partition=%d clips=%d\n", loaded ? 1 : 0, loaded ? atlas.count() : 0);
    grok.attach(atlas);
    if (loaded) resolvePools();
    ready = loaded && poolSize[Idle] > 0 && startClip(Idle);
    Serial.printf("BOOT idle clip=%d ready=%d\n", grok.clipIndex(), ready ? 1 : 0);
    if (ready) findEyes();
    nextBlinkAt = millis() + kBlinkGap;
    sleepClip = atlas.find("sleeping");
    wakingClip = atlas.find("waking");
#endif
    headTouch.begin();
    m5::INA226_Class::config_t gaugeConfig;
    gaugeConfig.shunt_res = 0.01f;
    gaugeConfig.max_expected_current = 8.19f;
    battery.config(gaugeConfig);
    batteryReady = battery.begin();
    Serial.printf("BOOT sleep clips=%d/%d touch=1 battery=%d pct=%d\n", sleepClip, wakingClip,
                  batteryReady ? 1 : 0, batteryPercent);
    // Long-term battery health: tell the charger to stop at 4.0 V instead of 4.2 V, which
    // keeps the pack around 75-80% state of charge. This is a PMIC register write, so it
    // only happens after the board has identified itself as an AXP2101: on any other power
    // chip not a single byte is written.
    const auto pmic = M5.Power.getType();
    if (pmic == m5::Power_Class::pmic_t::pmic_axp2101) {
        uint16_t appliedMv = 0;
        const bool ok = M5.Power.Axp2101.setChargeVoltage(4000, &appliedMv);
        chargeLimitMv = ok ? appliedMv : 0;
        Serial.printf("CHARGE axp2101 limit=%u mV ok=%d state=%d level=%d\n",
                      appliedMv, ok ? 1 : 0, M5.Power.Axp2101.getChargeStatus(),
                      M5.Power.Axp2101.getBatteryLevel());
    } else {
        Serial.printf("CHARGE pmic=%d (not axp2101) - charge limit skipped\n",
                      static_cast<int>(pmic));
    }
    idleSince = millis();
    const bool ledReady = lights.begin();
    Serial.printf("BOOT lights=%d\n", ledReady ? 1 : 0);
    const bool servosReady = ledReady && head.begin(lights);
    Serial.printf("BOOT servos=%d\n", servosReady ? 1 : 0);

#ifdef STACKCHAN_NEON
    // Only map the tail reserved for this build; leave the GBZ1 atlas untouched.
    const auto* assets = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        static_cast<esp_partition_subtype_t>(0x40), "assets");
    const void* mapped = nullptr;
    static esp_partition_mmap_handle_t mapping;
    if (assets && assets->size >= neon::extraOffset + neon::extraSize &&
        esp_partition_mmap(assets, neon::extraOffset, neon::extraSize, ESP_PARTITION_MMAP_DATA,
                           &mapped, &mapping) == ESP_OK) {
        const auto* data = static_cast<const uint8_t*>(mapped);
        if (esp_rom_crc32_le(0, data, neon::extraSize) == neon::extraCrc) eyesPlayer.attachMidpoints(data);
        else esp_partition_munmap(mapping);
    }
#ifdef STACKCHAN_BLE
    bleReady = radio.begin();
    Serial.printf("BOOT BLE ready=%d heap=%lu\n", bleReady, (unsigned long)ESP.getFreeHeap());
#endif
    Serial.printf("BOOT Neon target=%u fps\n", eyesPlayer.targetFps());
    const uint32_t introAt = millis();
    eyesPlayer.timeline.intro(neon::Face::boot, introAt);
    eyesPlayer.update(introAt, neon::Face::boot, true);
    drawBubbles();
    Serial.println("BOOT Neon Eyes ready");
#else
    drawAnimation(0, -1);
    Serial.println("BOOT initial frame drawn");
    // Intro: the logo, then the materialising clip, then settle into idle.
    bootStep = 0;
    if (startOverlay(kBootClips[bootStep])) ++bootStep;
    nextDraw = millis() + kFrameMs;
    nextReactionAt = millis() + kIdleDelay;
#endif
    nextIdleMoveAt = millis() + kIdleMoveGap;
    lastBatteryRead = millis();
}

void loop() {
    M5.update();
    // The Si12T is polled, not interrupted: reading it every loop costs ~25% of the
    // frame budget, and a 40 ms cadence is far faster than a human finger.
    static uint32_t lastTouchScan = 0;
    {
        const uint32_t stamp = millis();
        if (stamp - lastTouchScan >= 40) {
            lastTouchScan = stamp;
            headTouch.update();
        }
    }
    const uint32_t now = millis();
    bool changed = false, pageChanged = false, animChanged = false;
    static uint32_t lastDiagnostic = now;
    static uint32_t loopFrames = 0;
    ++loopFrames;
    if (now - lastDiagnostic >= 1000) {
        Serial.printf("RUN loops=%lu phase=%d clip=%d overlays=%d batt=%d pal=%lu\n",
                      static_cast<unsigned long>(loopFrames), static_cast<int>(current.phase),
#ifdef STACKCHAN_NEON
                      static_cast<int>(eyesPlayer.face()), 0, batteryPercent,
                      static_cast<unsigned long>(eyesPlayer.clip().tint));
#else
                      grok.clipIndex(), overlay ? 1 : 0, batteryPercent,
                      static_cast<unsigned long>(grok.paletteChecksum()));
#endif
#ifdef STACKCHAN_NEON
        const uint32_t fps10 = eyesPlayer.takeDraws() * 10000UL / (now - lastDiagnostic);
        Serial.printf("NEON draw_fps=%lu.%lu target=%u\n", static_cast<unsigned long>(fps10 / 10),
                      static_cast<unsigned long>(fps10 % 10), eyesPlayer.targetFps());
#endif
        loopFrames = 0;
        lastDiagnostic = now;
    }
#ifdef STACKCHAN_BLE
    // Only reveal a pairing request on the locally opened dashboard.
    const uint32_t pin = radio.passkey(now);
    if (pin != displayedPin) {
        displayedPin = pin;
        if (dashboard) { pageChanged = true; lastTouch = now; }
    }
#endif
    if (M5.Touch.getDetail().wasClicked()) {
        dashboard = !dashboard;
        lastTouch = now;
        pageChanged = true;
    } else if (dashboard && now - lastTouch >= 6500
#ifdef STACKCHAN_BLE
               && !displayedPin
#endif
               ) {
        dashboard = false;
        pageChanged = true;
    }
    if (pageChanged) idleSince = now;
    if (pageChanged) sleepMarkY = -1;   // a page switch wipes the floating "z"
    if (batteryReady && now - lastBatteryRead >= 2000) {
        lastBatteryRead = now;
        const int previous = batteryPercent;
        batteryPercent = batteryDisplay.sample(battery.getBusVoltage());
        if (dashboard && !pageChanged && previous != batteryPercent) drawDashboardBattery();
    }
    // Head pat: short touch wakes it up; a deliberate 3 s hold puts it to sleep.
    if (headTouch.wasPressed()) {
        idleSince = now;
        if (asleep) wakeUp(now);
    } else if (!asleep && headTouch.pressedFor(3000)) {
        enterSleep();
    }
    // The bridge selects the active agent. Refresh even on CODING -> CODING.
    auto applyFrame = [&](const Frame& next, [[maybe_unused]] bool wireless) {
#ifdef STACKCHAN_BLE
        changed |= viaBle != wireless;
        viaBle = wireless;
#endif
        changed |= !online || current.phase != next.phase || current.agent != next.agent ||
                   strcmp(current.label, next.label) != 0;
        notifyStateChange(current, next);
        current = next;
        lastFrame = now;
        online = true;
    };
    for (unsigned i = 0; i < 128 && Serial.available(); ++i) {
        Frame next;
        if (reader.push(static_cast<char>(Serial.read()), next)) applyFrame(next, false);
    }
#ifdef STACKCHAN_BLE
    // Never interleave transports. Only *valid* serial heartbeats reserve USB.
    Frame wireless;
    if (bleReady && radio.take(wireless) &&
        blelink::acceptsBle(online, viaBle, now, lastFrame)) applyFrame(wireless, true);
#endif
    if (online && now - lastFrame >= kLinkTimeout) {
        online = false;
        changed = true;
    }
    if (changed) {
        idleSince = now;
        // A frame arriving cancels a pending power-down as well as waking the device.
        if (asleep) wakeUp(now);
    }
    // One long action (a big tool call, a CODING stretch of several minutes) sends no
    // state change, so changed stays false and idleSince keeps ageing: the face would
    // doze off in the middle of real work. The busy states therefore veto the power-down
    // until the state itself moves on. Waiting is not busy - that is the host waiting on
    // a person, so the usual idle sleep still applies.
    const bool busy = online &&
        (current.phase == Thinking || current.phase == Reading || current.phase == Searching ||
         current.phase == Coding || current.phase == Running);
    if (!asleep && !overlay && !busy &&
        static_cast<uint32_t>(now - idleSince) >= kSleepAfter) {
        enterSleep();
    }
    // With no host at all the device has nothing to show, so it sleeps instead of
    // staring into space; the next frame wakes it again.
    if (!asleep && !overlay && !online &&
        static_cast<uint32_t>(now - lastFrame) >= kOfflineSleep) {
        enterSleep();
    }
    // Heartbeat for the battery side: shows the applied charge limit and whether the
    // pack is still charging, so the 80% behaviour can be verified from the serial log.
    if (now - lastChargeLog >= 30000) {
        lastChargeLog = now;
        Serial.printf("CHARGE limit=%u state=%d level=%d charging=%d\n", chargeLimitMv,
                      M5.Power.Axp2101.getChargeStatus(), M5.Power.Axp2101.getBatteryLevel(),
                      M5.Power.isCharging() ? 1 : 0);
    }
    lights.update(now, online && !asleep, current.phase);
    head.update(now);

    const State nextFocus = !online ? Idle : current.phase;
    if (nextFocus != focus) {
        focus = animState = nextFocus;
        overlay = false;
        blinkStep = -1;
#ifndef STACKCHAN_NEON
        animChanged = transitionTo(focus);
#endif
        head.onState(focus, current.phase != Idle);
        scheduleWorkLook();
        nextBlinkAt = now + kBlinkGap;   // start the idle blink cycle fresh
#ifdef STACKCHAN_NEON
    } else if (!asleep && online && focus == Idle) {
#else
    } else if (!asleep && !overlay && !grok.dipping() && online && focus == Idle) {
        if (static_cast<int32_t>(now - nextReactionAt) >= 0) {
            // Idle personality: a short aside, then back to the still pose.
            const int index = reactions[nextRandom() % reactionSize];
            blinkStep = -1;
            overlay = index != grok.clipIndex() && grok.stage(index) && grok.beginDip(kDipSteps);
            nextReactionAt = now + kIdleDelay + nextRandom() % kIdleSpread;
            animChanged |= overlay;
        } else
#endif
        if (static_cast<int32_t>(now - nextIdleMoveAt) >= 0) {
            // A small, unhurried glance: never more than a few degrees.
            const float yaw = static_cast<float>(static_cast<int>(nextRandom() % (2 * kIdleYawDeg + 1)) - kIdleYawDeg);
            const float pitch = static_cast<float>(static_cast<int>(nextRandom() % (kIdlePitchUp + kIdlePitchDown + 1)) - kIdlePitchDown);
            head.idleLook(yaw, pitch);
            nextIdleMoveAt = now + kIdleMoveGap + nextRandom() % kIdleMoveSpread;
        }
    }

    if (dashboard) {
        if (changed || pageChanged) drawDashboard();
    } else {
        if (pageChanged) M5.Display.fillScreen(TFT_BLACK);
#ifdef STACKCHAN_NEON
        const auto wanted = eyesPlayer.timeline.select(now, asleep, online, animState, upperLabel());
        animChanged = eyesPlayer.update(now, wanted, pageChanged);
        // As with the original player, celebrate once without changing the host phase.
        if (wanted == neon::Face::done && eyesPlayer.face() == neon::Face::idle) animState = Idle;
        if (changed || pageChanged || animChanged) drawBubbles();
#else
        if (changed || pageChanged) drawBubbles();
#endif
        drawBattery(pageChanged);
        drawLinkBadge(pageChanged);
#ifndef STACKCHAN_NEON
        if (pageChanged || animChanged || static_cast<int32_t>(now - nextDraw) >= 0) {
            stepAnimation(now);
            eyeClosure += (eyeTarget - eyeClosure) * 0.30f;
            const bool idleAnim = !asleep && animState == Idle && !overlay && !grok.dipping();
            float offset = 0.0f;
            if (asleep) offset = sleepBob(now) + kSleepDropPixels;
            else if (idleAnim) offset = bobOffset(now);
            drawAnimation(offset, idleAnim ? blinkStep : -1);
            nextDraw = now + kFrameMs;
        }
#endif
    }
    delay(2);
}
