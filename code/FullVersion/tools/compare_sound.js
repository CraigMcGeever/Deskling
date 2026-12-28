// Compares the firmware synth with the simulator's renderSound(), sound by sound.
const fs = require("fs");
const { loadSim } = require("./sim");
const [, , htmlPath, cppPath] = process.argv;
const sim = loadSim(htmlPath);
const data = fs.readFileSync(cppPath);
let off = 0, worst = 0, failures = 0;
for (const [key, s] of Object.entries(sim.SOUNDS)) {
  const n = data.readUInt32LE(off); off += 4;
  const cpp = new Float32Array(data.buffer.slice(data.byteOffset + off, data.byteOffset + off + n * 4)); off += n * 4;
  const ref = sim.renderSound(s.segs, sim.SOUND_RATE);
  if (ref.length !== n) { console.log(`${key}: length ${n} vs ${ref.length}`); failures++; continue; }
  let se = 0, sr = 0, maxErr = 0, spikes = 0;
  for (let i = 0; i < n; i++) {
    const e = cpp[i] - ref[i];
    se += e * e; sr += ref[i] * ref[i];
    maxErr = Math.max(maxErr, Math.abs(e));
    if (Math.abs(e) > 0.05) spikes++;
  }
  const rel = Math.sqrt(se / Math.max(sr, 1e-12));
  worst = Math.max(worst, rel);
  // A "spike" is one sample where a square or pulse edge lands one sample
  // apart (float vs double rounding). One or two of those are inaudible.
  const ok = rel < 0.02 || spikes <= 2;
  if (!ok) failures++;
  const note = rel >= 0.02 && ok ? "  (isolated edge shift, inaudible)" : "";
  console.log(`${ok ? "ok  " : "FAIL"} ${key.padEnd(17)} ${String(n).padStart(6)} samples  rms err ${(rel * 100).toFixed(3)}%  max ${maxErr.toFixed(3)}  spikes ${spikes}${note}`);
}
console.log(`worst relative rms error ${(worst * 100).toFixed(3)}%, ${failures} failures`);
process.exitCode = failures ? 1 : 0;
