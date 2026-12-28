#pragma once

// Dashboard HTML served from PROGMEM at "/".
static const char PAGE_HTML[] PROGMEM = R"html(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32-S3 Demo ECG &amp; Vitals</title>
<style>
  :root{--bg:#070b0f;--panel:#0e1720;--line:#1d2c3a;--text:#e7f2f8;--muted:#88a0b4;
        --green:#39ff88;--cyan:#4fd1ff;--amber:#ffc857;--red:#ff6b6b}
  *{box-sizing:border-box}
  body{margin:0;padding:1.2rem;background:var(--bg);color:var(--text);
       font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
  .wrap{max-width:1200px;margin:0 auto}
  header{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;
         gap:.8rem;margin-bottom:1rem}
  h1{font-size:1.3rem;margin:0;letter-spacing:.02em}
  .sub{color:var(--muted);font-size:.85rem;margin-top:.25rem}
  .badge{background:rgba(255,107,107,.14);border:1px solid rgba(255,107,107,.5);
         color:#ff9b9b;padding:.35rem .7rem;border-radius:999px;font-size:.72rem;
         font-weight:700;letter-spacing:.08em}
  .panel{background:var(--panel);border:1px solid var(--line);border-radius:12px;
         padding:.9rem;margin-bottom:.9rem}
  .panel-head{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;
              gap:.5rem;margin-bottom:.65rem;font-size:.8rem;color:var(--muted)}
  .panel-head b{color:var(--text);font-size:.92rem}
  .chip{background:#142330;border:1px solid #254054;border-radius:6px;
        padding:.2rem .5rem;font-size:.72rem;color:#9fc4dc}
  canvas{display:block;width:100%;height:280px;border-radius:8px;background:#060d0a}
  .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(175px,1fr));gap:.8rem}
  .card{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:.9rem}
  .label{font-size:.72rem;letter-spacing:.1em;text-transform:uppercase;color:var(--muted)}
  .val{font-family:ui-monospace,SFMono-Regular,Consolas,monospace;font-size:2rem;
       font-weight:700;margin:.3rem 0 .12rem;line-height:1.1}
  .unit{font-size:.82rem;font-weight:500;color:var(--muted);margin-left:.2rem}
  .note{font-size:.74rem;color:var(--muted)}
  .hr{color:var(--green)} .spo2{color:var(--cyan)} .rr{color:var(--amber)}
  .temp{color:#ff9ec7} .bp{color:#9fb8ff}
  .controls{display:flex;flex-wrap:wrap;align-items:center;gap:1rem;margin-top:.2rem}
  input[type=range]{flex:1;min-width:180px;accent-color:var(--green)}
  select{background:#142330;color:var(--text);border:1px solid #2a475c;border-radius:6px;
         padding:.3rem .5rem;font-size:.82rem}
  .toggle{display:inline-flex;align-items:center;gap:.4rem;font-size:.82rem;color:var(--muted);
          cursor:pointer;user-select:none}
  .status{font-size:.8rem;color:var(--muted)}
  .dot{display:inline-block;width:8px;height:8px;border-radius:50%;background:var(--green);
       margin-right:.4rem;box-shadow:0 0 8px var(--green)}
  .dot.off{background:var(--red);box-shadow:none}
  footer{margin-top:1rem;font-size:.74rem;color:#6a8296;line-height:1.5}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div>
      <h1>ESP32-S3 Vital Signs Monitor</h1>
      <div class="sub">Lead II &middot; 250 Hz &middot; 25 mm/s &middot; 10 mm/mV &middot; <span id="ip">connecting...</span></div>
    </div>
    <span class="badge">SIMULATED DEMO &middot; NOT FOR MEDICAL USE</span>
  </header>

  <div class="panel">
    <div class="panel-head">
      <b>ECG &middot; Lead II</b>
      <span>
        <span class="chip">Median-3</span>
        <span class="chip">HPF 0.4 Hz</span>
        <span class="chip">Notch 50 Hz</span>
        <span class="chip">LPF 38 Hz</span>
      </span>
      <label class="toggle"><input type="checkbox" id="rawToggle"> Show raw (unfiltered)</label>
    </div>
    <canvas id="ecg" width="1200" height="280"></canvas>
    <div class="panel-head" style="margin:.6rem 0 0">
      <span id="modeLabel">Filtered signal &middot; baseline wander, 50 Hz hum &amp; EMG suppressed</span>
      <span id="noiseStat">Noise rejected: -- uV RMS</span>
    </div>
  </div>

  <div class="grid">
    <div class="card"><div class="label">Heart Rate</div>
      <div class="val hr"><span id="hr">--</span><span class="unit">bpm</span></div>
      <div class="note">Sinus rhythm + HRV (demo)</div></div>
    <div class="card"><div class="label">SpO2</div>
      <div class="val spo2"><span id="spo2">--</span><span class="unit">%</span></div>
      <div class="note">Perfusion index 3.2</div></div>
    <div class="card"><div class="label">Respiration</div>
      <div class="val rr"><span id="rr">--</span><span class="unit">rpm</span></div>
      <div class="note">Regular (demo)</div></div>
    <div class="card"><div class="label">Temperature</div>
      <div class="val temp"><span id="temp">--</span><span class="unit">&deg;C</span></div>
      <div class="note">Skin probe (demo)</div></div>
    <div class="card"><div class="label">Blood Pressure</div>
      <div class="val bp"><span id="bpsys">--</span>/<span id="bpdia">--</span><span class="unit">mmHg</span></div>
      <div class="note">NIBP cuff (demo)</div></div>
  </div>

  <div class="panel controls">
    <div class="label" style="white-space:nowrap">Demo HR target: <b id="hrTarget" style="color:var(--green)">74</b> bpm</div>
    <input type="range" id="slider" min="45" max="160" value="74" onchange="setHr(this.value)" oninput="document.getElementById('hrTarget').textContent=this.value">
    <label class="toggle" style="white-space:nowrap">Injected noise:
      <select id="noiseSel" onchange="setNoise(this.value)">
        <option value="0">None (clean)</option>
        <option value="1" selected>Low (realistic)</option>
        <option value="2">High</option>
        <option value="3">Extreme</option>
      </select>
    </label>
    <div class="status"><span class="dot" id="dot"></span><span id="statusText">Waiting for data</span></div>
  </div>

  <footer>
    Synthetic P-QRS-T waveform with respiratory variation, baseline wander, 50 Hz mains hum,
    muscle noise and impulse artifacts, passed through a real-time IIR filter chain on the ESP32-S3.
    No ECG sensor or patient is connected. Not for diagnosis or clinical decisions.
  </footer>
</div>
<script>
const WINDOW = 1000, RATE = 250;   // 4.0 s window at 250 Hz (= 25 mm/s on 100 mm grid)
let filt = new Array(WINDOW).fill(0);
let raw  = new Array(WINDOW).fill(0);
let lastSeq = 0;
const canvas = document.getElementById('ecg');
const ctx = canvas.getContext('2d');
const $ = id => document.getElementById(id);
const set = (id, v) => { $(id).textContent = v; };

async function pollEcg(){
  try{
    const r = await fetch('/api/ecg?after=' + lastSeq, {cache:'no-store'});
    const j = await r.json();
    if(j.samples && j.samples.length){
      for(let i = 0; i < j.samples.length; i++){
        filt.push(j.samples[i]); if(filt.length > WINDOW) filt.shift();
        if(j.raw && j.raw[i] !== undefined){ raw.push(j.raw[i]); if(raw.length > WINDOW) raw.shift(); }
      }
      // Noise rejected = RMS difference between unfiltered input and filtered output
      let sum = 0, n = Math.min(filt.length, 250);
      const off = filt.length - n;
      for(let i = 0; i < n; i++){
        const d = (raw[off + i] || 0) - filt[off + i];
        sum += d * d;
      }
      set('noiseStat', 'Noise rejected: ' + Math.round(Math.sqrt(sum / Math.max(n,1))) + ' uV RMS');
    }
    lastSeq = j.seq;
    $('dot').classList.remove('off');
    set('statusText', 'Streaming ' + RATE + ' Hz');
  }catch(e){
    $('dot').classList.add('off');
    set('statusText', 'Reconnecting...');
  }
}

async function pollVitals(){
  try{
    const r = await fetch('/api/vitals', {cache:'no-store'});
    const j = await r.json();
    set('hr', j.hr.toFixed(0));
    set('spo2', j.spo2.toFixed(0));
    set('rr', j.rr.toFixed(0));
    set('temp', j.temp.toFixed(1));
    set('bpsys', j.bp_sys.toFixed(0));
    set('bpdia', j.bp_dia.toFixed(0));
    if(document.activeElement !== $('slider')){
      $('slider').value = j.hr_target;
      set('hrTarget', j.hr_target);
    }
    if($('noiseSel').value != j.noise_level) $('noiseSel').value = j.noise_level;
  }catch(e){}
}

async function setHr(bpm){
  try{ await fetch('/api/hr?bpm=' + bpm, {cache:'no-store'}); }catch(e){}
  set('hrTarget', bpm);
}

async function setNoise(lvl){
  try{ await fetch('/api/noise?level=' + lvl, {cache:'no-store'}); }catch(e){}
}

function draw(){
  const w = canvas.width, h = canvas.height;
  const mm = w / 100;            // 100 mm across = 4.0 s at 25 mm/s
  const pxPerMv = mm * 10;       // 10 mm/mV (standard ECG gain)
  const base = h * 0.72;

  ctx.fillStyle = '#060d0a';
  ctx.fillRect(0, 0, w, h);

  // ECG paper grid: 1 mm small squares, 5 mm major squares
  for(let x = 0, i = 0; x < w; x += mm, i++){
    ctx.strokeStyle = (i % 5 === 0) ? 'rgba(57,255,136,.20)' : 'rgba(57,255,136,.055)';
    ctx.lineWidth = (i % 5 === 0) ? 1 : 0.6;
    ctx.beginPath(); ctx.moveTo(x + .5, 0); ctx.lineTo(x + .5, h); ctx.stroke();
  }
  for(let y = 0, i = 0; y < h; y += mm, i++){
    ctx.strokeStyle = (i % 5 === 0) ? 'rgba(57,255,136,.20)' : 'rgba(57,255,136,.055)';
    ctx.lineWidth = (i % 5 === 0) ? 1 : 0.6;
    ctx.beginPath(); ctx.moveTo(0, y + .5); ctx.lineTo(w, y + .5); ctx.stroke();
  }

  const showRaw = $('rawToggle').checked;
  const data = showRaw ? raw : filt;
  const color = showRaw ? '#ffb454' : '#39ff88';

  ctx.beginPath();
  for(let i = 0; i < data.length; i++){
    const x = w - (data.length - 1 - i) * w / (WINDOW - 1);
    let y = base - (data[i] / 1000) * pxPerMv;
    if(y < 2) y = 2; else if(y > h - 2) y = h - 2;
    if(i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
  }
  ctx.strokeStyle = color;
  ctx.lineWidth = 2.1;
  ctx.lineJoin = 'round';
  ctx.shadowColor = color;
  ctx.shadowBlur = 7;
  ctx.stroke();
  ctx.shadowBlur = 0;

  // 1 mV calibration pulse at bottom-left (10 mm tall, 200 ms wide)
  const calX = 16, calY = h - 16, calW = mm * 8, calH = mm * 10;
  ctx.beginPath();
  ctx.moveTo(calX, calY);
  ctx.lineTo(calX + calW * 0.15, calY);
  ctx.lineTo(calX + calW * 0.15, calY - calH);
  ctx.lineTo(calX + calW * 0.85, calY - calH);
  ctx.lineTo(calX + calW * 0.85, calY);
  ctx.lineTo(calX + calW, calY);
  ctx.strokeStyle = 'rgba(180,220,210,.65)';
  ctx.lineWidth = 1.4;
  ctx.stroke();

  requestAnimationFrame(draw);
}

$('rawToggle').addEventListener('change', e => {
  set('modeLabel', e.target.checked
    ? 'RAW unfiltered signal - baseline wander, 50 Hz hum & EMG visible'
    : 'Filtered signal - baseline wander, 50 Hz hum & EMG suppressed');
});

set('ip', 'ESP32 @ ' + location.host);
setInterval(pollEcg, 80);
setInterval(pollVitals, 1000);
pollEcg(); pollVitals(); draw();
</script>
</body>
</html>
)html";
