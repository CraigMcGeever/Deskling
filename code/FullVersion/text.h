// text.h - the simulator's 5x7 pixel font
// ---------------------------------------------------------------------
// Letters never merge and zero has no dot. Each font pixel becomes a
// scale x scale block. Characters not in the font (space, lower case)
// leave a gap, exactly as in the simulator. Upper case only; there is
// no J or Q.
// ---------------------------------------------------------------------
#pragma once
#include "face_engine.h"
#include "assets.h"

namespace face {

const art::Glyph *glyphFor(char ch);    // nullptr when not in the font

// Width in pixels of the first n characters (n < 0: the whole string)
int  textWidth(const char *text, int scale, int n = -1);

// Left edge at `left` (rounded to a whole pixel), top edge at `top`
void drawTextAt(Canvas &c, const char *text, float left, int top, int scale = 1, int n = -1);

// Centred on cx
void drawText(Canvas &c, const char *text, float cx, int top, int scale = 1);

// The first `shown` letters, already in their final centred places
void typeText(Canvas &c, const char *text, float cx, int top, int scale, float shown);

}  // namespace face
