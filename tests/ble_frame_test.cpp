#include <cassert>
#include <cstring>
#include "../firmware/StackChanStatus/ble_frame.h"

int main() {
    status::Frame frame;
    auto parse = [&](const char* p) {
        return blelink::decode(reinterpret_cast<const uint8_t*>(p), strlen(p), frame);
    };
    assert(parse("SC 0\n") && frame.phase == status::Idle);
    assert(parse("SC 4 apply_patch\n") && !frame.codex && !strcmp(frame.label,"apply_patch"));
    assert(parse("SC 3 CODEX WEBSEARCHING\n") && frame.codex && !strcmp(frame.label,"WEBSEARCHING"));
    assert(parse("SC 6 CODEX WAITING\n") && frame.phase == status::Waiting);
    assert(parse("SC 5 CODEX 123456789012345\n"));
    assert(!parse("SC 5 CODEX 1234567890123456\n"));
    assert(!parse("SC 5 1234567890123456\n"));
    assert(!parse("SC 4 CODEX CODING"));
    assert(!parse("SC 1\nSC 6\n"));
    assert(!parse("SC 4\tbad\n"));
    assert(!parse("SC x\n"));
    assert(!parse(""));
    using blelink::acceptsBle;
    assert(acceptsBle(false, false, 1, 0));
    assert(acceptsBle(true, true, 1, 0));
    assert(!acceptsBle(true, false, 2500, 1001));
    assert(acceptsBle(true, false, 2501, 1001));
    assert(!acceptsBle(true, false, 200, UINT32_MAX-400));
    assert(acceptsBle(true, false, 1200, UINT32_MAX-400));
}
