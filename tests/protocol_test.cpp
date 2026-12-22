#include <assert.h>
#include <string.h>
#include "../firmware/StackChanStatus/protocol.h"

int main() {
    status::LineReader reader;
    status::Frame frame;
    int count = 0;
    const char* stream = "junk\nSC 1\r\nSC x\nSC 4 extra\nSC 8 grep\r\nSC 2\nSC 4 CODEX CODING\nSC 4 apply_patch\nSC 3 CODEX SEARCHING\r\nSC 0\nSC 3 CODEX WEBSEARCHING\nSC 4 AGY CODING\nSC 3 AGY WEBSEARCHING\r\n";
    for (const char* p = stream; *p; ++p) {
        if (!reader.push(*p, frame)) continue;
        ++count;
        if (count == 1) {
            assert(frame.phase == status::Thinking);
            assert(frame.label[0] == '\0');
        }
        if (count == 2) {
            assert(frame.phase == status::Coding && strcmp(frame.label, "extra") == 0);
        }
        if (count == 3) {
            assert(frame.phase == status::Error && strcmp(frame.label, "grep") == 0);
        }
        if (count == 4) {
            assert(frame.phase == status::Reading && frame.label[0] == '\0');
        }
        if (count == 5) assert(frame.codex && frame.phase == status::Coding && strcmp(frame.label, "CODING") == 0);
        if (count == 6) assert(!frame.codex && frame.phase == status::Coding && strcmp(frame.label, "apply_patch") == 0);
        if (count == 7) assert(frame.codex && frame.phase == status::Searching && strcmp(frame.label, "SEARCHING") == 0);
        if (count == 8) assert(!frame.codex && frame.phase == status::Idle && !frame.label[0]);
        if (count == 9) assert(frame.codex && frame.agent == status::Agent::Codex && frame.phase == status::Searching && strcmp(frame.label, "WEBSEARCHING") == 0);
        if (count == 10) assert(!frame.codex && frame.agent == status::Agent::Antigravity && frame.phase == status::Coding && strcmp(frame.label, "CODING") == 0);
        if (count == 11) assert(!frame.codex && frame.agent == status::Agent::Antigravity && frame.phase == status::Searching && strcmp(frame.label, "WEBSEARCHING") == 0);
    }
    assert(count == 11);
    assert(status::priority(status::Waiting) > status::priority(status::Running));
    assert(status::priority(status::Error) > status::priority(status::Coding));
}
