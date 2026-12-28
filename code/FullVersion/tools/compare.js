// Compares the C++ frames with the simulator's, scene by scene, and writes
// a PNG contact sheet of the worst ones: simulator | C++ | difference.
// Usage: node compare.js scenes.txt ref.bin cpp.bin sheet.png
const fs = require("fs");
const zlib = require("zlib");

const [, , scenesPath, refPath, cppPath, pngPath] = process.argv;
const W = 128, H = 64, N = W * H;
const scenes = fs.readFileSync(scenesPath, "utf8").trim().split("\n");
const ref = fs.readFileSync(refPath);
const cpp = fs.readFileSync(cppPath);
if (ref.length !== cpp.length) throw new Error(`sizes differ: ${ref.length} vs ${cpp.length}`);

const results = scenes.map((name, i) => {
  let diff = 0, lit = 0;
  for (let p = 0; p < N; p++) {
    if (ref[i * N + p] !== cpp[i * N + p]) diff++;
    if (ref[i * N + p]) lit++;
  }
  return { i, name, diff, lit };
});

const exact = results.filter(r => r.diff === 0).length;
const near = results.filter(r => r.diff > 0 && r.diff <= 4).length;
const bad = results.filter(r => r.diff > 4);
console.log(`${results.length} scenes: ${exact} identical, ${near} within 4 px, ${bad.length} worse`);
results.filter(r => r.diff > 0).sort((a, b) => b.diff - a.diff).slice(0, 40)
  .forEach(r => console.log(`  ${String(r.diff).padStart(5)} px differ (of ${r.lit} lit)  ${r.name}`));

// ---- contact sheet of the worst scenes --------------------------------
const worst = results.filter(r => r.diff > 0).sort((a, b) => b.diff - a.diff).slice(0, 12);
if (pngPath && worst.length) {
  const S = 2, GAP = 6;
  const sheetW = (W * 3 + GAP * 2) * S + GAP * 2;
  const rowH = H * S + GAP;
  const sheetH = worst.length * rowH + GAP;
  const img = Buffer.alloc(sheetW * sheetH * 3, 40);
  const put = (x, y, rgb) => { const o = (y * sheetW + x) * 3; img[o] = rgb[0]; img[o + 1] = rgb[1]; img[o + 2] = rgb[2]; };
  worst.forEach((r, row) => {
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const a = ref[r.i * N + y * W + x], b = cpp[r.i * N + y * W + x];
      const cols = [a ? [255, 255, 255] : [0, 0, 0], b ? [255, 255, 255] : [0, 0, 0],
        a && b ? [90, 90, 90] : a ? [255, 60, 60] : b ? [60, 160, 255] : [0, 0, 0]];
      cols.forEach((c, k) => {
        for (let dy = 0; dy < S; dy++) for (let dx = 0; dx < S; dx++) {
          put(GAP + k * (W * S + GAP) + x * S + dx, GAP + row * rowH + y * S + dy, c);
        }
      });
    }
  });
  const raw = Buffer.alloc((sheetW * 3 + 1) * sheetH);
  for (let y = 0; y < sheetH; y++) img.copy(raw, y * (sheetW * 3 + 1) + 1, y * sheetW * 3, (y + 1) * sheetW * 3);
  const crcTable = Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
  const crc = b => { let c = 0xffffffff; for (const x of b) c = crcTable[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
  const chunk = (type, data) => {
    const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
    const td = Buffer.concat([Buffer.from(type), data]);
    const c = Buffer.alloc(4); c.writeUInt32BE(crc(td));
    return Buffer.concat([len, td, c]);
  };
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(sheetW, 0); ihdr.writeUInt32BE(sheetH, 4); ihdr[8] = 8; ihdr[9] = 2;
  fs.writeFileSync(pngPath, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
    chunk("IHDR", ihdr), chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
  console.log(`sheet: ${worst.map(r => r.name).join(" | ")}`);
}
process.exitCode = bad.length ? 1 : 0;
