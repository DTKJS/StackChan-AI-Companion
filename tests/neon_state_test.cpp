#include <cassert>
#include "../firmware/StackChanStatus/neon_state.h"

using neon::Face;

int main() {
    status::LineReader reader;
    neon::Timeline timeline;
    auto face = [&](const char* line) {
        status::Frame frame;
        bool ok = false;
        while (*line) ok = reader.push(*line++, frame);
        assert(ok);
        return timeline.select(500, false, true, frame.phase, frame.label);
    };
    for (int i = 0; i < 10; ++i)
        assert(neon::activity(static_cast<status::State>(i), "") == static_cast<Face>(i));
    timeline.intro(Face::boot, 0);
    assert(face("SC 0\n") == Face::boot);
    assert(face("SC 1 CODEX PLANNING\n") == Face::planning);
    assert(face("SC 0\n") == Face::idle); // no intro replay
    assert(face("SC 1 CODEX COMPACTING\n") == Face::compacting);
    assert(face("SC 1 CODEX RESPONDING\n") == Face::responding);
    assert(face("SC 2 CODEX ANALYZING\n") == Face::analyzing);
    assert(face("SC 2 CODEX CHECKING\n") == Face::checking);
    assert(face("SC 2 CODEX REVIEWING\n") == Face::reviewing);
    assert(face("SC 3 CODEX WEBSEARCHING\n") == Face::websearching);
    assert(face("SC 5 CODEX BUILDING\n") == Face::building);
    assert(face("SC 5 CODEX TESTING\n") == Face::testing);
    assert(face("SC 5 CODEX DEBUGGING\n") == Face::debugging);
    assert(face("SC 4 apply_patch\n") == Face::coding);
    assert(face("SC 2 read_file\n") == Face::reading);
    assert(face("SC 1 CODEX WAITING\n") == Face::thinking);
    assert(face("SC 5 CHECKING\n") == Face::running);
    assert(face("SC 6 CODEX WAITING\n") == Face::waiting);
    assert(timeline.select(700, false, false, status::Running, "") == Face::offline);
    assert(timeline.select(800, true, true, status::Idle, "") == Face::sleep);
    timeline.intro(Face::waking, UINT32_MAX - 100);
    assert(timeline.select(30, false, true, status::Idle, "") == Face::waking);
    assert(timeline.select(1600, false, true, status::Idle, "") == Face::idle);
    timeline.intro(Face::waking, 400);
    assert(face("SC 6 CODEX WAITING\n") == Face::waiting);
    assert(face("SC 1 AGY PLANNING\n") == Face::planning);
    assert(face("SC 1 AGY RESPONDING\n") == Face::responding);
    assert(face("SC 3 AGY WEBSEARCHING\n") == Face::websearching);
    assert(face("SC 5 AGY TESTING\n") == Face::testing);
    assert(face("SC 4 AGY edit_file\n") == Face::coding);
}
