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
  :root{--bg:#080d12;--panel:#101a24;--line:#1e3140;--text:#e8f1f8;--muted:#8aa2b6;
        --green:#39ff88;--cyan:#4fd1ff;--amber:#ffc857;--red:#ff6b6b}
  *{box-sizing:border-box}
  body{margin:0;padding:1.4rem;background:var(--bg);color:var(--text);
       font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
  .wrap{max-width:1040px;margin:0 auto}
  header{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;
         gap:.8rem;margin-bottom:1.2rem}
  h1{font-size:1.35rem;margin:0;letter-spacing:.02em}
  .sub{color:var(--muted);font-size:.85rem;margin-top:.25rem}
  .badge{background:rgba(255,107,107,.14);border:1px solid rgba(255,107,107,.5);
         color:#ff9b9b;padding:.35rem .7rem;border-radius:999px;font-size:.72rem;
         font-weight:700;letter-spacing:.08em}
  .panel{background:var(--panel);border:1px solid var(--line);border-radius:12px;
         padding:1rem;margin-bottom:1rem}
  .panel-head{display:flex;justify-content:space-between;align-items:center;
              margin-bottom:.7rem;font-size:.82rem;color:var(--muted)}
  .panel-head b{color:var(--text);font-size:.92rem}
  canvas{display:block;width:100%;height:230px;border-radius:8px;background:#091118}
  .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(175px,1fr));gap:.85rem}
  .card{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:1rem}
  .label{font-size:.74rem;letter-spacing:.1em;text-transform:uppercase;color:var(--muted)}
  .val{font-family:ui-monospace,SFMono-Regular,Consolas,monospace;font-size:2.05rem;
       font-weight:700;margin:.35rem 0 .15rem;line-height:1.1}
  .unit{font-size:.85rem;font-weight:500;color:var(--muted);margin-left:.2rem}
  .note{font-size:.76rem;color:var(--muted)}
  .hr{color:var(--green)} .spo2{color:var(--cyan)} .rr{color:var(--amber)}
  .temp{color:#ff9ec7} .bp{color:#9fb8ff}
  .controls{display:flex;flex-wrap:wrap;align-items:center;gap:1rem;margin-top:.2rem}
  input[type=range]{flex:1;min-width:180px;accent-color:var(--green)}
  .status{font-size:.8rem;color:var(--muted)}
  .dot{display:inline-block;width:8px;height:8px;border-radius:50%;background:var(--green);
       margin-right:.4rem;box-shadow:0 0 8px var(--green)}
  .dot.off{background:var(--red);box-shadow:none}
  footer{margin-top:1.2rem;font-size:.76rem;color:#6e8598;line-height:1.5}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div>
      <h1>ESP32-S3 Vital Signs Monitor</h1>
      <div class="sub">Live ECG waveform &amp; vital parameters &middot; <span id="ip">connecting...</span></div>
    </div>
    <span class="badge">SIMULATED DEMO &middot; NOT FOR MEDICAL USE</span>
  </header>

  <div class="panel">
    <div class="panel-head">
      <b>ECG &middot; Lead II</b>
      <span>125 Hz &middot; 4 s window &middot; P-QRS-T synthetic waveform</span>
    </div>
    <canvas id="ecg" width="960" height="230"></canvas>
  </div>

  <div class="grid">
    <div class="card"><div class="label">Heart Rate</div>
      <div class="val hr"><span id="hr">--</span><span class="unit">bpm</span></div>
      <div class="note">Sinus rhythm (demo)</div></div>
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
    <div class="status"><span class="dot" id="dot"></span><span id="statusText">Waiting for data</span></div>
  </div>

  <footer>
    All ECG samples and vital signs are generated in the ESP32 firmware as a UI demo;
    no ECG sensor or patient is connected. Do not use for diagnosis or clinical decisions.
  </footer>
</div>
<script>
const WINDOW = 500, RATE = 125;
let samples = new Array(WINDOW).fill(0);
let lastSeq = 0, lastEcgMs = 0, lastVitalsMs = 0;
const canvas = document.getElementById('ecg');
const ctx = canvas.getContext('2d');

const $ = id => document.getElementById(id);
const set = (id, v) => { $(id).textContent = v; };

async function pollEcg(){
  try{
    const r = await fetch('/api/ecg?after=' + lastSeq, {cache:'no-store'});
    const j = await r.json();
    if(j.samples && j.samples.length){
      for(const s of j.samples){ samples.push(s); if(samples.length > WINDOW) samples.shift(); }
    }
    lastSeq = j.seq;
    lastEcgMs = Date.now();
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
    lastVitalsMs = Date.now();
  }catch(e){}
}

async function setHr(bpm){
  try{ await fetch('/api/hr?bpm=' + bpm, {cache:'no-store'}); }catch(e){}
  set('hrTarget', bpm);
}

function draw(){
  const w = canvas.width, h = canvas.height;
  ctx.fillStyle = '#091118';
  ctx.fillRect(0, 0, w, h);
  ctx.lineWidth = 1;
  for(let x = 0; x < w; x += 24){
    ctx.strokeStyle = (x % 120 === 0) ? 'rgba(57,255,136,.20)' : 'rgba(57,255,136,.06)';
    ctx.beginPath(); ctx.moveTo(x+.5,0); ctx.lineTo(x+.5,h); ctx.stroke();
  }
  for(let y = 0; y < h; y += 24){
    ctx.strokeStyle = (y % 120 === 0) ? 'rgba(57,255,136,.20)' : 'rgba(57,255,136,.06)';
    ctx.beginPath(); ctx.moveTo(0,y+.5); ctx.lineTo(w,y+.5); ctx.stroke();
  }
  ctx.beginPath();
  for(let i = 0; i < samples.length; i++){
    const x = i * w / (WINDOW - 1);
    const norm = Math.max(0, Math.min(1, (samples[i] + 350) / 1550));
    const y = h - norm * h;
    if(i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
  }
  ctx.strokeStyle = '#39ff88';
  ctx.lineWidth = 2.2;
  ctx.shadowColor = '#39ff88';
  ctx.shadowBlur = 8;
  ctx.stroke();
  ctx.shadowBlur = 0;
  requestAnimationFrame(draw);
}

set('ip', 'ESP32 @ ' + location.host);
setInterval(pollEcg, 80);
setInterval(pollVitals, 1000);
pollEcg(); pollVitals(); draw();
</script>
</body>
</html>
)html";
