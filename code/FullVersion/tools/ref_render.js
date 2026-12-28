// Renders every scene with the simulator's own JavaScript.
// Output: one byte per pixel (0/1), 8192 bytes per scene, in scene order.
// Usage: node ref_render.js <simulator.html> <scenes.txt> <out.bin>
const fs = require("fs");
const vm = require("vm");
const { loadSim, extractFunction, extractConst } = require("./sim");

const [, , htmlPath, scenesPath, outPath] = process.argv;
const sim = loadSim(htmlPath);

// The clock-setting screen lives in the device script: take it verbatim
const CLOCK_FIELDS = ["hour", "minute", "day", "month", "year"];
let renderClockEdit = null;
if (sim.html.includes("function renderClockEdit(")) {
  vm.runInContext(`
    var clockEdit = null, simMs = 0;
    function pad2(n) { return String(n).padStart(2, "0"); }
    ${extractConst(sim.html, "CLOCK_FIELD_NAMES")}
    ${extractFunction(sim.html, "renderClockEdit")}
    globalThis.__clockEdit = (buf, e, ms) => { clockEdit = e; simMs = ms; renderClockEdit(buf); };
  `, sim.ctx);
  renderClockEdit = sim.ctx.__clockEdit;
}
const W = sim.W, H = sim.H;
const TKEYS = ["animations", "randomExpr", "sound", "alarm", "mode", "games"];
const LEVER = ["up", "mid", "down"];

// Minigames. A new game's seed comes from Math.random() in the simulator:
// pin it so both sides start the same game.
const seedRandom = seed => vm.runInContext(`Math.random = () => ${(seed + 0.5) / 1e9};`, sim.ctx);

function playScene(buf, [g, seed, steps, how]) {
  const game = sim.GAMES[Number(g)];
  const st = game.create(sim.makeRng(Number(seed)));
  st.started = true;
  const period = how === "auto" ? 0 : Number(how);
  for (let k = 0; k < Number(steps); k++) {
    if (period ? k % period === 0 : game.auto(st)) game.press(st);
    game.step(st, sim.GAME_STEP);
  }
  game.draw(buf, st);
}

function arcadeScene(buf, [b0, b1, b2, ...tokens]) {
  const best = {};
  [["flight", b0], ["stack", b1], ["run", b2]].forEach(([id, v]) => { if (Number(v)) best[id] = Number(v); });
  const a = sim.createArcade(best);
  for (const tok of tokens) {
    const n = Number(tok.slice(1));
    switch (tok[0]) {
      case "u": for (let i = 0; i < n; i++) sim.arcadeUpdate(a, 1 / 60); break;
      case "p": sim.arcadePress(a); break;
      case "t": seedRandom(n); sim.arcadeTap(a); break;
      case "h": seedRandom(n); sim.arcadeHold(a); break;
      case "a":
        for (let i = 0; i < n; i++) {
          if (a.game && sim.GAMES[a.index].auto(a.game)) sim.arcadePress(a);
          sim.arcadeUpdate(a, 1 / 60);
        }
        break;
      default: throw new Error(`unknown arcade token ${tok}`);
    }
  }
  sim.arcadeDraw(buf, a);
}
const BOOT_IDS = ["birthday", "cake", "blowout", "present", "opening", "wave"];
const KINDS = ["cute", "compliment", "motivation"];
const DAYS = ["SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"];
const p2 = n => String(n).padStart(2, "0");

const lines = fs.readFileSync(scenesPath, "utf8").trim().split("\n");
const out = Buffer.alloc(lines.length * W * H);
lines.forEach((line, n) => {
  const [kind, ...a] = line.trim().split(" ");
  const buf = new Uint8Array(W * H);
  const layer = new Uint8Array(W * H);
  const num = i => parseFloat(a[i]);
  switch (kind) {
    case "expr": sim.renderPreview(buf, layer, sim.EXPRESSIONS[num(0)], num(1), true); break;
    case "trans":
      sim.TRANSITIONS[TKEYS[num(0)]].draw(buf, num(1), { time: "06:45" });
      if (a.length > 2) sim.drawLeverIndicator(buf, LEVER[num(2)]);
      break;
    case "flyby": sim.animBannerFlyby(buf, num(2), sim.bannerMessages()[num(1)], num(0) ? "duck" : "plane"); break;
    case "flybyms": {
      // The flyby's length in ms, as 32 bits along the top row
      const v = sim.flybyMs(sim.bannerMessages()[num(1)], num(0) ? "duck" : "plane");
      for (let b = 0; b < 32; b++) buf[b] = (v >>> b) & 1;
      break;
    }
    case "play": playScene(buf, a); break;
    case "arcade": arcadeScene(buf, a); break;
    case "greet": sim.GREETING_ANIMS[a[0]].draw(buf, num(1)); break;
    case "ring": sim.ALARM_ANIMS.ringing(buf, num(0), { time: "06:45" }); break;
    case "snooze": sim.ALARM_ANIMS.snooze(buf, num(0), { minutes: 5 }); break;
    case "stopped": sim.ALARM_ANIMS.stopped(buf, num(0)); break;
    case "alarmscreen":
      sim.renderAlarmScreen(buf, { h: num(0), m: num(1), on: !!num(2), edit: [null, "hour", "minute"][num(3)], flashOff: !!num(4) });
      break;
    case "clock": {
      // renderClock() from the device script, which needs the DOM; same calls here
      const [h, m, wd, d, mo, y, al] = a.map(Number);
      sim.drawText(buf, `${p2(h)}:${p2(m)}`, 64, 3, 4);
      sim.drawText(buf, DAYS[wd], 64, 38, 1);
      sim.drawText(buf, `${p2(d)}/${p2(mo)}/${y}`, 64, 50, 1);
      if (al) sim.blitSprite(buf, "bell", 6, 5);
      break;
    }
    case "clockedit": {
      if (!renderClockEdit) throw new Error("this simulator has no clock-setting screen");
      const [h, m, day, month, year, field, ms] = a.map(Number);
      renderClockEdit(buf, { field: CLOCK_FIELDS[field], h, m, day, month, year }, ms);
      break;
    }
    case "folder": sim.renderPhotoFolder(buf, num(0), sim.PHOTOS.length); break;
    case "photo": sim.renderPhotoViewer(buf, num(0), num(1)); break;
    case "boot": sim.renderBootStep(buf, layer, BOOT_IDS[num(0)], num(1)); break;
    case "pool": {
      const secs = num(1) / 1000, total = 4;
      const name = a[0];
      if (name === "hearts") sim.POOL_ANIMS.hearts(buf, secs, total);
      else if (name === "sparkles") sim.POOL_ANIMS.sparkles(buf, secs, total);
      else if (name === "study") sim.POOL_ANIMS.study(buf, secs, total);
      else if (name === "finger") sim.POOL_ANIMS.middleFinger(buf, secs, total);
      else if (name === "flowers") sim.POOL_ANIMS.flowers(buf, secs, total);
      else if (name.startsWith("workout")) sim.POOL_ANIMS.workout(buf, secs, total, Number(name.slice(7)));
      break;
    }
    case "wave": sim.renderWaveScene(buf, layer, num(0), num(1)); break;
    case "msg": {
      const kindName = KINDS[num(0)];
      sim.animMessage(buf, num(2), 5, sim.MESSAGES[kindName][num(1)], kindName);
      break;
    }
    default: throw new Error(`unknown scene ${line}`);
  }
  out.set(buf, n * W * H);
});
fs.writeFileSync(outPath, out);
console.log(`rendered ${lines.length} reference frames`);
