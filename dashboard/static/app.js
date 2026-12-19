// NSU LabMate dashboard: asks the Flask app for the locker state every second
// and redraws the status, the blueprint, the front panel, the charts and the lists.
const $ = (id) => document.getElementById(id);
let last = null;              // last state from the server
let lastState = "";           // last status word, to play the glitch only on change
let lastEventId = null;       // newest event already seen (for sound + highlight)
const hover = {};             // chart id -> mouse x, so the tooltip survives redraws

// ---------------------------------------------------------------- small helpers
function esc(text) {
  const d = document.createElement("div");
  d.textContent = text == null ? "" : String(text);
  return d.innerHTML;
}
function setClass(el, base, extra) { el.className = base + (extra ? " " + extra : ""); }
function fmtTemp(v) { return v == null ? "--" : Number(v).toFixed(1); }
function fmtDuration(min) {
  min = Math.max(0, Math.round(min));
  if (min < 1) return "under a minute";
  if (min < 60) return min + " min";
  return Math.floor(min / 60) + " h " + (min % 60) + " min";
}
function store(key, value) {
  try { if (value === undefined) return localStorage.getItem(key); localStorage.setItem(key, value); } catch (e) { return null; }
}
function session(key, value) {
  try { if (value === undefined) return sessionStorage.getItem(key) || ""; sessionStorage.setItem(key, value); } catch (e) { return ""; }
}

// ---------------------------------------------------------------- sound (off by default)
let audio = null;
let soundOn = store("labmate-sound") === "on";
function beep(kind) {
  if (!soundOn) return;
  try {
    audio = audio || new (window.AudioContext || window.webkitAudioContext)();
    const notes = kind === "bad" ? [220, 165] : kind === "good" ? [660, 990] : [520];
    notes.forEach((f, i) => {
      const o = audio.createOscillator(), g = audio.createGain();
      o.type = "square"; o.frequency.value = f;
      g.gain.setValueAtTime(0.05, audio.currentTime + i * 0.12);
      g.gain.exponentialRampToValueAtTime(0.0001, audio.currentTime + i * 0.12 + 0.11);
      o.connect(g).connect(audio.destination);
      o.start(audio.currentTime + i * 0.12); o.stop(audio.currentTime + i * 0.12 + 0.12);
    });
  } catch (e) { /* no audio on this browser */ }
}
function paintSoundBtn() {
  const b = $("sfxBtn");
  b.textContent = soundOn ? "Sound on" : "Sound off";
  b.setAttribute("aria-pressed", soundOn ? "true" : "false");
}

// ---------------------------------------------------------------- status column
function renderStatus(s) {
  const a = $("answer"), sub = $("answerSub");
  let word, cls;
  if (!s.online && s.present == null) {
    word = "Linking"; cls = "";
    sub.textContent = s.serial_error ? "Cannot read " + s.port + ". " + s.serial_error : "No message from the locker yet.";
  } else if (s.borrower) {
    word = "Deployed"; cls = "warn";
    sub.innerHTML = "With <b>" + esc(s.borrower.name) + "</b> for " + esc(fmtDuration(s.borrower.minutes_out)) +
      (s.borrower.overdue ? '<span class="badge">OVERDUE</span>' : "");
  } else if (s.present) {
    word = "Secured"; cls = "good";
    sub.textContent = "The kit is in the locker. Tap a registered card to borrow it.";
  } else {
    word = "Missing"; cls = "bad";
    sub.textContent = "The slot is empty and no loan is recorded. Check the locker.";
  }
  a.textContent = word;
  setClass(a, "state", cls);
  if (word !== lastState) {
    a.classList.add("glitch");
    setTimeout(() => a.classList.remove("glitch"), 600);
    lastState = word;
    document.title = word + " · " + (s.kit || "KIT") + " · LabMate";
  }

  // loan timer: drains from the loan limit to zero, then turns into an overdue stripe
  const meter = $("loanMeter");
  if (s.borrower) {
    meter.hidden = false;
    const b = s.borrower;
    meter.classList.toggle("over", b.overdue);
    $("loanLabel").textContent = b.overdue ? "Overdue by" : "Time left before overdue";
    $("loanValue").textContent = fmtDuration(b.overdue ? -b.minutes_left : b.minutes_left);
    $("loanFill").style.width = Math.max(0, Math.min(100, (b.minutes_left / Math.max(1, b.limit_minutes)) * 100)) + "%";
  } else {
    meter.hidden = true;
  }

  // access window after a card tap: one segment per second
  const box = $("pending");
  if (!s.pending) { box.hidden = true; return; }
  box.hidden = false;
  const p = s.pending, win = p.window || 15;
  $("pendingText").textContent = p.name + (p.type === "pickup" ? " may take the kit" : " may put the kit back");
  $("pendingSecs").textContent = p.seconds_left + " s";
  const segs = $("pendingSegs");
  if (segs.children.length !== win) segs.innerHTML = "<i></i>".repeat(win);
  [...segs.children].forEach((el, i) => el.classList.toggle("on", i < p.seconds_left));
}

// ---------------------------------------------------------------- blueprint + front panel
function renderLocker(s) {
  document.body.classList.toggle("live", !!s.online);
  $("door").classList.toggle("open", s.door === "OPEN");
  const unlocked = s.locked === false;
  $("boltArm").classList.toggle("unlocked", unlocked);
  $("lblBolt").textContent = unlocked ? "BOLT OPEN" : "BOLT LOCKED";

  $("kit").style.opacity = s.present ? 1 : 0;
  $("slotEmpty").style.opacity = s.present === false ? 1 : 0;
  $("irBeam").setAttribute("y2", s.present ? 92 : 178);
  $("lblIr").textContent = s.present == null ? "IR · WAITING" : (s.present ? "IR · KIT SEEN" : "IR · BEAM CLEAR");

  const cm = s.door_cm == null || s.door_cm < 0 ? "" : " " + s.door_cm + "CM";
  $("lblDoor").textContent = (s.door === "CLOSED" ? "DOOR CLOSED" : s.door === "OPEN" ? "DOOR OPEN" : "DOOR ?") + cm;
  $("lblClimate").textContent = s.temp_c == null ? "DHT11 · NO DATA" : `${fmtTemp(s.temp_c)} °C · ${s.humidity_pct} %`;
  $("drops").style.opacity = s.leak ? 1 : 0;
  $("lblWater").textContent = s.leak ? "WATER!" : "FLOOR DRY";

  // the same three lines the real OLED shows
  $("oled1").textContent = s.leak ? "WATER LEAK!" : (s.present ? "KIT PRESENT" : "SLOT EMPTY");
  $("oled2").textContent = s.temp_c == null ? "--.-C --%" : `${fmtTemp(s.temp_c)}C ${s.humidity_pct}%`;
  const word = s.door === "CLOSED" ? "CLOSED" : s.door === "OPEN" ? "OPEN  " : "?     ";
  $("oled3").textContent = word + (s.door_cm != null && s.door_cm >= 0 ? String(s.door_cm).padStart(3) + "cm" : "  ---");
  document.querySelector(".glass").classList.toggle("alarm", !!s.leak);

  $("reader").classList.toggle("armed", !!s.pending);
  const lamp = $("boltLamp");
  lamp.classList.toggle("open", unlocked);
  lamp.querySelector("span").textContent = unlocked ? "Bolt open" : "Bolt locked";
  const spk = $("speaker");
  spk.classList.toggle("loud", !!s.leak);
  spk.querySelector("span").textContent = s.leak ? "Buzzer alarm" : "Buzzer quiet";
}

// ---------------------------------------------------------------- environment tiles
function renderEnv(s) {
  $("tempNow").textContent = s.temp_c == null ? "--" : fmtTemp(s.temp_c) + "°C";
  setClass($("tempNow"), "read mono", s.temp_c == null ? "bad" : "");
  const humHigh = s.humidity_pct != null && s.humidity_pct > s.humidity_limit;
  $("humNow").textContent = s.humidity_pct == null ? "--" : s.humidity_pct + "%";
  setClass($("humNow"), "read mono", humHigh || s.humidity_pct == null ? "bad" : "");

  $("waterNow").textContent = s.water == null ? "--" : (s.leak ? "WATER" : "DRY");
  setClass($("waterNow"), "read mono", s.leak ? "bad" : (s.water == null ? "" : "good"));
  $("floorTile").classList.toggle("alarm", !!s.leak);
  if (s.water != null) {
    $("waterFill").style.width = Math.min(100, (s.water / 4095) * 100) + "%";
    $("waterNote").textContent = `Probe reads ${s.water}. Dry is near 4095; below 3500 (yellow mark) counts as water.`;
  }

  $("doorNow").textContent = s.door == null ? "--" : (s.door === "CLOSED" ? "CLOSED" : s.door === "OPEN" ? "OPEN" : "?");
  setClass($("doorNow"), "read mono", s.door === "OPEN" ? "warn" : (s.door === "CLOSED" ? "good" : ""));
  if (s.door_cm != null) {
    $("doorFill").style.width = s.door_cm < 0 ? "100%" : Math.min(100, (s.door_cm / 40) * 100) + "%";
    $("doorNote").textContent = s.door_cm < 0
      ? "No echo from the ultrasonic sensor: nothing in front of it."
      : `Ultrasonic sensor reads ${s.door_cm} cm to the door. Bolt is ${s.locked === false ? "open" : "locked"}.`;
  }

  drawChart("chartTemp", s.history, "temp", "°C", null, 1);
  drawChart("chartHum", s.history, "hum", "%", s.humidity_limit, 0);
}

function drawChart(id, history, key, unit, limit, decimals) {
  const box = $(id);
  const pts = (history || []).filter((p) => p[key] != null);
  const W = box.clientWidth || 300, H = box.clientHeight || 130;
  const L = 34, R = 6, T = 10, B = 20;
  if (pts.length < 2) {
    box.innerHTML = `<svg viewBox="0 0 ${W} ${H}"><text class="empty" x="${L}" y="${H / 2}">Collecting readings for the graph</text></svg>`;
    return;
  }
  let lo = Math.min(...pts.map((p) => p[key])), hi = Math.max(...pts.map((p) => p[key]));
  if (limit != null) hi = Math.max(hi, limit);
  if (hi - lo < 2) { lo -= 1; hi += 1; }
  const padV = (hi - lo) * 0.12; lo -= padV; hi += padV;
  const t0 = pts[0].t, t1 = pts[pts.length - 1].t;
  const x = (t) => L + ((t - t0) / Math.max(1, t1 - t0)) * (W - L - R);
  const y = (v) => T + (1 - (v - lo) / (hi - lo)) * (H - T - B);
  const gid = "fade-" + id;

  let svg = `<svg viewBox="0 0 ${W} ${H}" role="img" aria-label="${key === "temp" ? "Temperature" : "Humidity"} over the last minutes">` +
    `<defs><linearGradient id="${gid}" x1="0" x2="0" y1="0" y2="1"><stop offset="0" stop-color="#26f0ff" stop-opacity=".28"/><stop offset="1" stop-color="#26f0ff" stop-opacity="0"/></linearGradient></defs>`;
  [lo + padV, (lo + hi) / 2, hi - padV].forEach((v) => {
    svg += `<line class="gridl" x1="${L}" x2="${W - R}" y1="${y(v)}" y2="${y(v)}"/>` +
           `<text class="axis" x="${L - 6}" y="${y(v) + 4}" text-anchor="end">${v.toFixed(decimals)}</text>`;
  });
  const mins = Math.round((t1 - t0) / 60000);
  svg += `<text class="axis" x="${L}" y="${H - 4}">${mins < 1 ? "<1 min ago" : mins + " min ago"}</text>` +
         `<text class="axis" x="${W - R}" y="${H - 4}" text-anchor="end">now</text>`;
  if (limit != null) {
    svg += `<line class="limit" x1="${L}" x2="${W - R}" y1="${y(limit)}" y2="${y(limit)}"/>` +
           `<text class="limit-label" x="${W - R}" y="${y(limit) - 5}" text-anchor="end">alert above ${limit}${unit}</text>`;
  }
  const line = pts.map((p, i) => (i ? "L" : "M") + x(p.t).toFixed(1) + " " + y(p[key]).toFixed(1)).join(" ");
  svg += `<path d="${line} L${x(t1).toFixed(1)} ${H - B} L${L} ${H - B}Z" fill="url(#${gid})"/>`;
  svg += `<path class="series" d="${line}"/>`;

  let tip = "";
  if (hover[id] != null) {
    const mx = hover[id];
    let best = pts[0];
    pts.forEach((p) => { if (Math.abs(x(p.t) - mx) < Math.abs(x(best.t) - mx)) best = p; });
    const bx = x(best.t), by = y(best[key]);
    svg += `<line class="cross" x1="${bx}" x2="${bx}" y1="${T}" y2="${H - B}"/><circle class="dot" cx="${bx}" cy="${by}" r="4.5"/>`;
    const time = new Date(best.t).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", second: "2-digit" });
    tip = `<div class="tip" style="left:${(bx / W) * 100}%;top:${by}px">${Number(best[key]).toFixed(decimals)}${unit} · ${time}</div>`;
  }
  svg += `<rect x="${L}" y="0" width="${W - L - R}" height="${H}" fill="transparent" data-hit="1"/></svg>`;
  box.innerHTML = svg + tip;

  const hit = box.querySelector("[data-hit]");
  const redraw = () => { if (last) drawChart(id, last.history, key, unit, key === "hum" ? last.humidity_limit : null, decimals); };
  hit.addEventListener("mousemove", (e) => {
    const r = box.getBoundingClientRect();
    hover[id] = (e.clientX - r.left) * (W / r.width);
    redraw();
  });
  hit.addEventListener("mouseleave", () => { hover[id] = null; redraw(); });
}

// ---------------------------------------------------------------- lists
const KIND = {
  PICKUP_CONFIRMED: ["good", "▲", "Kit taken"],
  RETURN_CONFIRMED: ["good", "▼", "Kit returned"],
  ALLOW_PICKUP: ["info", "◆", "Door opened"],
  ALLOW_RETURN: ["info", "◆", "Door opened"],
  DENY: ["bad", "✕", "Refused"],
  NO_PICKUP: ["warn", "!", "Nothing taken"],
  NO_RETURN: ["warn", "!", "Nothing returned"],
  CHECK_SLOT: ["warn", "!", "Check the slot"],
  REGISTER: ["info", "+", "Cards"],
};

function tier(xp) {
  if (xp >= 1000) return ["elite", "ELITE"];
  if (xp >= 300) return ["runner", "RUNNER"];
  return ["rookie", "ROOKIE"];
}

function renderLists(s) {
  $("loans").innerHTML = s.loans.map((l) => {
    let ret;
    if (l.returned_at) ret = `<span class="mono">${esc(l.returned_at.slice(5, 16))}</span>`;
    else if (s.borrower && s.borrower.id === l.id && s.borrower.overdue) ret = '<span class="late">OVERDUE</span>';
    else ret = '<span class="out">STILL OUT</span>';
    return `<tr><td>${esc(l.name)}</td><td class="uid">${esc(l.uid)}</td><td class="t">${esc(l.taken_at.slice(5, 16))}</td><td>${ret}</td></tr>`;
  }).join("") || '<tr class="empty-row"><td colspan="4">No loans yet. The first one appears when a registered student takes the kit.</td></tr>';

  const newest = s.events.length ? s.events[0].id : null;
  const fresh = lastEventId !== null && newest !== lastEventId;
  $("events").innerHTML = s.events.map((e, i) => {
    const [cls, sym, label] = KIND[e.kind] || ["info", "·", e.kind];
    const isNew = fresh && lastEventId !== null && e.id > lastEventId;
    return `<li class="${cls}${isNew ? " fresh" : ""}"><time>${esc(e.ts.slice(11, 19))}</time><span class="sym" aria-hidden="true">${sym}</span>` +
           `<span><span class="kind">${esc(label)}</span><span class="msg">${esc(e.detail)}</span></span></li>`;
  }).join("") || '<li class="none">Nothing has happened yet. Tap a card on the locker to start.</li>';
  if (fresh) beep((KIND[s.events[0].kind] || ["info"])[0]);
  lastEventId = newest;

  const top = Math.max(100, ...s.students.map((st) => st.xp || 0));
  $("students").innerHTML = s.students.map((st, i) => {
    const [tc, tn] = tier(st.xp || 0);
    const onTime = st.on_time + st.late ? Math.round((st.on_time / (st.on_time + st.late)) * 100) + "% on time" : "no returns yet";
    return `<li class="op"><span class="rank">${String(i + 1).padStart(2, "0")}</span>` +
      `<div><span class="who">${esc(st.name)}</span><span class="tier ${tc}">${tn}</span>${st.holding ? '<span class="holding">HAS THE KIT</span>' : ""}` +
      `<p class="meta">${esc(st.uid)}${st.student_id ? " · ID " + esc(st.student_id) : ""} · ${st.xp} XP · ${st.loans} loans · ${onTime}</p>` +
      `<div class="xp"><i style="width:${Math.round(((st.xp || 0) / top) * 100)}%"></i></div></div>` +
      `<button type="button" class="btn small danger" data-remove="${esc(st.uid)}" aria-label="Remove ${esc(st.name)}">Remove</button></li>`;
  }).join("") || '<li class="op-empty">No cards registered yet.</li>';

  const hint = $("unknownHint");
  if (s.last_unknown_uid) {
    hint.classList.add("hot");
    hint.innerHTML = `Unregistered card just tapped: <span class="uid-chip">${esc(s.last_unknown_uid)}</span>` +
      `<button type="button" class="btn small" data-use="${esc(s.last_unknown_uid)}">Use this UID</button>`;
  } else {
    hint.classList.remove("hot");
    hint.textContent = "Tap a new card on the locker and its UID shows up here.";
  }
}

// ---------------------------------------------------------------- page
function render(s) {
  last = s;
  const conn = $("conn");
  setClass(conn, "link", s.online ? "online" : "offline");
  $("connText").textContent = s.online
    ? `Locker online · ${s.last_msg}`
    : (s.serial_error ? `Locker offline: ${s.serial_error}` : `Locker offline${s.last_msg ? " · last " + s.last_msg : ""}`);

  const alerts = s.alerts.map((a) => `<div class="alert bad">${esc(a)}</div>`);
  if (s.notice) alerts.push(`<div class="alert warn">${esc(s.notice)}</div>`);
  $("alerts").innerHTML = alerts.join("");

  renderStatus(s);
  $("lastEvent").textContent = s.last_event || "Nothing yet";
  $("lastEventTime").textContent = s.last_event_time ? s.last_event_time.slice(11) : "";
  $("statToday").textContent = s.stats.loans_today;
  $("statTotal").textContent = s.stats.loans_total;
  $("statCards").textContent = s.stats.cards;

  renderLocker(s);
  renderEnv(s);
  renderLists(s);

  if (document.activeElement !== $("setHum")) $("setHum").value = s.humidity_limit;
  if (document.activeElement !== $("setHours")) $("setHours").value = s.loan_hours;
  $("pinBox").hidden = !s.pin_required;
  $("portInfo").textContent = s.demo ? "Demo mode · labmate_demo.db" : `Serial port ${s.port} · 115200 baud`;
}

async function refresh() {
  try {
    const res = await fetch("/api/state", { cache: "no-store" });
    render(await res.json());
  } catch (err) {
    setClass($("conn"), "link", "offline");
    $("connText").textContent = "Dashboard server stopped. Run python app.py again.";
  }
}

async function post(url, body, method = "POST") {
  const headers = { "Content-Type": "application/json" };
  const pin = $("pinInput").value || session("labmate-pin");
  if (pin) headers["X-Admin-Pin"] = pin;
  const res = await fetch(url, { method, headers, body: body ? JSON.stringify(body) : undefined });
  const data = await res.json().catch(() => ({ ok: false, error: "No answer from the dashboard" }));
  if (data.ok && pin) session("labmate-pin", pin);
  if (data.pin) { $("pinBox").hidden = false; $("pinInput").focus(); }
  return data;
}

function showMsg(el, r, okText) {
  el.textContent = r.ok ? okText : r.error;
  el.classList.toggle("err", !r.ok);
}

document.addEventListener("click", async (e) => {
  const t = e.target.closest("button");
  if (!t) return;
  if (t.dataset.use) { $("regUid").value = t.dataset.use; $("regName").focus(); }
  if (t.dataset.remove) {
    if (!confirm("Remove card " + t.dataset.remove + "? Its loan history stays.")) return;
    const r = await post("/api/students/" + t.dataset.remove, null, "DELETE");
    if (!r.ok) showMsg($("regMsg"), r, "");
    refresh();
  }
  if (t.dataset.demo) {
    const body = t.dataset.demo === "tap" ? { uid: $("demoUid").value } : {};
    await post("/api/demo/" + t.dataset.demo, body);
    refresh();
  }
  if (t.id === "sfxBtn") {
    soundOn = !soundOn; store("labmate-sound", soundOn ? "on" : "off"); paintSoundBtn();
    if (soundOn) beep("good");
  }
});

$("regForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const r = await post("/api/students", { uid: $("regUid").value, name: $("regName").value, student_id: $("regSid").value });
  showMsg($("regMsg"), r, "Card registered");
  if (r.ok) { $("regUid").value = ""; $("regName").value = ""; $("regSid").value = ""; }
  refresh();
});

$("setForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const r = await post("/api/settings", { humidity_limit: $("setHum").value, loan_hours: $("setHours").value });
  showMsg($("setMsg"), r, "Settings saved");
  refresh();
});

$("pinInput").value = session("labmate-pin");
paintSoundBtn();
window.addEventListener("resize", () => { if (last) renderEnv(last); });
refresh();
setInterval(refresh, 1000);
