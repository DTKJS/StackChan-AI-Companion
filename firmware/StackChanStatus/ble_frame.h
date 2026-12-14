#pragma once
#include <stdint.h>
#include "protocol.h"

namespace blelink {
// Ignore a wireless packet while a recent valid USB heartbeat owns the display.
inline bool acceptsBle(bool online, bool viaBle, uint32_t now, uint32_t lastFrame) {
    return !online || viaBle || now - lastFrame >= 1500;
}

inline bool decode(const uint8_t* bytes, size_t n, status::Frame& frame) {
    // One ATT write (possibly a long write) carries exactly one SC line.
    if (n < 5 || n > 27 || bytes[n-1] != '\n' || (n > 5 && bytes[4] != ' ')) return false;
    const bool codex = n >= 13 && memcmp(bytes + 5, "CODEX ", 6) == 0;
    if (n > (codex ? 27 : 21)) return false;
    status::LineReader reader;
    for (size_t i = 0; i + 1 < n; ++i) {
        if (bytes[i] < 32 || bytes[i] > 126) return false;
        reader.push(bytes[i], frame);
    }
    return reader.push('\n', frame);
}
} // namespace blelink
