// Generates the firmware's data files from the OLED Face Simulator:
//   bitmaps.h / bitmaps.cpp   every stored 128x64 frame, in SSD1306 page layout
//   assets.h / assets.cpp     5x7 font, messages, sound library
//   sprites.h                 small pixel-art decorations
// Usage: node gen_assets.js "<simulator.html>" <outDir>
const fs = require("fs");
const path = require("path");
const { loadSim } = require("./sim");

const [, , htmlPath, outDir] = process.argv;
const sim = loadSim(htmlPath);
const W = sim.W, H = sim.H;
const SRC = path.basename(htmlPath);
const HEADER = `// GENERATED from ${SRC} by gen_assets.js. Do not edit by hand:\n// change the simulator and regenerate instead.\n`;

function write(name, text) {
  fs.writeFileSync(path.join(outDir, name), text.replace(/\n/g, "\r\n"));
  console.log(`wrote ${name} (${text.length} chars)`);
}

// ---------------------------------------------------------------------
// Bitmaps: rows of 16 bytes, MSB = leftmost -> SSD1306 pages (LSB = top)
// ---------------------------------------------------------------------
function rowsToPages(bytes) {
  if (bytes.length !== W * H / 8) throw new Error(`frame has ${bytes.length} bytes`);
  const out = new Uint8Array(W * H / 8);
  for (let y = 0; y < H; y++) {
    for (let x = 0; x < W; x++) {
      const i = y * W + x;
      if ((bytes[i >> 3] >> (7 - (i & 7))) & 1) out[(y >> 3) * W + x] |= 1 << (y & 7);
    }
  }
  return out;
}
const fromHex = hex => rowsToPages(Buffer.from(hex, "hex"));
const fromB64 = b64 => rowsToPages(Buffer.from(b64, "base64"));

const unique = [];
const seen = new Map();
function addFrame(pages) {
  const key = Buffer.from(pages).toString("hex");
  if (!seen.has(key)) { seen.set(key, unique.length); unique.push(pages); }
  return seen.get(key);
}

const sequences = [
  ["PHOTOS", sim.PHOTOS.map(fromHex), "Photos folder, 7 photos"],
  ["GALLERY", sim.GALLERY_FRAMES.map(fromB64), "Photo folder icon, a stack fanning in and out"],
  ["BOOT_CAKE", sim.BOOT_FRAMES.cake.map(fromB64), "Birthday: cake with a flickering candle"],
  ["BOOT_PRESENT", sim.BOOT_FRAMES.present.map(fromB64), "Birthday: present waiting to be opened"],
  ["BOOT_OPENING", sim.BOOT_FRAMES.opening.map(fromB64), "Birthday: present opening, heart, heart shrinking"],
  ["POOL_FINGER", sim.POOL_FRAMES.finger.map(fromB64), "18:00 event: middle finger"],
  ["POOL_FLOWERS", sim.POOL_FRAMES.flowers.map(fromB64), "18:00 event: roses"],
  ["POOL_DEADLIFT", sim.POOL_FRAMES.deadlift.map(fromB64), "18:00 event: workout, deadlift"],
  ["POOL_BENCH", sim.POOL_FRAMES.bench.map(fromB64), "18:00 event: workout, bench press"],
  ["POOL_PULLUP", sim.POOL_FRAMES.pullup.map(fromB64), "18:00 event: workout, pull-ups"],
].map(([name, frames, note]) => ({ name, note, idx: frames.map(addFrame) }));

let bh = HEADER + `// Every stored 128x64 frame, already in the SSD1306 page layout that
// u8g2's full buffer uses (8 rows per byte, LSB at the top), so showing
// one is a single 1 KB copy. Identical frames are stored once.
#pragma once
#include <stdint.h>

namespace art {

constexpr int FRAME_BYTES = 1024;
constexpr int FRAME_COUNT = ${unique.length};
extern const uint8_t FRAMES[FRAME_COUNT][FRAME_BYTES];

// A sequence is a list of frame numbers
struct Seq {
    const uint16_t *idx;
    uint16_t count;
    const uint8_t *frame(int i) const { return FRAMES[idx[i]]; }
};

`;
for (const s of sequences) bh += `extern const Seq ${s.name};${" ".repeat(Math.max(1, 16 - s.name.length))}// ${s.idx.length} frames. ${s.note}\n`;
bh += `\n}  // namespace art\n`;
write("bitmaps.h", bh);

let bc = HEADER + `#include "bitmaps.h"\n\nnamespace art {\n\nconst uint8_t FRAMES[FRAME_COUNT][FRAME_BYTES] = {\n`;
unique.forEach((pages, n) => {
  bc += `    {  // ${n}\n`;
  for (let i = 0; i < pages.length; i += 32) {
    bc += "        " + Array.from(pages.slice(i, i + 32), b => "0x" + b.toString(16).padStart(2, "0")).join(",") + ",\n";
  }
  bc += "    },\n";
});
bc += "};\n\n";
for (const s of sequences) {
  const lower = s.name.toLowerCase();
  bc += `static const uint16_t ${lower}_idx[] = { ${s.idx.join(", ")} };\n`;
  bc += `const Seq ${s.name} = { ${lower}_idx, ${s.idx.length} };\n\n`;
}
bc += "}  // namespace art\n";
write("bitmaps.cpp", bc);

// ---------------------------------------------------------------------
// Sprites (XBM: rows padded to bytes, LSB = leftmost)
// ---------------------------------------------------------------------
const enumName = s => s.replace(/([a-z])([A-Z0-9])/g, "$1_$2").toUpperCase();
let sp = HEADER + `// Small pixel-art decorations, pixel-for-pixel the simulator's SPRITE_ART.
// XBM layout (the same as u8g2.drawXBM): one row after another, each row
// padded to whole bytes, least significant bit = leftmost pixel.
#pragma once
#include <stdint.h>

namespace face {

struct Sprite {
    uint8_t w;
    uint8_t h;
    const uint8_t *bits;
};

`;
const spriteNames = Object.keys(sim.SPRITE_ART);
for (const name of spriteNames) {
  const rows = sim.SPRITE_ART[name];
  const w = rows[0].length;
  const bytes = [];
  for (const row of rows) {
    for (let b = 0; b < Math.ceil(w / 8); b++) {
      let v = 0;
      for (let i = 0; i < 8 && b * 8 + i < w; i++) if (row[b * 8 + i] === "#") v |= 1 << i;
      bytes.push(v);
    }
  }
  sp += `// ${name} (${w}x${rows.length})\n${rows.map(r => "//   " + r.replace(/\./g, " ")).join("\n")}\n`;
  sp += `static const uint8_t ${name}_bits[] = { ${bytes.map(b => "0x" + b.toString(16).padStart(2, "0")).join(", ")} };\n\n`;
}
sp += "enum SpriteId : uint8_t {\n";
spriteNames.forEach((n, i) => { sp += `    SPR_${enumName(n)}${i === 0 ? " = 0" : ""},\n`; });
sp += "    SPRITE_COUNT\n};\n\nstatic const Sprite SPRITES[SPRITE_COUNT] = {\n";
for (const n of spriteNames) sp += `    { ${sim.SPRITE_ART[n][0].length}, ${sim.SPRITE_ART[n].length}, ${n}_bits },\n`;
sp += "};\n\n}  // namespace face\n";
write("sprites.h", sp);

// ---------------------------------------------------------------------
// Font, messages and sounds
// ---------------------------------------------------------------------
const glyphs = Object.entries(sim.FONT).map(([ch, rows]) => {
  const w = rows[0].length;
  const bits = rows.map(r => { let v = 0; for (let i = 0; i < w; i++) if (r[i] === "#") v |= 1 << i; return v; });
  return { ch, w, bits };
});
const glyphIndex = new Array(96).fill(-1);
glyphs.forEach((g, i) => { glyphIndex[g.ch.charCodeAt(0) - 32] = i; });

// Sounds: face chirps must follow the expression order
const soundKeys = Object.keys(sim.SOUNDS);
sim.EXPRESSIONS.forEach((e, i) => {
  if (soundKeys[i] !== `face_${e.id}`) throw new Error(`sound ${i} is ${soundKeys[i]}, expected face_${e.id}`);
});
const sndEnum = k => "SND_" + enumName(k);

let ah = HEADER + `// Small data tables taken straight from the simulator.
#pragma once
#include <stdint.h>

namespace art {

// ---- 5x7 font: letters never merge, zero has no dot -------------------
// rows[y] bit x (LSB = leftmost) is a lit pixel; w is 1 to 5.
struct Glyph {
    char ch;
    uint8_t w;
    uint8_t rows[7];
};
constexpr int GLYPH_COUNT = ${glyphs.length};
extern const Glyph GLYPHS[GLYPH_COUNT];
extern const int8_t GLYPH_INDEX[96];     // by (char - 32), -1 = not in the font

// ---- Messages for the 18:00 pool --------------------------------------
struct Message {
    const char *text;
    bool heart;                          // adds a beating heart under the words
};
enum MessageKind : uint8_t { MSG_CUTE, MSG_COMPLIMENT, MSG_MOTIVATION, MSG_KIND_COUNT };
extern const Message *const MESSAGES[MSG_KIND_COUNT];
extern const uint8_t MESSAGE_COUNTS[MSG_KIND_COUNT];

// ---- Sounds -------------------------------------------------------------
// Each sound is a list of segments. A segment is one tone gliding from f0
// to f1 Hz over ms milliseconds (a multiple of 4). f0 = 0 is a rest.
enum Wave : uint8_t { WAVE_TRIANGLE = 0, WAVE_PULSE = 1, WAVE_SQUARE = 2, WAVE_NOISE = 3 };
struct Seg {
    uint16_t f0, f1;
    uint16_t ms;
    uint8_t wave;                        // Wave
    uint8_t vol;                         // 0..7
    uint8_t wobble;                      // 0 none, 1 gentle, 2 warble, 3 growl
    uint8_t pluck;                       // 1 = dies away like a bell
};
struct SoundDef {
    const char *label;
    const Seg *segs;
    uint8_t count;
    bool loop;                           // repeats until stopped (the alarm)
};
enum SoundId : uint8_t {
${soundKeys.map((k, i) => `    ${sndEnum(k)}${i === 0 ? " = 0" : ""},`).join("\n")}
    SOUND_COUNT,
    SND_NONE = 255
};
constexpr uint8_t SND_FACE_FIRST = SND_FACE_SMILEY;   // + expression index
constexpr uint32_t SOUND_RATE = ${sim.SOUND_RATE};
extern const SoundDef SOUNDS[SOUND_COUNT];

}  // namespace art
`;
write("assets.h", ah);

const cstr = s => JSON.stringify(s);
let ac = HEADER + `#include "assets.h"\n\nnamespace art {\n\nconst Glyph GLYPHS[GLYPH_COUNT] = {\n`;
for (const g of glyphs) {
  ac += `    { ${g.ch === "'" ? "'\\''" : `'${g.ch}'`}, ${g.w}, { ${g.bits.map(b => "0x" + b.toString(16).padStart(2, "0")).join(", ")} } },\n`;
}
ac += `};\n\nconst int8_t GLYPH_INDEX[96] = {\n`;
for (let i = 0; i < 96; i += 16) ac += "    " + glyphIndex.slice(i, i + 16).join(", ") + ",\n";
ac += "};\n\n";

const kinds = [["cute", "MSG_CUTE"], ["compliment", "MSG_COMPLIMENT"], ["motivation", "MSG_MOTIVATION"]];
for (const [k] of kinds) {
  ac += `static const Message msg_${k}[] = {\n`;
  for (const m of sim.MESSAGES[k]) ac += `    { ${cstr(m.text)}, ${m.heart ? "true" : "false"} },\n`;
  ac += "};\n";
}
ac += `const Message *const MESSAGES[MSG_KIND_COUNT] = { ${kinds.map(([k]) => `msg_${k}`).join(", ")} };\n`;
ac += `const uint8_t MESSAGE_COUNTS[MSG_KIND_COUNT] = { ${kinds.map(([k]) => sim.MESSAGES[k].length).join(", ")} };\n\n`;

ac += "// { f0, f1, ms, wave, vol, wobble, pluck }\n";
for (const k of soundKeys) {
  ac += `static const Seg snd_${k}[] = {\n`;
  for (const [w, f0, f1, ms, vol, wob, pluck] of sim.SOUNDS[k].segs) {
    ac += `    { ${Math.round(f0)}, ${Math.round(f1)}, ${sim.quantMs(ms)}, ${w}, ${vol}, ${wob}, ${pluck} },\n`;
  }
  ac += "};\n";
}
ac += "\nconst SoundDef SOUNDS[SOUND_COUNT] = {\n";
for (const k of soundKeys) {
  const s = sim.SOUNDS[k];
  ac += `    { ${cstr(s.label)}, snd_${k}, ${s.segs.length}, ${s.loop ? "true" : "false"} },\n`;
}
ac += "};\n\n}  // namespace art\n";
write("assets.cpp", ac);

console.log(`frames: ${sequences.reduce((a, s) => a + s.idx.length, 0)} used, ${unique.length} unique (${unique.length} KB)`);
