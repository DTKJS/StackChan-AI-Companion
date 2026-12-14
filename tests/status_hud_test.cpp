#include "../firmware/StackChanStatus/status_hud.h"
#include <cassert>
#include <initializer_list>
#include <cmath>
#include <cstdio>
#include <cstring>

struct Screen {
    uint16_t image[32][320]{};
    void fillRect(int x, int y, int w, int h, uint16_t colour) {
        assert(x >= 0 && x + w <= 320 && y >= 0 && y + h <= 32);
        assert(x + w <= 64 || x >= 256);
        for (int row = y; row < y+h; ++row)
            for (int col = x; col < x+w; ++col) image[row][col] = colour;
    }
};

int main(int argc, char** argv) {
    hud::Battery b;
    assert(b.sample(4.176f) == -1 && b.bars() == -1);
    assert(b.sample(3.944f) == -1);
    assert(b.sample(3.944f) == 68 && b.bars() == 4);
    assert(b.sample(4.176f) == 68 && b.sample(3.944f) == 68);
    assert(b.sample(0) == 68 && b.sample(NAN) == 68);
    assert(b.sample(3.944f) == 68);
    for (int i = 0; i < 40; ++i) b.sample(4.04f);
    assert(b.bars() == 4);
    for (int i = 0; i < 40; ++i) {
        b.sample(i%2 ? 4.048f : 4.032f);
        assert(b.bars() == 4);
    }
    for (int i = 0; i < 15; ++i) b.sample(4.16f);
    assert(b.bars() == 5);
    b.sample(3.46f);
    assert(b.sample(3.46f) <= 10 && b.bars() == 1);
    b.sample(3.30f);
    assert(b.sample(3.30f) == 0 && b.bars() == 0);
    b.sample(0); b.sample(0);
    assert(b.sample(0) == -1 && b.bars() == -1);
    b.sample(4.20f); b.sample(4.20f);
    assert(b.sample(4.20f) == 100 && b.bars() == 5);
    Screen lcd;
    FILE* out=argc > 1 ? fopen(argv[1], "wb") : nullptr;
    assert(argc == 1 || out);
    for(auto link : {hud::Link::Usb,hud::Link::Bluetooth,hud::Link::Offline}) {
        int pct = link==hud::Link::Offline ? 9 : 73;
        int bars = pct < 10 ? 1 : 4;
        hud::drawLink(lcd,link);
        hud::drawBattery(lcd,bars,hud::batteryInk(pct));
        Screen fresh;
        hud::drawLink(fresh,link);
        hud::drawBattery(fresh,bars,hud::batteryInk(pct));
        assert(!memcmp(lcd.image,fresh.image,sizeof(lcd.image)));
        if(out) assert(fwrite(lcd.image,sizeof(lcd.image),1,out)==1);
    }
    if(out) fclose(out);
    puts("PASS: battery settling, transients, hysteresis, low power, sensor faults, link redraw and corner bounds");
}

