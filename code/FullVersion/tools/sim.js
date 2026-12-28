// Loads the OLED Face Simulator's engine script (the first <script> block,
// which has no DOM access) into a sandbox and returns its globals.
const fs = require("fs");
const vm = require("vm");

const NAMES = [
  "W", "H", "EXPRESSIONS", "PHOTOS", "BOOT_FRAMES", "POOL_FRAMES", "GALLERY_FRAMES",
  "FONT", "MESSAGES", "SOUNDS", "SOUND_RATE", "quantMs", "SPRITE_ART",
  // drawing functions, for reference renders
  "renderPreview", "TRANSITIONS", "GREETING_ANIMS", "ALARM_ANIMS", "renderAlarmScreen",
  "drawText", "drawPhoto", "renderBootStep", "POOL_ANIMS", "animMessage", "renderWaveScene",
  "renderPhotoFolder", "renderPhotoViewer", "renderSound", "blitSprite", "OPEN_MS", "WAVE_MS",
  "LOOP_S", "snapState", "targetsFor", "easeState", "composeFrame", "renderFace",
  // v8: three-position switches and the minigames (undefined in older simulators)
  "drawLeverIndicator", "GAMES", "makeRng", "createArcade", "arcadePress", "arcadeTap", "arcadeHold",
  "arcadeUpdate", "arcadeDraw", "arcadePause", "GAME_STEP",
  // v10: the banner flyby
  "animBannerFlyby", "flybyMs", "bannerMessages",
];

function loadSim(htmlPath) {
  const html = fs.readFileSync(htmlPath, "utf8");
  const start = html.indexOf("<script>");
  const end = html.indexOf("</script>", start);
  if (start < 0 || end < 0) throw new Error("no <script> block found");
  const code = html.slice(start + "<script>".length, end);
  const ctx = { atob: s => Buffer.from(s, "base64").toString("binary"), console };
  vm.createContext(ctx);
  const exported = NAMES.map(n => `${n}: typeof ${n} === "undefined" ? undefined : ${n}`).join(", ");
  vm.runInContext(`${code}\n;globalThis.__sim = { ${exported} };`, ctx, { filename: "simulator.js" });
  return Object.assign(ctx.__sim, { ctx, html });
}

// Copies one function, verbatim, out of anywhere in the page (for example
// the device script, which needs the DOM and so is not loaded as a whole)
function extractFunction(html, name) {
  const start = html.indexOf(`function ${name}(`);
  if (start < 0) throw new Error(`function ${name} not found`);
  let depth = 0;
  for (let i = html.indexOf("{", start); i < html.length; i++) {
    if (html[i] === "{") depth++;
    else if (html[i] === "}" && --depth === 0) return html.slice(start, i + 1);
  }
  throw new Error(`function ${name} never closes`);
}

// One `const NAME = ...;` line, verbatim
function extractConst(html, name) {
  const m = html.match(new RegExp(`const ${name} = [^\\n]*;`));
  if (!m) throw new Error(`const ${name} not found`);
  return m[0];
}

module.exports = { loadSim, extractFunction, extractConst };
