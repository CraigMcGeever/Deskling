// text.cpp - the simulator's 5x7 pixel font
#include <string.h>
#include "text.h"

namespace face {

const art::Glyph *glyphFor(char ch) {
    int i = (unsigned char)ch - 32;
    if (i < 0 || i >= 96 || art::GLYPH_INDEX[i] < 0) return nullptr;
    return &art::GLYPHS[art::GLYPH_INDEX[i]];
}

int textWidth(const char *text, int scale, int n) {
    if (n < 0) n = (int)strlen(text);
    int cols = 0;
    for (int i = 0; i < n && text[i]; i++) {
        const art::Glyph *g = glyphFor(text[i]);
        cols += (g ? g->w : 3) + 1;
    }
    return (cols - 1) * scale;
}

void drawTextAt(Canvas &c, const char *text, float left, int top, int scale, int n) {
    if (n < 0) n = (int)strlen(text);
    int x = jsRound(left);
    for (int k = 0; k < n && text[k]; k++) {
        const art::Glyph *g = glyphFor(text[k]);
        if (!g) {
            x += 4 * scale;
            continue;
        }
        for (int gy = 0; gy < 7; gy++) {
            uint8_t row = g->rows[gy];
            for (int gx = 0; gx < g->w; gx++) {
                if (!(row & (1 << gx))) continue;
                for (int j = 0; j < scale; j++) {
                    for (int i = 0; i < scale; i++) c.setPx(x + gx * scale + i, top + gy * scale + j, true);
                }
            }
        }
        x += (g->w + 1) * scale;
    }
}

void drawText(Canvas &c, const char *text, float cx, int top, int scale) {
    drawTextAt(c, text, cx - textWidth(text, scale) / 2.0f, top, scale);
}

void typeText(Canvas &c, const char *text, float cx, int top, int scale, float shown) {
    int n = (int)floorf(shown);
    if (n <= 0) return;
    drawTextAt(c, text, cx - textWidth(text, scale) / 2.0f, top, scale, n);
}

}  // namespace face
