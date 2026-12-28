// Desktop harness: renders every scene with the firmware's C++ drawing code.
// Output matches ref_render.js: one byte per pixel, 8192 bytes per scene.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sstream>
#include <fstream>
#include <vector>
#include "anims.h"
#include "assets.h"
#include "expressions.h"
#include "games.h"

using namespace face;

static game::State playState;
static game::Arcade arcadeState;

// play <game> <seed> <steps> <auto | period>: see scenes.js
static void playScene(Canvas &c, std::istringstream &ss) {
    int g; uint32_t seed; int steps; std::string how;
    ss >> g >> seed >> steps >> how;
    game::State &st = playState;
    game::create(st, g, game::makeRng(seed));
    st.started = true;
    int period = how == "auto" ? 0 : atoi(how.c_str());
    for (int k = 0; k < steps; k++) {
        if (period ? k % period == 0 : game::autopilot(st)) game::press(st);
        game::step(st, game::STEP);
    }
    game::draw(c, st);
}

// arcade <best x3> <tokens>: see scenes.js
static void arcadeScene(Canvas &c, std::istringstream &ss) {
    uint32_t best[game::GAME_COUNT];
    ss >> best[0] >> best[1] >> best[2];
    game::Arcade &a = arcadeState;
    game::createArcade(a, best);
    std::string tok;
    while (ss >> tok) {
        uint32_t n = (uint32_t)strtoul(tok.c_str() + 1, nullptr, 10);
        switch (tok[0]) {
            case 'u': for (uint32_t i = 0; i < n; i++) game::arcadeUpdate(a, 1.0 / 60); break;
            case 'p': game::arcadePress(a); break;
            case 't': game::arcadeTap(a, n); break;
            case 'h': game::arcadeHold(a, n); break;
            case 'a':
                for (uint32_t i = 0; i < n; i++) {
                    if (a.hasGame && game::autopilot(a.game)) game::arcadePress(a);
                    game::arcadeUpdate(a, 1.0 / 60);
                }
                break;
            default: fprintf(stderr, "unknown arcade token %s\n", tok.c_str()); exit(1);
        }
    }
    game::arcadeDraw(c, a);
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: render_cpp scenes.txt out.bin\n"); return 2; }
    std::ifstream in(argv[1]);
    FILE *out = fopen(argv[2], "wb");
    static uint8_t pages[BUF_BYTES];
    static uint8_t pixels[W * H];
    std::string line;
    int count = 0;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        std::string kind;
        ss >> kind;
        Canvas c(pages);
        c.clear();
        if (kind == "expr") {
            int i; float t; ss >> i >> t;
            renderPreviewAt(c, EXPRESSIONS[i], t);
        } else if (kind == "trans") {
            int k, pos; float u; ss >> k >> u;
            anim::transition(c, k, u, "06:45");
            if (ss >> pos) anim::leverIndicator(c, pos);
        } else if (kind == "flyby" || kind == "flybyms") {
            // i counts the banner messages: the cute ones short enough to fit
            int duck, i; ss >> duck >> i;
            int index = -1;
            for (int k = 0, seen = 0; k < art::MESSAGE_COUNTS[art::MSG_CUTE]; k++) {
                if (anim::bannerFits(art::MESSAGES[art::MSG_CUTE][k]) && seen++ == i) { index = k; break; }
            }
            if (index < 0) { fprintf(stderr, "no banner message %d\n", i); return 1; }
            const art::Message &msg = art::MESSAGES[art::MSG_CUTE][index];
            if (kind == "flyby") {
                double secs; ss >> secs;
                anim::bannerFlyby(c, secs, msg, duck);
            } else {
                uint32_t v = anim::flybyMs(msg, duck);
                for (int b = 0; b < 32; b++) c.setPx(b, 0, (v >> b) & 1);
            }
        } else if (kind == "play") {
            playScene(c, ss);
        } else if (kind == "arcade") {
            arcadeScene(c, ss);
        } else if (kind == "greet") {
            std::string g; float u; ss >> g >> u;
            if (g == "morning") anim::morning(c, u); else anim::night(c, u);
        } else if (kind == "ring") {
            float s; ss >> s; anim::alarmRinging(c, s, "06:45");
        } else if (kind == "snooze") {
            float u; ss >> u; anim::alarmSnooze(c, u, 5);
        } else if (kind == "stopped") {
            float u; ss >> u; anim::alarmStopped(c, u);
        } else if (kind == "alarmscreen") {
            int h, m, on, edit, flash; ss >> h >> m >> on >> edit >> flash;
            anim::alarmScreen(c, h, m, on, edit, flash);
        } else if (kind == "clock") {
            int h, m, wd, d, mo, y, al; ss >> h >> m >> wd >> d >> mo >> y >> al;
            anim::clockScreen(c, h, m, wd, d, mo, y, al);
        } else if (kind == "clockedit") {
            int h, m, day, month, year, field; uint32_t ms;
            ss >> h >> m >> day >> month >> year >> field >> ms;
            anim::clockEditScreen(c, h, m, day, month, year, field, ms);
        } else if (kind == "folder") {
            uint32_t ms; ss >> ms; anim::photoFolder(c, ms, anim::photoCount());
        } else if (kind == "photo") {
            int i; uint32_t ms; ss >> i >> ms; anim::photoViewer(c, i, ms);
        } else if (kind == "boot") {
            int step; uint32_t ms; ss >> step >> ms; anim::bootStep(c, step, ms);
        } else if (kind == "pool") {
            std::string name; uint32_t ms; ss >> name >> ms;
            float secs = ms / 1000.0f;
            if (name == "hearts") anim::poolHearts(c, secs, 4);
            else if (name == "sparkles") anim::poolSparkles(c, secs, 4);
            else if (name == "study") anim::poolStudy(c, secs, 4);
            else if (name == "finger") anim::poolFinger(c, ms, 4000);
            else if (name == "flowers") anim::poolFlowers(c, ms, 4000);
            else anim::poolWorkout(c, ms, atoi(name.c_str() + 7));
        } else if (kind == "wave") {
            float s, total; ss >> s >> total; anim::waveScene(c, s, total);
        } else if (kind == "msg") {
            int k, i; float s; ss >> k >> i >> s;
            anim::message(c, s, 5, art::MESSAGES[k][i], k);
        } else {
            fprintf(stderr, "unknown scene: %s\n", line.c_str());
            return 1;
        }
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) pixels[y * W + x] = c.getPx(x, y) ? 1 : 0;
        fwrite(pixels, 1, sizeof(pixels), out);
        count++;
    }
    fclose(out);
    printf("rendered %d C++ frames\n", count);
    return 0;
}
