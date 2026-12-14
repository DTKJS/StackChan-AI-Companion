// Head posture: two SCS bus servos on UART1 (yaw = ID 1, pitch = ID 2).
// Gestures are short pose sequences; the servo's own interpolation does the easing,
// so one packet per step is enough. Everything is clamped well inside the mechanical
// range, and servo power is only switched on after the IO expander is alive.
#pragma once
#include <Arduino.h>
#include "protocol.h"
#include "drivers/FTServo_Arduino/src/SCSCL.h"

namespace posture {
// ---- tuning (degrees; 0.32 deg per servo step) ----
constexpr int kYawZeroRaw = 460;      // factory zero from the M5Stack BSP
constexpr int kPitchZeroRaw = 620;
constexpr int kYawSign = +1;          // flip to -1 if left/right turns are reversed
constexpr int kPitchSign = +1;        // flip to -1 if up/down is reversed
constexpr float kYawLimit = 25.0f;
constexpr float kPitchLow = -14.0f;
constexpr float kPitchHigh = 24.0f;
constexpr int kTurnDeg = 10;          // turn toward the active agent
constexpr int kNodDeg = 12;
constexpr int kShakeDeg = 6;
constexpr int kLookUpDeg = 8;
constexpr uint16_t kHomeMs = 1500;
constexpr int kQueue = 8;

struct Pose {
    float yaw;
    float pitch;
    uint16_t ms;
};

class Servos {
public:
    // io: object that owns the PY32 expander, used to switch servo power on.
    template <typename Board>
    bool begin(Board& board) {
        if (!board.setServoPower(true)) {
            Serial.println("MOTION servo power failed");
            return false;
        }
        delay(120);
        if (!bus_.begin(UART_NUM_1, 1000000, 6, 7)) {
            Serial.println("MOTION uart init failed");
            return false;
        }
        delay(20);
        bus_.EnableTorque(1, 1);
        bus_.EnableTorque(2, 1);
        const int yawPos = bus_.ReadPos(1);
        const int pitchPos = bus_.ReadPos(2);
        Serial.printf("MOTION servo read yaw=%d pitch=%d\n", yawPos, pitchPos);
        head_ = tail_ = 0;
        active_ = false;
        push({0.0f, 0.0f, kHomeMs});     // slow, gentle home (queued after the reset!)
        return true;
    }

    void update(uint32_t now) {
        if (!active_) {
            if (head_ == tail_) return;
            nextStep(now);
            return;
        }
        if (static_cast<int32_t>(now - stepEnd_) < 0) return;
        active_ = false;
        if (head_ != tail_) nextStep(now);
    }

    void onState(status::State state, bool busy) {
        switch (state) {
            case status::Idle:
                push({0.0f, 0.0f, 1200});
                break;
            case status::Waiting:
                push({0.0f, static_cast<float>(kLookUpDeg), 800});
                break;
            case status::Done:
                // Two nods, deeper than before: a clear "done".
                push({0.0f, static_cast<float>(kNodDeg), 300});
                push({0.0f, -4.0f, 300});
                push({0.0f, static_cast<float>(kNodDeg), 300});
                push({0.0f, -4.0f, 300});
                push({0.0f, 0.0f, 320});
                break;
            case status::Error:
                push({static_cast<float>(kShakeDeg), 0.0f, 280});
                push({static_cast<float>(-kShakeDeg), 0.0f, 280});
                push({static_cast<float>(kShakeDeg), 0.0f, 280});
                push({0.0f, 0.0f, 280});
                break;
            case status::Thinking:
                push({0.0f, static_cast<float>(kLookUpDeg) * 0.5f, 1000});
                break;
            default: {
                // Work states let the caller drive the head; nothing to queue here.
                break;
            }
        }
    }

    // Idle life: a small look to one side, then back. Angles are degrees.
    void idleLook(float yaw, float pitch) {
        push({yaw, pitch, 1400});
        push({0.0f, 0.0f, 1200});
    }

    // Single moves: hold a pose until the caller sends the next one.
    void glide(float yaw, float pitch, uint16_t ms) { push({yaw, pitch, ms}); }
    void centre(uint16_t ms) { push({0.0f, 0.0f, ms}); }

    // Working glance: swing out quickly, REST at the pose, then ease back. The dwell
    // is what makes it read as looking at something rather than bouncing away.
    void workLook(float yaw, float pitch) {
        push({yaw, pitch, 450});      // swing out
        push({yaw, pitch, 1000});     // hold there
        push({0.0f, 0.0f, 600});      // ease back to centre
    }

    // Sleep: chin down, facing forward. Wake: back to neutral.
    void sleep() { push({0.0f, -10.0f, 1600}); }
    void home() { push({0.0f, 0.0f, 1200}); }

private:
    void push(const Pose& pose) {
        const int next = (tail_ + 1) % kQueue;
        if (next == head_) return;           // queue full: drop the newest request
        queue_[tail_] = pose;
        tail_ = next;
    }

    void nextStep(uint32_t now) {
        const Pose& pose = queue_[head_];
        head_ = (head_ + 1) % kQueue;
        send(pose);
        stepEnd_ = now + pose.ms;
        active_ = true;
    }

    static int rawFor(int zero, float degrees, int sign) {
        return zero + static_cast<int>(lroundf(degrees * 3.2f * sign));
    }

    void send(const Pose& pose) {
        float yaw = pose.yaw, pitch = pose.pitch;
        if (yaw > kYawLimit) yaw = kYawLimit;
        if (yaw < -kYawLimit) yaw = -kYawLimit;
        if (pitch > kPitchHigh) pitch = kPitchHigh;
        if (pitch < kPitchLow) pitch = kPitchLow;
        int yawRaw = rawFor(kYawZeroRaw, yaw, kYawSign);
        int pitchRaw = rawFor(kPitchZeroRaw, pitch, kPitchSign);
        if (yawRaw < 0) yawRaw = 0;
        if (yawRaw > 1000) yawRaw = 1000;
        if (pitchRaw < 0) pitchRaw = 0;
        if (pitchRaw > 1000) pitchRaw = 1000;
        bus_.WritePos(1, static_cast<uint16_t>(yawRaw), pose.ms, 0);
        bus_.WritePos(2, static_cast<uint16_t>(pitchRaw), pose.ms, 0);
    }

    SCSCL bus_;
    Pose queue_[kQueue] = {};
    int head_ = 0, tail_ = 0;
    bool active_ = false;
    uint32_t stepEnd_ = 0;
    uint32_t started_ = 0;
};
}  // namespace posture
