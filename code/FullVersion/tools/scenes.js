// The list of frames both renderers draw. One scene per line:
//   kind arg1 arg2 ...
// Times avoid exact frame boundaries (multiples of 83 or 100 ms), where
// float (board) and double (browser) can legitimately round differently.
// Usage: node scenes.js <out.txt> <simulator.html>   (the simulator gives the message counts)
const fs = require("fs");
const { loadSim } = require("./sim");
const out = process.argv[2];
const sim = loadSim(process.argv[3]);
const S = [];
const us = [0.03, 0.11, 0.2, 0.33, 0.47, 0.61, 0.77, 0.93];

for (let i = 0; i < 19; i++) for (const t of [0.13, 0.42, 0.77]) S.push(`expr ${i} ${t}`);
// Six switch steps, each with the lever marker in one of the three places
for (let k = 0; k < 6; k++) us.forEach((u, i) => S.push(`trans ${k} ${u} ${(i + k) % 3}`));
for (const g of ["morning", "night"]) for (const u of us) S.push(`greet ${g} ${u}`);
for (const s of [0.13, 0.52, 1.37, 2.81, 3.66]) S.push(`ring ${s}`);
for (const u of [0.07, 0.38, 0.62, 0.91]) S.push(`snooze ${u}`);
for (const u of [0.05, 0.27, 0.71]) S.push(`stopped ${u}`);
S.push("alarmscreen 6 45 1 0 0", "alarmscreen 23 5 0 0 0", "alarmscreen 7 30 1 1 0",
  "alarmscreen 7 30 1 1 1", "alarmscreen 0 55 1 2 0", "alarmscreen 0 55 1 2 1");
S.push("clock 9 41 0 15 11 2026 1", "clock 23 7 3 1 2 2027 0", "clock 12 0 6 29 2 2028 1");
// Setting the clock: every field, flashing on and off, both prompts
const dates = [[9, 41, 15, 11, 2026], [23, 5, 1, 2, 2027], [0, 59, 29, 2, 2028], [7, 0, 31, 12, 2040], [12, 30, 9, 6, 2025]];
dates.forEach((d, i) => {
  for (let field = 0; field < 5; field++) {
    for (const ms of [100, 400, 1600, 1800]) S.push(`clockedit ${d.join(" ")} ${(field + i) % 5} ${ms + 3000 * i}`);
  }
});
for (const ms of [0, 1234, 2001]) S.push(`folder ${ms}`);
for (let i = 0; i < 7; i++) S.push(`photo ${i} ${i % 2 ? 300 : 2000}`);
const bootTimes = [37, 291, 777, 1234, 1777, 2950, 4321];
for (let step = 0; step < 6; step++) for (const ms of bootTimes) S.push(`boot ${step} ${ms}`);
for (const p of ["hearts", "sparkles", "study"]) for (const ms of [130, 470, 1234, 2111, 2777, 3333, 3901]) S.push(`pool ${p} ${ms}`);
for (const p of ["finger", "flowers", "workout0", "workout1", "workout2"]) for (const ms of [130, 1234, 2111, 3444, 3901]) S.push(`pool ${p} ${ms}`);
for (const s of [0.11, 0.73, 2.05, 3.71]) S.push(`wave ${s} 4`);
["cute", "compliment", "motivation"].forEach((kind, k) => {
  for (let i = 0; i < sim.MESSAGES[kind].length; i++) for (const s of [0.37, 2.31, 4.83]) S.push(`msg ${k} ${i} ${s}`);
});

// Banner flyby: every banner message, plane (0) and duck (1), through the whole
// flight. i counts the banner messages (the cute ones short enough to fit).
// flybyms checks both sides agree how long each flyby lasts.
if (sim.animBannerFlyby) {
  const banners = sim.bannerMessages().length;
  for (let i = 0; i < banners; i++) {
    for (const duck of [0, 1]) {
      for (const s of [0.37, 1.13, 2.41, 3.77, 5.03]) S.push(`flyby ${duck} ${i} ${(s + 0.11 * i).toFixed(2)}`);
      S.push(`flybyms ${duck} ${i}`);
    }
  }
}

// ---- Minigames ----------------------------------------------------------------
// play <game> <seed> <steps> <auto | press period>: a game run from scratch at
// 120 Hz, then drawn. Long runs check the physics and the random generator
// as much as the drawing: one wrong step and the frame differs.
for (let g = 0; g < 3; g++) {
  for (const seed of [1, 7, 4242]) {
    for (const steps of [0, 37, 240, 700, 1500, 4000]) S.push(`play ${g} ${seed} ${steps} auto`);
  }
  // Clumsy players: press every n steps (crashes, misses, slices, the zoom-out)
  for (const [seed, period] of [[3, 25], [5, 41], [9, 67], [11, 90]]) {
    for (const steps of [60, 180, 400, 900]) S.push(`play ${g} ${seed} ${steps} ${period}`);
  }
}
// Robo Run: the 100-point flash, drones from 150, night from 700 (if the autopilot lasts)
for (const steps of [1100, 2400, 3200, 6500, 8000]) S.push(`play 2 31 ${steps} auto`);
// Stack: a tall tower, then the camera pulls back after a miss
for (const steps of [3000, 6000]) S.push(`play 1 21 ${steps} auto`);

// arcade <best flight> <best stack> <best run> <tokens>: the menu, ready,
// playing, paused and game-over screens. Tokens, in order:
//   u<n> n frames of 1/60 s   p pad down   t<seed> tap   h<seed> hold
//   a<n> n frames, pressing whenever the game's own autopilot would
const A = (best, script) => S.push(`arcade ${best} ${script}`);
A("0 0 0", "u1");
A("0 0 0", "u53");
A("0 0 0", "u170");
A("12 0 340", "t1 u4");                       // the card sliding to Stack
A("12 0 340", "t1 u9");
A("12 0 340", "t1 u40");                      // Stack's demo
A("12 0 340", "t1 u20 t1 u7");                // sliding to Robo Run
A("12 0 340", "t1 u20 t1 u61");
A("12 0 340", "t1 u20 t1 u20 t1 u33");        // round to Flight again
A("0 0 0", "h77 u3");                         // ready
A("0 0 0", "h77 u40");
A("0 0 0", "h77 u10 p u12");                  // playing
A("0 0 0", "h77 u10 p a200");
A("0 0 0", "h77 u10 p a200 h0 u5");           // paused
A("0 0 0", "h77 u10 p a120 h0 u40 t0 u30");   // resumed
A("0 0 0", "h77 u10 p u90");                  // crashed, game over dropping in
A("0 0 0", "h77 u10 p u140");
A("0 0 0", "h77 u10 p u200");                 // TAP RETRY HOLD MENU
A("5 0 0", "h77 u10 p a400 u150");            // a new best (blinks)
A("5 0 0", "h77 u10 p a400 u181");
A("90 0 0", "h77 u10 p a400 u200");           // not a best
A("0 0 0", "h77 u10 p u200 t55 u10");         // retry: ready again
A("0 0 0", "h77 u10 p u200 h0 u10");          // back to the menu
A("0 7 0", "t0 u20 h5 u20");                  // Stack ready: the block waits
A("0 7 0", "t0 u20 h5 u20 p u30");            // the first tap only starts it
A("0 7 0", "t0 u20 h5 u20 p a600");
A("0 7 0", "t0 u20 h5 u20 p u30 p u40 p u20 p u200");
A("0 7 0", "t0 u20 t0 u20 h9 u15");           // Robo Run ready
A("0 7 0", "t0 u20 t0 u20 h9 u15 p u20");
A("0 7 0", "t0 u20 t0 u20 h9 u15 p a900");
A("0 7 0", "t0 u20 t0 u20 h9 u15 p u400");

fs.writeFileSync(out, S.join("\n") + "\n");
console.log(`${S.length} scenes`);
