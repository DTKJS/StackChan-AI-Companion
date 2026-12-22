#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace status {
enum State { Idle, Thinking, Reading, Searching, Coding, Running, Waiting, Done, Error, Other };
enum class Agent : uint8_t { Dsh, Codex, Antigravity };

struct Frame {
    State phase = Idle;
    Agent agent = Agent::Dsh;
    bool codex = false;
    char label[16] = {};   // what the agent is doing right now, e.g. "grep"
};

inline int priority(State state) {
    switch (state) {
        case Waiting: return 9;
        case Error: return 8;
        case Running: return 7;
        case Coding: return 6;
        case Searching: return 5;
        case Reading: return 4;
        case Thinking: return 3;
        case Done: return 2;
        case Other: return 1;
        default: return 0;
    }
}

// Exact format: SC <digit>[ <label>]\n. Optional CR before LF. The label is an
// optional printable-ASCII token (a tool name) of at most 15 characters.
class LineReader {
public:
    bool push(char c, Frame& result) {
        if (c == '\n') {
            const bool ok = !overflow_ && used_ >= 4 && memcmp(line_, "SC ", 3) == 0 && valid(line_[3]);
            if (ok) {
                result.phase = static_cast<State>(line_[3] - '0');
                result.agent = Agent::Dsh;
                result.codex = false;
                result.label[0] = '\0';
                if (used_ > 5 && line_[4] == ' ') {
                    size_t length = used_ - 5;
                    if (length > 0 && line_[used_ - 1] == '\r') --length;
                    // Reserved label prefixes keep old single-agent displays readable.
                    const char* label = line_ + 5;
                    if (length > 6 && memcmp(label, "CODEX ", 6) == 0) {
                        result.agent = Agent::Codex;
                        result.codex = true;
                        label += 6;
                        length -= 6;
                    } else if (length > 4 && memcmp(label, "AGY ", 4) == 0) {
                        result.agent = Agent::Antigravity;
                        label += 4;
                        length -= 4;
                    }
                    if (length > sizeof(result.label) - 1) length = sizeof(result.label) - 1;
                    memcpy(result.label, label, length);
                    result.label[length] = '\0';
                }
            }
            used_ = 0;
            overflow_ = false;
            return ok;
        }
        if (used_ == sizeof(line_)) overflow_ = true;
        else line_[used_++] = c;
        return false;
    }

private:
    static bool valid(char c) { return c >= '0' && c <= '9'; }
    char line_[27] = {};  // SC n + space + CODEX + space + 15-byte label + optional CR
    size_t used_ = 0;
    bool overflow_ = false;
};
}  // namespace status
