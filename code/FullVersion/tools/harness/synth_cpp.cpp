// Renders one pass of every sound with the firmware synth: float32 samples, back to back.
#include <cstdio>
#include <vector>
#include "synth.h"

int main(int argc, char **argv) {
    FILE *out = fopen(argv[1], "wb");
    for (int id = 0; id < art::SOUND_COUNT; id++) {
        snd::Voice v;
        snd::start(v, id);
        // one pass: count the samples the way the simulator does
        uint32_t total = 0;
        for (int s = 0; s < art::SOUNDS[id].count; s++) total += ((uint32_t)art::SOUNDS[id].segs[s].ms * art::SOUND_RATE + 500) / 1000;
        std::vector<float> buf(total);
        // render in odd-sized blocks to exercise block boundaries
        uint32_t done = 0;
        while (done < total) {
            int n = (int)std::min<uint32_t>(173, total - done);
            snd::render(v, buf.data() + done, n);
            done += n;
        }
        fwrite(&total, 4, 1, out);
        fwrite(buf.data(), 4, total, out);
    }
    fclose(out);
    return 0;
}
