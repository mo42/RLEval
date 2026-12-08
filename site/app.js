// RLEval results page. Data comes from data.js, written by build.py.
{
const D = window.RLEVAL_DATA;
const A = D.algorithms, W = D.worlds.map(w => w.name);
const col = i => `var(--s${i})`;
const esc = s => String(s).replace(/[&<>"']/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));
const inline = n => n === n.toUpperCase() || n === "PoWER" ? n : n.toLowerCase();
const f2 = x => x == null ? "–" : (Math.abs(x) < 10 ? x.toFixed(2) : x.toFixed(0));
const tip = document.getElementById("tip");
const showTip = (ev, title, rows) => {
  tip.innerHTML = `<div class="t">${esc(title)}</div>` + rows.map(r =>
    `<div class="r">${r.c ? `<span class="key" style="background:${r.c}"></span>` : ""}<b>${esc(r.v)}</b><span>${esc(r.n)}</span></div>`).join("");
  tip.style.display = "block";
  const b = tip.getBoundingClientRect();
  let x = ev.clientX + 14, y = ev.clientY + 14;
  if (x + b.width > innerWidth - 8) x = ev.clientX - b.width - 14;
  if (y + b.height > innerHeight - 8) y = ev.clientY - b.height - 14;
  tip.style.left = Math.max(8, x) + "px"; tip.style.top = Math.max(8, y) + "px";
};
const hideTip = () => { tip.style.display = "none"; };
const reduced = matchMedia("(prefers-reduced-motion: reduce)").matches;

// Hero: every run of the selected task, one cell per seed.
const runsEl = document.getElementById("runs"), heroNote = document.getElementById("heroNote");
let heroTask = D.hero;
const pctRef = Math.round((1 - D.solvedThreshold) * 100);
const renderRuns = h => {
  heroTask = h;
  heroNote.textContent = `Every ${W[h].toLowerCase()} run, one cell per seed, sorted. The fill is the final score; the number counts runs within ${pctRef}% of the reference.`;
  const ok = a => D.final[a].scores[h].filter(s => s >= D.solvedThreshold).length;
  const median = a => { const v = D.final[a].scores[h].slice().sort((p, q) => p - q); return v[Math.floor(v.length / 2)]; };
  const order = A.map((_, a) => a).sort((a, b) => ok(b) - ok(a) || median(b) - median(a));
  runsEl.innerHTML = order.map(a => {
    const sc = D.final[a].scores[h];
    const sorted = sc.map((s, i) => [s, i]).sort((p, q) => q[0] - p[0]);
    return `<div class="run"><div class="n">${ok(a)}</div><div class="who"><span class="key" style="background:${col(a)}"></span>${esc(A[a])}</div>
      <div class="cells">${sorted.map(([s, i]) => {
        const pct = Math.max(4, Math.min(100, s * 100));
        return `<div class="cell${s >= D.solvedThreshold ? " ok" : ""}" tabindex="0" data-a="${a}" data-s="${i}" data-v="${s}"><i style="height:${pct}%;background:${col(a)}"></i></div>`;
      }).join("")}</div></div>`;
  }).join("");
};
{
  const cellTip = ev => {
    const c = ev.target.closest(".cell"); if (!c) return;
    const h = heroTask, s = +c.dataset.v, ret = D.worlds[h].zero + s * (D.worlds[h].best - D.worlds[h].zero);
    const r = ev.type === "focusin" ? c.getBoundingClientRect() : null;
    showTip(r ? {clientX: r.right, clientY: r.bottom} : ev, `${A[c.dataset.a]}, ${W[h]}, seed ${c.dataset.s}`,
      [{v: f2(s), n: "final score"}, {v: ret.toFixed(0), n: "return (mean of evaluation episodes)"}]);
  };
  runsEl.addEventListener("pointermove", cellTip); runsEl.addEventListener("focusin", cellTip);
  runsEl.addEventListener("pointerleave", hideTip); runsEl.addEventListener("focusout", hideTip);
}

// Hero: animated episodes.
{
  const svg = document.getElementById("lanes"), tabs = document.getElementById("tabs"), cap = document.getElementById("cap");
  let w = D.hero, t0 = performance.now(), paused = reduced, pausedAt = 0, raf = 0;
  tabs.innerHTML = W.map((n, i) => `<button type="button" data-w="${i}" aria-pressed="${i === w}">${esc(n)}</button>`).join("") +
    `<button type="button" class="ctl" id="play">${reduced ? "Play" : "Pause"}</button>`;
  const play = document.getElementById("play");
  const ground = "var(--axis)", ink = "var(--ink)";
  // Poles are drawn first, so a hanging pole passes behind the cart.
  const cart = (x, y, poles) => poles.map(([len, th, c, wd]) => `<line x1="${x}" y1="${y - 24}" x2="${x + len * Math.sin(th)}" y2="${y - 24 - len * Math.cos(th)}" stroke="${c}" stroke-width="${wd}" stroke-linecap="round"/>`).join("") +
    `<rect x="${x - 26}" y="${y - 24}" width="52" height="24" rx="4" fill="${ink}"/>` +
    `<circle cx="${x - 14}" cy="${y + 2}" r="5" fill="var(--bg)" stroke="${ink}" stroke-width="2"/><circle cx="${x + 14}" cy="${y + 2}" r="5" fill="var(--bg)" stroke="${ink}" stroke-width="2"/>` +
    `<circle cx="${x}" cy="${y - 24}" r="4" fill="var(--bg)" stroke="${ink}" stroke-width="2"/>`;
  const track = (Wd, y) => `<line x1="40" x2="${Wd - 40}" y1="${y}" y2="${y}" stroke="${ground}" stroke-width="2"/>`;
  const trackX = (v, Wd) => Wd / 2 + v * (Wd / 2 - 40); // v in [-1, 1]
  const angle = (c, s) => Math.atan2(s, c);
  // Fraction of an episode's frames with the pole (or pendulum) near upright.
  const uprightFor = (rows, ci, si, ep, dt) => (rows.filter(r => r[ci] > Math.cos(0.3)).length * ep.stride * dt).toFixed(1);
  const fmt = x => x.toFixed(1);
  // Per task: seconds per step, playback speed-up, scene, finished status, caption.
  const tasks = {
    "Pendulum": {dt: 0.05, speed: 1, side: true, cap: "Pendulum of 1 m; the motor is too weak to lift it directly, so it has to swing up. Real time.",
      scene: (s, Wd, H, c) => {
        const cx = Wd / 2, cy = H / 2 + 12, L = Math.min(Wd / 2 - 16, H / 2 - 30), th = angle(s[0], s[1]);
        return `<circle cx="${cx}" cy="${cy}" r="${L}" fill="none" stroke="var(--rule)" stroke-dasharray="3 5"/><line x1="${cx}" x2="${cx}" y1="${cy - L - 8}" y2="${cy - L + 8}" stroke="${ink}" stroke-width="2"/>` +
          `<line x1="${cx}" y1="${cy}" x2="${cx + L * Math.sin(th)}" y2="${cy - L * Math.cos(th)}" stroke="${c}" stroke-width="6" stroke-linecap="round"/><circle cx="${cx + L * Math.sin(th)}" cy="${cy - L * Math.cos(th)}" r="9" fill="${c}" stroke="var(--bg)" stroke-width="2"/><circle cx="${cx}" cy="${cy}" r="4" fill="var(--bg)" stroke="${ink}" stroke-width="2"/>`;
      },
      done: (rows, n, ep, dt) => `upright ${uprightFor(rows, 0, 1, ep, dt)} s of ${fmt(n * dt)} s`},
    "Acrobot": {dt: 0.2, speed: 4, side: true, cap: "Two links of 1 m with a motor only at the elbow; the dashed line is the bar the tip has to reach. Four times real time.",
      scene: (s, Wd, H, c) => {
        const L = Math.min((H - 34) / 4, Wd / 4.6), cx = Wd / 2, cy = 26 + 2 * L, t1 = angle(s[0], s[1]), t2 = angle(s[2], s[3]);
        const x1 = cx + L * Math.sin(t1), y1 = cy + L * Math.cos(t1), x2 = x1 + L * Math.sin(t1 + t2), y2 = y1 + L * Math.cos(t1 + t2);
        return `<line x1="${cx - 2.2 * L}" x2="${cx + 2.2 * L}" y1="${cy - L}" y2="${cy - L}" stroke="${ground}" stroke-width="2" stroke-dasharray="6 5"/>` +
          `<line x1="${cx}" y1="${cy}" x2="${x1}" y2="${y1}" stroke="${ink}" stroke-width="6" stroke-linecap="round"/><line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" stroke="${c}" stroke-width="6" stroke-linecap="round"/>` +
          `<circle cx="${cx}" cy="${cy}" r="4" fill="var(--bg)" stroke="${ink}" stroke-width="2"/><circle cx="${x1}" cy="${y1}" r="4" fill="var(--bg)" stroke="${ink}" stroke-width="2"/>`;
      },
      done: (rows, n, ep, dt) => n < 500 ? `reached the bar after ${fmt(n * dt)} s` : "never reached the bar"},
    "Cart-pole swing-up": {dt: 0.02, speed: 1, cap: "The pole starts hanging down; it has to be swung up and balanced without the cart leaving the track. Real time.",
      scene: (s, Wd, H, c) => {
        const y = H / 2 + 22, L = H / 2 - 22;
        return track(Wd, y + 8) + cart(trackX(s[0], Wd), y, [[L, angle(s[2], s[3]), c, 6]]);
      },
      done: (rows, n, ep, dt) => n < 500 ? `left the track after ${fmt(n * dt)} s` : `upright ${uprightFor(rows, 2, 3, ep, dt)} s of ${fmt(n * dt)} s`},
    "Mountain car": {dt: 0.02, speed: 1, cap: "The engine is too weak to drive up directly; the car has to rock back and forth to build momentum. Real time at 50 steps per second.",
      scene: (s, Wd, H, c) => {
        const x0 = -1.2, x1 = 0.6, px = v => 20 + (v - x0) / (x1 - x0) * (Wd - 40), py = v => H - 18 - (Math.sin(3 * v) + 1) / 2 * (H - 60);
        let d = ""; for (let i = 0; i <= 60; i++) { const v = x0 + (x1 - x0) * i / 60; d += (i ? "L" : "M") + px(v).toFixed(1) + " " + py(v).toFixed(1); }
        const p = s[0], ang = Math.atan2(py(p + 0.01) - py(p), px(p + 0.01) - px(p)) * 180 / Math.PI;
        return `<path d="${d}" fill="none" stroke="${ground}" stroke-width="2"/><line x1="${px(0.5)}" x2="${px(0.5)}" y1="${py(0.5)}" y2="${py(0.5) - 34}" stroke="${ink}" stroke-width="2"/><path d="M${px(0.5)} ${py(0.5) - 34}l16 6l-16 6z" fill="${c}"/>` +
          `<g transform="translate(${px(p)} ${py(p)}) rotate(${ang})"><rect x="-16" y="-18" width="32" height="14" rx="4" fill="${c}"/><circle cx="-9" cy="-3" r="4" fill="${ink}"/><circle cx="9" cy="-3" r="4" fill="${ink}"/></g>`;
      },
      done: (rows, n, ep, dt) => n < 1000 ? `reached the top after ${fmt(n * dt)} s` : "never reached the top"},
    "Double pole": {dt: 0.02, speed: 1, cap: "Long pole (1 m) in colour, short pole (0.1 m) in the colour of the cart, drawn at twice its length so it stays visible. Real time.",
      scene: (s, Wd, H, c) => {
        const y = H - 22, L = H - 76;
        return track(Wd, y + 8) + cart(trackX(s[0] / 2.4, Wd), y, [[L, s[2], c, 6], [L * 0.2, s[4], ink, 7]]);
      },
      done: (rows, n, ep, dt) => n >= 1000 ? `balanced for the full ${fmt(n * dt)} s` : `fell after ${fmt(n * dt)} s`},
  };
  const task = () => tasks[W[w]];
  const status = (ep, k, lane) => {
    const rows = lane ? ep.trained : ep.untrained, n = ep.lengths[lane], t = task();
    if (k < rows.length - 1) return `${fmt(Math.min(k * ep.stride, n) * t.dt)} s`;
    return t.done(rows, n, ep, t.dt);
  };
  const frame = now => {
    const ep = D.episodes[w], len = Math.max(ep.untrained.length, ep.trained.length), t = task();
    const per = t.dt * ep.stride * 1000 / t.speed, hold = 2200;
    let el = (paused ? pausedAt : now - t0);
    if (!paused && el > len * per + hold) { t0 = now; el = 0; }
    const k = Math.max(0, Math.min(len - 1, Math.floor(el / per)));
    // Compact scenes sit side by side when there is room, the others stack.
    const Wd = svg.clientWidth, H = svg.clientHeight, side = t.side && Wd >= 440;
    const lw = side ? (Wd - 24) / 2 : Wd, lh = side ? H : H / 2;
    const lane = (i, rows, label, c) => {
      const r = rows[Math.min(k, rows.length - 1)];
      return `<g transform="translate(${side ? i * (lw + 24) : 0} ${side ? 0 : i * lh})"><text x="0" y="16" class="lab" style="font-weight:600">${esc(label)}</text>` +
        `<text x="${side ? 0 : lw}" y="${side ? 34 : 16}" text-anchor="${side ? "start" : "end"}">${esc(status(ep, k, i))}</text>` +
        t.scene(r, lw, lh, c) + `</g>`;
    };
    const divider = side ? `<line x1="${Wd / 2}" x2="${Wd / 2}" y1="0" y2="${H}" stroke="var(--rule)"/>` : `<line x1="0" x2="${Wd}" y1="${lh}" y2="${lh}" stroke="var(--rule)"/>`;
    svg.innerHTML = lane(0, ep.untrained, "Untrained (θ = 0)", "var(--muted)") + divider + lane(1, ep.trained, side ? `${A[ep.algorithm]}, median run` : `Trained by ${inline(A[ep.algorithm])}, median run`, col(ep.algorithm));
    if (!paused) raf = requestAnimationFrame(frame);
  };
  const select = i => {
    w = i; t0 = performance.now(); pausedAt = 1e9;
    for (const b of tabs.querySelectorAll("[data-w]")) b.setAttribute("aria-pressed", String(+b.dataset.w === w));
    cap.textContent = task().cap + ` The trained policy is the median run of ${inline(A[D.episodes[w].algorithm])}, the method with the highest IQM on this task: typical, not the best.`;
    renderRuns(w);
    cancelAnimationFrame(raf); frame(performance.now());
  };
  tabs.addEventListener("click", ev => {
    const b = ev.target.closest("button"); if (!b) return;
    if (b.id === "play") {
      paused = !paused; b.textContent = paused ? "Play" : "Pause";
      if (paused) pausedAt = performance.now() - t0; else { t0 = performance.now() - (pausedAt > 1e8 ? 0 : pausedAt); cancelAnimationFrame(raf); frame(performance.now()); }
    } else select(+b.dataset.w);
  });
  new ResizeObserver(() => frame(performance.now())).observe(svg);
  select(w);
}

// Generic line chart with bands, end labels and a crosshair tooltip.
const lineChart = (box, o) => {
  const s = box.querySelector("svg");
  const draw = () => {
    const Wd = s.clientWidth, H = s.clientHeight, narrow = Wd < 520;
    const m = {l: 40, r: o.labels && !narrow ? 170 : 12, t: 10, b: o.xLabel ? 44 : 26};
    const [x0, x1] = o.x, [y0, y1] = o.y;
    const X = v => m.l + (v - x0) / (x1 - x0) * (Wd - m.l - m.r), Y = v => m.t + (1 - (v - y0) / (y1 - y0)) * (H - m.t - m.b);
    let g = "";
    for (const v of o.yTicks) g += `<line x1="${m.l}" x2="${Wd - m.r}" y1="${Y(v)}" y2="${Y(v)}" stroke="${v === 0 ? "var(--axis)" : "var(--rule)"}"/><text x="${m.l - 8}" y="${Y(v) + 4}" text-anchor="end">${o.yFmt(v)}</text>`;
    const xt = narrow ? o.xTicks.filter((_, i) => i % 2 === 0) : o.xTicks;
    for (const v of xt) g += `<text x="${X(v)}" y="${H - m.b + 18}" text-anchor="middle">${o.xFmt(v)}</text>`;
    if (o.xLabel) g += `<text x="${(m.l + Wd - m.r) / 2}" y="${H - 6}" text-anchor="middle">${esc(o.xLabel)}</text>`;
    const clampY = v => Math.max(y0, Math.min(y1, v));
    for (const se of o.series) {
      const p = se.pts;
      if (o.bands) g += `<path d="${p.map((q, i) => (i ? "L" : "M") + X(q[0]).toFixed(1) + " " + Y(clampY(q[3])).toFixed(1)).join("")}${p.slice().reverse().map(q => "L" + X(q[0]).toFixed(1) + " " + Y(clampY(q[2])).toFixed(1)).join("")}Z" fill="${se.c}" opacity=".12"/>`;
      g += `<path d="${p.map((q, i) => (i ? "L" : "M") + X(q[0]).toFixed(1) + " " + Y(clampY(q[1])).toFixed(1)).join("")}" fill="none" stroke="${se.c}" stroke-width="2" stroke-linejoin="round" stroke-linecap="round"/>`;
    }
    if (o.labels && !narrow) {
      const ends = o.series.map(se => { const q = se.pts[se.pts.length - 1]; return {se, x: X(q[0]), y: Y(clampY(q[1])), ly: Y(clampY(q[1]))}; }).sort((a, b) => a.ly - b.ly);
      for (let i = 1; i < ends.length; i++) ends[i].ly = Math.max(ends[i].ly, ends[i - 1].ly + 17);
      const over = ends[ends.length - 1].ly - (H - m.b);
      if (over > 0) for (const e of ends) e.ly -= over;
      const lx = Wd - m.r + 22;
      for (const e of ends) g += `<circle cx="${e.x}" cy="${e.y}" r="4" fill="${e.se.c}" stroke="var(--bg)" stroke-width="2"/><path d="M${e.x + 6} ${e.y}L${lx - 12} ${e.y}L${lx - 4} ${e.ly}" stroke="var(--axis)" fill="none"/><text class="lab" x="${lx}" y="${e.ly + 4}">${esc(e.se.n)} ${o.yFmt(e.se.pts[e.se.pts.length - 1][1])}</text>`;
    }
    g += `<line id="xh" y1="${m.t}" y2="${H - m.b}" stroke="var(--axis)" visibility="hidden"/><rect x="${m.l}" y="0" width="${Math.max(0, Wd - m.l - m.r)}" height="${H}" fill="transparent"/>`;
    s.innerHTML = g;
    const xh = s.querySelector("#xh"), hit = s.querySelector("rect");
    hit.onpointermove = ev => {
      const bx = s.getBoundingClientRect(), xv = x0 + (ev.clientX - bx.left - m.l) / (Wd - m.l - m.r) * (x1 - x0);
      const rows = o.series.map(se => { let q = se.pts[0]; for (const r of se.pts) if (Math.abs(r[0] - xv) < Math.abs(q[0] - xv)) q = r; return {q, se}; });
      const xs = rows[0].q[0];
      xh.setAttribute("x1", X(xs)); xh.setAttribute("x2", X(xs)); xh.setAttribute("visibility", "visible");
      showTip(ev, o.tipTitle(xs), rows.map(({q, se}) => ({c: se.c, v: o.yFmt(q[1]), n: `${se.n}  [${o.yFmt(q[2])}, ${o.yFmt(q[3])}]`})));
    };
    hit.onpointerleave = () => { xh.setAttribute("visibility", "hidden"); hideTip(); };
  };
  new ResizeObserver(draw).observe(s);
};

// Learning curves.
{
  document.getElementById("legend").innerHTML = A.map((n, a) => `<li><span class="key" style="background:${col(a)}"></span>${esc(n)}</li>`).join("");
  const maxE = Math.max(...D.curves.map(c => c.episodes[c.episodes.length - 1]));
  const xt = []; for (let v = 0; v <= maxE; v += 200) xt.push(v);
  const common = {x: [0, maxE], xTicks: xt, xFmt: v => String(v), yFmt: f2, bands: true, tipTitle: x => `About ${x} training episodes`};
  lineChart(document.getElementById("curveAll"), {...common, y: [-0.1, 1.05], yTicks: [0, 0.25, 0.5, 0.75, 1], labels: true, xLabel: "Training episodes",
    series: D.curves.map((c, a) => ({n: A[a], c: col(a), pts: c.episodes.map((e, k) => [e, ...c.all[k]])}))});
  // Room above 1 when trained runs beat the reference search.
  const top = Math.min(1.3, Math.max(1.05, ...D.curves.flatMap(c => c.perWorld.flatMap(p => p.map(q => q[0] + 0.05)))));
  const multi = document.getElementById("multi");
  multi.innerHTML = W.map((n, i) => `<div><h3>${esc(n)}</h3><div class="fig small" id="m${i}"><svg role="img" aria-label="Learning curves on ${esc(n)}"></svg></div></div>`).join("");
  W.forEach((_, i) => lineChart(document.getElementById("m" + i), {...common, y: [-0.1, top], yTicks: [0, 0.5, 1], tipTitle: x => `${W[i]}, about ${x} episodes`,
    series: D.curves.map((c, a) => ({n: A[a], c: col(a), pts: c.episodes.map((e, k) => [e, ...c.perWorld[i][k]])}))}));
  const ks = [0, 1, 2, 5, 10, 20, 30, 40, D.config.updates].filter((k, i, v) => k <= D.config.updates && v.indexOf(k) === i);
  document.getElementById("curveTable").innerHTML = `<table class="data"><thead><tr><th>Update</th>${A.map(n => `<th>${esc(n)}</th>`).join("")}</tr></thead><tbody>${ks.map(k =>
    `<tr><td>${k}</td>${D.curves.map(c => `<td>${f2(c.all[k][0])} [${f2(c.all[k][1])}, ${f2(c.all[k][2])}]</td>`).join("")}</tr>`).join("")}</tbody></table>`;
}

// Interval grids.
const intervals = (el, cols, rows) => {
  const pos = (v, [a, b]) => ((Math.max(a, Math.min(b, v)) - a) / (b - a) * 100).toFixed(2);
  el.style.setProperty("--cols", cols.length);
  el.innerHTML = `<div class="row head"><span></span>${cols.map(c => `<span>${esc(c.t)}</span>`).join("")}</div>` + rows.map(r =>
    `<div class="row"><span style="display:flex;align-items:center;gap:8px"><span class="key" style="background:${r.c}"></span>${esc(r.n)}</span>${cols.map(c => {
      const [e, lo, hi] = c.get(r), dm = c.d;
      return `<div class="bar" tabindex="0" data-tip="${esc(`${r.n}, ${c.t}: ${f2(e)} [${f2(lo)}, ${f2(hi)}]`)}">${c.mid != null ? `<span class="mid" style="left:${pos(c.mid, dm)}%"></span>` : ""}<span class="ci" style="left:${pos(lo, dm)}%;width:${(pos(hi, dm) - pos(lo, dm)).toFixed(2)}%;background:${r.c}"></span><span class="pt" style="left:${pos(e, dm)}%;background:${r.c}"></span><span class="v" style="${+pos(e, dm) > 60 ? `right:${(100 - pos(lo, dm) + 3).toFixed(1)}%` : `left:${(+pos(hi, dm) + 3).toFixed(1)}%`}">${f2(e)}</span></div>`;
    }).join("")}</div>`).join("");
  const t = ev => { const b = ev.target.closest(".bar"); if (!b) return hideTip(); const r = b.getBoundingClientRect();
    showTip(ev.type === "focusin" ? {clientX: r.left, clientY: r.bottom} : ev, b.dataset.tip.split(":")[0], [{v: b.dataset.tip.split(": ")[1], n: ""}]); };
  if (el.dataset.tips) return; // listeners survive re-rendering
  el.dataset.tips = "1";
  el.addEventListener("pointermove", t); el.addEventListener("focusin", t);
  el.addEventListener("pointerleave", hideTip); el.addEventListener("focusout", hideTip);
};
{
  const algoRows = A.map((n, a) => ({n, c: col(a), a}));
  const hiMax = Math.min(1.3, Math.max(1.05, ...D.final.flatMap(f => f.perWorld.map(p => p[2]))));
  const perWorldCols = W.map((n, i) => ({t: n, d: [0, hiMax], mid: 1, get: r => D.final[r.a].perWorld[i]}));
  // Five columns do not fit a phone: there, one block per task.
  const perWorldEl = document.getElementById("perWorld"), narrow = matchMedia("(max-width: 600px)");
  const renderPerWorld = () => {
    if (!narrow.matches) { perWorldEl.className = "ivl"; intervals(perWorldEl, perWorldCols, algoRows); return; }
    perWorldEl.className = "";
    perWorldEl.innerHTML = perWorldCols.map((_, i) => `<div class="ivl one" id="pw${i}" style="margin-bottom:14px"></div>`).join("");
    perWorldCols.forEach((c, i) => intervals(document.getElementById("pw" + i), [c], algoRows));
  };
  narrow.addEventListener("change", renderPerWorld);
  renderPerWorld();
  intervals(document.getElementById("aggregates"), [["Median", "median"], ["IQM", "iqm"], ["Mean", "mean"], ["Optimality gap", "optimalityGap"]].map(([t, k]) =>
    ({t, d: [0, 1.05], get: r => D.final[r.a][k]})), algoRows);
  const best = D.best, pairs = D.improvement.filter(p => p.x === best);
  intervals(document.getElementById("improvement"), [{t: `P(${A[best]} beats …)`, d: [0, 1], mid: 0.5, get: r => r.p}],
    pairs.map(p => ({n: A[p.y], c: col(p.y), p: p.p})));
}

// Performance profiles.
{
  const tau = D.profiles.tau;
  lineChart(document.getElementById("profile"), {x: [tau[0], tau[tau.length - 1]], y: [0, 1.02], xTicks: [0, 0.25, 0.5, 0.75, 1], yTicks: [0, 0.25, 0.5, 0.75, 1],
    xFmt: f2, yFmt: f2, bands: true, xLabel: "Normalised score threshold τ", tipTitle: t => `Runs scoring above ${f2(t)}`,
    series: D.profiles.fraction.map((fr, a) => ({n: A[a], c: col(a), pts: fr.map((q, i) => [tau[i], ...q])}))});
}

// Tuning heatmaps.
{
  const el = document.getElementById("heat");
  el.innerHTML = D.tuning.algorithms.map((t, a) => {
    const lab = t.variants.map(v => v.split(", ")), rowsK = [...new Set(lab.map(l => l[0]))], colsK = [...new Set(lab.map(l => l[1]))];
    const rowName = rowsK[0].replace(/ [\d.]+$/, ""), colName = colsK[0].replace(/ [\d.]+$/, "");
    const cell = (r, c) => t.variants.findIndex(v => v === `${r}, ${c}`);
    return `<div><h3><span class="key" style="background:${col(a)};margin-right:8px;vertical-align:middle"></span>${esc(A[a])}</h3>
      <table aria-label="${esc(`Tuning scores of ${A[a]}`)}"><thead><tr><th>${esc(rowName)} ↓ ${esc(colName)} →</th>${colsK.map(c => `<th>${esc(c.replace(colName + " ", ""))}</th>`).join("")}</tr></thead><tbody>${rowsK.map(r =>
        `<tr><th>${esc(r.replace(rowName + " ", ""))}</th>${colsK.map(c => { const i = cell(r, c), v = t.scores[i], p = Math.round(Math.max(0, Math.min(1, v)) * 85);
          return `<td class="${i === t.chosen ? "pick" : ""}" style="background:color-mix(in oklab,var(--s0) ${p}%,var(--bg));color:${p > 64 ? "#fff" : "var(--ink)"}" title="${esc(`${A[a]}, ${t.variants[i]}: ${f2(v)}`)}">${f2(v)}</td>`; }).join("")}</tr>`).join("")}</tbody></table></div>`;
  }).join("");
}

document.getElementById("copy").addEventListener("click", async ev => {
  try { await navigator.clipboard.writeText(document.getElementById("code").textContent); ev.target.textContent = "Copied"; }
  catch { ev.target.textContent = "Select and copy"; }
  setTimeout(() => { ev.target.textContent = "Copy"; }, 1600);
});
}
