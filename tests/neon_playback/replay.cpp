// Build with the generated neon_data.h, the M5GFX headers and zlib. No USB I/O.
#include "neon_player.h"
#include <fstream>
#include <vector>
#include <algorithm>
using namespace neon;

static Player player;
static uint16_t saved[200][320];

static void checkFrames(const uint8_t* data) {
    player.attachMidpoints(data);
    const int rate = data ? 30 : 15;
    assert(player.targetFps() == unsigned(rate));
    uint32_t now = UINT32_MAX-1250;
    for (const auto& c : clips) {
        for (int i = 0; i < 4 * rate; ++i) {
            const uint32_t t = now + 1000 * i / rate;
            int before = M5.Display.draws;
            player.update(t, c.face, i==0);
            assert(player.face() == c.face && M5.Display.draws == before+1);
            memcpy(saved, M5.Display.img, sizeof(saved));
            // A forced full repaint has to match the optimized partial update.
            player.update(t, c.face, true);
            assert(!memcmp(saved, M5.Display.img, sizeof(saved)));
            player.update(now + 1000*(i+1)/rate - 1, c.face, false);
            assert(M5.Display.draws == before+2);
        }
        now += 4000;
        int before = M5.Display.draws;
        player.update(now, c.face, false);
        assert(player.face() == (c.face==Face::done ? Face::idle : c.face));
        if (c.face==Face::error) assert(M5.Display.draws==before);
        now += 500;
    }
}

int main(int argc, char** argv) {
    assert(argc >= 2);
    std::vector<uint8_t> data(extraSize);
    std::ifstream in(argv[1], std::ios::binary);
    in.read(reinterpret_cast<char*>(data.data()), data.size());
    assert(in && crc32(0, data.data(), data.size())==extraCrc);
    checkFrames(nullptr);
    checkFrames(data.data());
    uint32_t now = UINT32_MAX-100;
    player.update(now-10, Face::reading, true);
    assert(player.update(now, Face::coding, false));
    assert(player.face()==Face::coding);
    for (int i=1; i<=8; ++i) {
        player.update(now+30*i, Face::coding, false);
        if (i==4) {
            assert(M5.Display.img[94][106] && M5.Display.img[94][214]);
            assert(!M5.Display.img[50][106] && !M5.Display.img[120][214]);
        }
    }
    memcpy(saved,M5.Display.img,sizeof(saved));
    player.update(now+240, Face::coding, true);
    assert(!memcmp(saved,M5.Display.img,sizeof(saved)));
    // Alerts and rapid changes must not wait behind the old animation.
    for (auto face : {Face::waiting, Face::error, Face::running}) {
        player.update(500, Face::reading, true);
        player.update(600, Face::checking, false);
        player.update(660, Face::checking, false);
        int before=M5.Display.draws;
        assert(player.update(665, face, false));
        assert(player.face()==face && M5.Display.draws==before+1);
    }
    if (argc==3) {
        std::ofstream out(argv[2],std::ios::binary);
        player.update(900, Face::running, true);
        now=1000;
        for (auto f : {Face::thinking,Face::reading,Face::coding,Face::running}) {
            for (int i=0;i<8;++i){
                player.update(now+i*30,f,false);
                out.write(reinterpret_cast<char*>(M5.Display.img),sizeof(M5.Display.img));
            }
            now+=240;
            for(int i=0;i<36;++i){
                player.update(now+i*1000/30,f,false);
                out.write(reinterpret_cast<char*>(M5.Display.img),sizeof(M5.Display.img));
            }
            now+=1200;
        }
        assert(out);
    }
    printf("PASS: 24 clips at 15/30 Hz, partial redraw, clock rollover, blink, alert and interruption\n");
}
