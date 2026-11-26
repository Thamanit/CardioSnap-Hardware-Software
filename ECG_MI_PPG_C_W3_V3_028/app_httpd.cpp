// ======================================================
// File: app_httpd.cpp
// ======================================================
#include "app_httpd.h"
#include <Arduino.h>
#include <stdio.h>

// ⚡ ย้ายมาประกาศเป็นตัวแปรภายนอกในฝั่ง C++ เพื่อป้องกันระบบ Raw String บั๊ก
static uint32_t customTS = 0;

static const char MAIN_page[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>CardioCAP Monitor</title>

<style>
*{box-sizing:border-box}
body{
  font-family:Arial,Helvetica,sans-serif;
  margin:0;
  background:#f7f9fc;
  color:#1f2937;
}
header{
  text-align:center;
  padding:14px 10px;
  font-size:24px;
  color:#b82026;
  font-weight:700;
  background:#ffffff;
  box-shadow:0 2px 8px rgba(0,0,0,.06);
  position:sticky;
  top:0;
  z-index:10;
}
.sub{
  text-align:center;
  font-size:14px;
  color:#374151;
  margin-top:6px;
  margin-bottom:9px;
  font-weight:600;
}
.wrap{
  max-width:1100px;
  margin:0 auto;
  padding:10px;
}
.card{
  margin:12px 0;
  padding:12px;
  border-radius:14px;
  background:#ffffff;
  box-shadow:0 2px 10px rgba(0,0,0,.08);
}
.card h3{
  margin:0 0 8px 0;
  font-size:18px;
}
canvas{
  width:100%;
  background:#fff;
  border-radius:10px;
}
.metrics{
  display:grid;
  grid-template-columns:repeat(auto-fit,minmax(140px,1fr));
  gap:10px;
}
.metric{
  text-align:center;
  padding:10px;
  border-radius:12px;
  background:#ffffff;
  box-shadow:0 2px 10px rgba(0,0,0,.08);
}
.metric h1{
  margin:0;
  font-size:30px;
}
.metric span{
  color:#6b7280;
  font-size:14px;
}
.status{
  text-align:center;
  font-weight:bold;
  padding:10px;
  border-radius:12px;
  background:#ffffff;
  box-shadow:0 2px 10px rgba(0,0,0,.08);
  margin-top:12px;
}
.ok{color:#0f9d58}
.warn{color:#d97706}
.err{color:#c62828}
.footer{
  text-align:center;
  color:#6b7280;
  font-size:12px;
  padding:10px;
}
.btn-group{
  text-align:center;
  margin:12px 0;
}
button{
  margin:6px;
  padding:12px 20px;
  font-size:15px;
  font-weight:bold;
  border:none;
  border-radius:8px;
  background:#ba2026;
  color:#fff;
  cursor:pointer;
  transition:0.2s;
}
button:hover{
  opacity:0.9;
}
button:disabled{
  background:#aaa;
  cursor:not-allowed;
}
</style>
</head>

<body>

<header>CardioSnap – Cardiac Monitoring</header>
<div class="sub">โปรดนั่งพักในท่าสงบอย่างน้อย 3 นาที พร้อมติดตั้งอุปกรณ์ให้ถูกต้องก่อนเริ่มการเก็บข้อมูล</div>

<div class="wrap">

  <div class="card">
    <h3>ECG 25mm/sec 10 mm/mv(250Hz)</h3>
    <canvas id="ecg"></canvas>
  </div>

  <div class="card">
    <h3>PCG / Stethoscope (500Hz)</h3>
    <canvas id="pcg"></canvas>
  </div>

  <div class="metrics">
    <div class="metric">
      <h1 id="bpm">--</h1>
      <span>PPG HR</span>
    </div>
    <div class="metric">
      <h1 id="spo2">--</h1>
      <span>SpO2 %</span>
    </div>
    <div class="metric">
      <h1 id="temp">--</h1>
      <span>Temp C</span>
    </div>
    <div class="metric">
      <h1 id="ir">--</h1>
      <span>ECG HR</span>
    </div>
  </div>

  <div class="status" id="status">Connecting...</div>

  <div class="btn-group">
    <button id="btnRec" onclick="toggleRecord()">Start 30s Recording</button>
  </div>

  <div class="footer">โปรดรอการเก็บข้อมูลประมาณ <b>30 วินาที</b> / ข้อมูลจะถูกบันทึกลงในอุปกรณ์ที่เชื่อมต่อโดยอัตโนมัติ</div>
</div>

<script>
const PCG_SAMPLE_RATE_HZ = 500;
const RECORD_SAMPLE_INTERVAL_MS = 40;
const RECORD_SAMPLE_COUNT = 750;

const ecgC = document.getElementById("ecg");
const pcgC = document.getElementById("pcg");

function resizeCanvas(){
  const w = Math.min(window.innerWidth - 28, 1040);
  ecgC.width = w;
  pcgC.width = w;
  ecgC.height = 220;
  pcgC.height = 170;
}
resizeCanvas();
window.addEventListener("resize", resizeCanvas);

const ectx = ecgC.getContext("2d");
const pctx = pcgC.getContext("2d");

let ecgBuf = new Array(500).fill(0);
let pcgBuf = new Array(500).fill(0);
let pcgBaseline = 0;
let pcgPeak = 1;
let pcgSmoothed = 0;

let recording = false;
let recordTimer = null;
let recordSampleTimer = null;
let recordSampleIndex = 0;
let latestStreamData = null;

let ecgCSV = [];
let ppgCSV = [];
let tempCSV = [];
let pcgSamples = [];

function drawGrid(ctx, major=25, minor=5){
  ctx.strokeStyle = "#fde8e8";
  ctx.lineWidth = 0.4;
  for(let x=0; x<ctx.canvas.width; x+=minor){
    ctx.beginPath();
    ctx.moveTo(x,0);
    ctx.lineTo(x,ctx.canvas.height);
    ctx.stroke();
  }
  for(let y=0; y<ctx.canvas.height; y+=minor){
    ctx.beginPath();
    ctx.moveTo(0,y);
    ctx.lineTo(ctx.canvas.width,y);
    ctx.stroke();
  }

  ctx.strokeStyle = "#f5bcbc";
  ctx.lineWidth = 0.8;
  for(let x=0; x<ctx.canvas.width; x+=major){
    ctx.beginPath();
    ctx.moveTo(x,0);
    ctx.lineTo(x,ctx.canvas.height);
    ctx.stroke();
  }
  for(let y=0; y<ctx.canvas.height; y+=major){
    ctx.beginPath();
    ctx.moveTo(0,y);
    ctx.lineTo(ctx.canvas.width,y);
    ctx.stroke();
  }
}

function drawWave(ctx, data, color, gain, centerOffset=0){
  ctx.strokeStyle = color;
  ctx.lineWidth = 2;
  ctx.beginPath();
  for(let i=0;i<data.length;i++){
    let x = i * ctx.canvas.width / data.length;
    let y = (ctx.canvas.height/2 + centerOffset) - data[i] * gain;
    if(i===0) ctx.moveTo(x,y);
    else ctx.lineTo(x,y);
  }
  ctx.stroke();
}

function normalizePCGValue(rawValue){
  const centered = rawValue - 2048;
  pcgBaseline = pcgBaseline * 0.95 + centered * 0.05;
  const detrended = centered - pcgBaseline;
  const amplitude = Math.abs(detrended);
  pcgPeak = pcgPeak * 0.96 + amplitude * 0.04;
  const safePeak = Math.max(pcgPeak, 700);
  const normalized = detrended / safePeak;
  pcgSmoothed = pcgSmoothed * 0.75 + normalized * 0.25;
  return pcgSmoothed;
}

async function update(){
  try{
    const r = await fetch("/stream");
    const d = await r.json();
    latestStreamData = d;

    ecgBuf.push((d.ecg - 2048) / 5);
    ecgBuf.shift();

    const pcgValue = normalizePCGValue(d.pcg);
    pcgBuf.push(pcgValue);
    pcgBuf.shift();

    ectx.clearRect(0,0,ecgC.width,ecgC.height);
    pctx.clearRect(0,0,pcgC.width,pcgC.height);

    drawGrid(ectx, 25, 5);
    drawWave(ectx, ecgBuf, "#c62828", 1.2);

    pctx.fillStyle = "#ffffff";
    pctx.fillRect(0,0,pcgC.width,pcgC.height);
    drawGrid(pctx, 25, 5);
    drawWave(pctx, pcgBuf, "#0277bd", 60);

    document.getElementById("bpm").innerText = d.bpm;
    document.getElementById("spo2").innerText = Number(d.spo2).toFixed(1);
    document.getElementById("temp").innerText = Number(d.temp).toFixed(1);
    document.getElementById("ir").innerText = d.ecgBpm;

    const status = document.getElementById("status");
    if(!recording){
      if(d.leadOff){
        status.className = "status err";
        status.innerText = "ECG Lead Off Detected";
      }else{
        status.className = "status ok";
        status.innerText = "Status Normal";
      }
    }

    if(recording){
      if(recordSampleTimer === null){
        captureRecordSample(d);
        recordSampleTimer = setInterval(() => {
          if(latestStreamData) captureRecordSample(latestStreamData);
        }, RECORD_SAMPLE_INTERVAL_MS);
        recordTimer = setTimeout(stopRecording, 30000);
      }
      pcgSamples.push(d.pcg);
    }
  }catch(e){
    if(!recording){
      const status = document.getElementById("status");
      status.className = "status warn";
      status.innerText = "Reconnecting...";
    }
  }
}

function captureRecordSample(d){
  if(!recording || recordSampleIndex >= RECORD_SAMPLE_COUNT) return;

  const ts = recordSampleIndex * RECORD_SAMPLE_INTERVAL_MS;
  const irVal = (d.ir !== undefined) ? d.ir : 0;
  const redVal = (d.red !== undefined) ? d.red : 0;

  ecgCSV.push(`${ts},${d.ecg}`);
  ppgCSV.push(`${ts},${irVal},${redVal},${d.spo2}`);
  tempCSV.push(`${ts},${d.temp}`);
  recordSampleIndex++;

  if(recordSampleIndex === RECORD_SAMPLE_COUNT) stopRecording();
}

function toggleRecord(){
  if(!recording){
    startRecording();
  }
}

function startRecording(){
  recording = false;
  document.getElementById("btnRec").disabled = true;
  document.getElementById("status").className = "status warn";
  document.getElementById("status").innerText = "Starting recording...";

  fetch("/clear_ts")
    .then(response => {
      if(!response.ok) throw new Error(`Timestamp reset failed (${response.status})`);
      return response.json();
    })
    .then(result => {
      if(!result.ok) throw new Error("Timestamp reset was not confirmed");

      recordSampleIndex = 0;
      ecgCSV = ["ts,ecg"];
      ppgCSV = ["ts,ir,red,spo2"];
      tempCSV = ["ts,temp"];
      pcgSamples = [];
      recording = true;

      document.getElementById("status").innerText = "Recording... (30s)";
    })
    .catch(error => {
      document.getElementById("btnRec").disabled = false;
      document.getElementById("status").className = "status err";
      document.getElementById("status").innerText = "Could not start recording";
      console.error("Could not reset recording timestamp:", error);
    });

}

function stopRecording(){
  recording = false;
  document.getElementById("btnRec").disabled = false;
  if(recordTimer){
    clearTimeout(recordTimer);
    recordTimer = null;
  }
  if(recordSampleTimer){
    clearInterval(recordSampleTimer);
    recordSampleTimer = null;
  }
  let t = timestamp();
  saveBlob(new Blob([ecgCSV.join("\n")], {type:"text/csv"}), `ECG_01_${t}.csv`);
  setTimeout(() => {
    saveBlob(new Blob([ppgCSV.join("\n")], {type:"text/csv"}), `PPG_01_${t}.csv`);
  }, 300);
  setTimeout(() => {
    saveBlob(new Blob([tempCSV.join("\n")], {type:"text/csv"}), `TEMP_01_${t}.csv`);
  }, 600);
  setTimeout(() => {
    const recordSeconds = 30;
    const targetSamples = recordSeconds * PCG_SAMPLE_RATE_HZ;
    const audioSamples = resampleToTarget(pcgSamples, targetSamples);
    saveBlob(encodeWAV(audioSamples, PCG_SAMPLE_RATE_HZ), `PCG_01_${t}.wav`);
  }, 900);
  document.getElementById("status").className = "status ok";
  document.getElementById("status").innerText = "Saved 4 Files Successfully!";
}

function saveBlob(blob, filename){
  let a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  document.body.removeChild(a);
}

function resampleToTarget(samples, targetSamples){
  if (!samples || samples.length === 0) return new Array(targetSamples).fill(0);
  if (samples.length === targetSamples) return samples.slice();
  const out = [];
  for (let i = 0; i < targetSamples; i++) {
    const pos = (i * (samples.length - 1)) / Math.max(1, targetSamples - 1);
    const idx = Math.floor(pos);
    const frac = pos - idx;
    if (idx >= samples.length - 1) {
      out.push(samples[samples.length - 1]);
    } else {
      const a = samples[idx];
      const b = samples[idx + 1];
      out.push(a + (b - a) * frac);
    }
  }
  return out;
}

function timestamp(){
  let n = new Date();
  return n.getFullYear().toString() + "-" +
    (n.getMonth()+1).toString().padStart(2,'0') + "-" +
    n.getDate().toString().padStart(2,'0') + "T" +
    n.getHours().toString().padStart(2,'0') + "." +
    n.getMinutes().toString().padStart(2,'0') + "." +
    n.getSeconds().toString().padStart(2,'0');
}

function encodeWAV(samples, sampleRate){
  const bytesPerSample = 2;
  const dataSize = samples.length * bytesPerSample;
  const buffer = new ArrayBuffer(44 + dataSize);
  const view = new DataView(buffer);

  function writeString(offset, value){
    for(let i = 0; i < value.length; i++){
      view.setUint8(offset + i, value.charCodeAt(i));
    }
  }

  writeString(0, "RIFF");
  view.setUint32(4, 36 + dataSize, true);
  writeString(8, "WAVE");
  writeString(12, "fmt ");
  view.setUint32(16, 16, true);
  view.setUint16(20, 1, true);
  view.setUint16(22, 1, true);
  view.setUint32(24, sampleRate, true);
  view.setUint32(28, sampleRate * bytesPerSample, true);
  view.setUint16(32, bytesPerSample, true);
  view.setUint16(34, 16, true);
  writeString(36, "data");
  view.setUint32(40, dataSize, true);

  for(let i = 0; i < samples.length; i++){
    const normalized = Math.max(-1, Math.min(1, samples[i] / 2048));
    view.setInt16(44 + i * bytesPerSample, normalized * 32767, true);
  }
  return new Blob([buffer], {type:"audio/wav"});
}

update();
setInterval(update, 20);
</script>
</body>
</html>
)rawliteral";

void setupWebServer(WebServer &server) {
  server.on("/", HTTP_GET, [&server]() {
    server.send_P(200, "text/html; charset=utf-8", MAIN_page);
  });

  server.on("/clear_ts", HTTP_GET, [&server]() {
    customTS = millis();
    server.send(200, "application/json", "{\"ok\":true}");
  });

  server.on("/stream", HTTP_GET, [&server]() {
    char response[256];
    const int length = snprintf(
      response,
      sizeof(response),
      "{\"ecg\":%d,\"pcg\":%d,\"bpm\":%d,\"spo2\":%.1f,"
      "\"temp\":%.1f,\"ecgBpm\":%d,\"leadOff\":%s,"
      "\"ir\":%ld,\"red\":%ld,\"ts_local\":%lu}",
      static_cast<int>(ecgValue),
      static_cast<int>(pcgValue),
      static_cast<int>(bpmValue),
      static_cast<double>(spo2Value),
      static_cast<double>(bodyTempValue),
      static_cast<int>(ecgBpmValue),
      leadOff ? "true" : "false",
      static_cast<long>(irValue),
      static_cast<long>(redValue),
      static_cast<unsigned long>(millis() - customTS)
    );

    if (length < 0 || static_cast<size_t>(length) >= sizeof(response)) {
      server.send(500, "application/json", "{\"error\":\"response too large\"}");
      return;
    }
    server.send(200, "application/json", response);
  });
}
