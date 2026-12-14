#pragma once
#include <stdint.h>
#include "protocol.h"

namespace neon {
enum class Face : uint8_t {
    idle, thinking, reading, searching, coding, running, waiting, done, error, other,
    planning, websearching, analyzing, reviewing, checking, testing, debugging, building,
    responding, compacting, boot, offline, sleep, waking, count
};

// Only refine a matching phase. A tool name must never turn into an approval prompt.
inline Face activity(status::State phase, const char* uppercase) {
    static constexpr struct { status::State phase; const char* label; Face face; } details[] = {
        {status::Thinking, "PLANNING", Face::planning},
        {status::Thinking, "RESPONDING", Face::responding},
        {status::Thinking, "COMPACTING", Face::compacting},
        {status::Searching, "WEBSEARCHING", Face::websearching},
        {status::Reading, "ANALYZING", Face::analyzing},
        {status::Reading, "REVIEWING", Face::reviewing},
        {status::Reading, "CHECKING", Face::checking},
        {status::Running, "TESTING", Face::testing},
        {status::Running, "DEBUGGING", Face::debugging},
        {status::Running, "BUILDING", Face::building},
    };
    for (const auto& item : details) {
        if (phase == item.phase && strcmp(uppercase, item.label) == 0) return item.face;
    }
    static constexpr Face base[] = {Face::idle, Face::thinking, Face::reading, Face::searching,
        Face::coding, Face::running, Face::waiting, Face::done, Face::error, Face::other};
    return base[phase];
}

class Timeline {
public:
    void intro(Face pose, uint32_t now) {
        intro_ = pose;
        until_ = now + (pose == Face::boot ? 2000 : 1550);
    }

    Face select(uint32_t now, bool asleep, bool online, status::State phase, const char* label) {
        // Never let an intro obscure live work or replay after a short action.
        if (asleep || (online && phase != status::Idle) || static_cast<int32_t>(now - until_) >= 0)
            intro_ = Face::idle;
        if (asleep) return Face::sleep;
        if (intro_ != Face::idle) return intro_;
        return online ? activity(phase, label) : Face::offline;
    }

private:
    Face intro_ = Face::idle; // no active intro
    uint32_t until_ = 0;
};
} // namespace neon
