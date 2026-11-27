#pragma once

inline constexpr char dashboardPage[] = R"HTML(<!doctype html>
<html lang="de">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>EnergieHaus</title>
<style>
:root{font-family:system-ui,sans-serif;color:#15322d;background:#f3f6f2}
body{max-width:62rem;margin:0 auto;padding:1.5rem}
h1{margin:0 0 .25rem}#status{margin:0 0 1.5rem;color:#466157}
section{display:grid;grid-template-columns:repeat(auto-fit,minmax(13rem,1fr));gap:.75rem}
article,figure{margin:0;padding:1rem;border:1px solid #cad8ce;border-radius:.55rem;background:#fff}
h2{font-size:.95rem;margin:0 0 .35rem;font-weight:600}.value{font-size:1.45rem;margin:0;overflow-wrap:anywhere}
figure{margin-top:.75rem}figcaption{display:flex;justify-content:space-between;gap:.5rem;flex-wrap:wrap}
canvas{display:block;width:100%;height:190px}.legend{display:flex;gap:1rem;flex-wrap:wrap;color:#466157}
.legend span::before{content:"";display:inline-block;width:.7em;height:.7em;margin-right:.35em;background:var(--color);border-radius:50%}
</style>
<h1>EnergieHaus</h1>
<p id="status" role="status">Lade Messwerte …</p>
<section aria-label="Aktuelle Messwerte">
<article><h2>MQ2 Gas</h2><p class="value" id="gas">–</p></article>
<article><h2>Regensensor</h2><p class="value" id="rain">–</p></article>
<article><h2>Temperatur</h2><p class="value" id="temperature">–</p></article>
<article><h2>Luftfeuchte</h2><p class="value" id="humidity">–</p></article>
<article><h2>PIR Bewegung</h2><p class="value" id="motion">–</p></article>
<article><h2>Letzte RFID-UID</h2><p class="value" id="uid">–</p></article>
</section>
<figure>
<figcaption><strong>Verlauf der letzten 10 Minuten</strong><span class="legend">
<span style="--color:#187850">Temperatur (°C)</span><span style="--color:#336da7">Luftfeuchte (%)</span><span style="--color:#9e4e1c">Regen (%)</span>
</span></figcaption>
<canvas id="plot" role="img" aria-label="Zeitverlauf von Temperatur, Luftfeuchte und Regen"></canvas>
</figure>
<script>
const byId = id => document.getElementById(id);
const canvas = byId('plot');
const samples = [];
const series = [[3, '#187850', 1000], [4, '#336da7', 1000], [2, '#9e4e1c', 1000]];
const historyMs = 600000;
const number = (value, unit) => value === null ? '–' : (value / 10).toLocaleString('de-DE') + ' ' + unit;
let after = 0;

function updateCurrent(row) {
  const [time, gas, rain, temperature, humidity, motion, uid] = row;
  byId('gas').textContent = '0x0' + gas;
  byId('rain').textContent = number(rain, '%');
  byId('temperature').textContent = number(temperature, '°C');
  byId('humidity').textContent = number(humidity, '%');
  byId('motion').textContent = '0x0' + motion;
  byId('uid').textContent = uid ?? '–';
}

function draw() {
  const rect = canvas.getBoundingClientRect();
  const scale = devicePixelRatio || 1;
  canvas.width = Math.round(rect.width * scale);
  canvas.height = Math.round(rect.height * scale);
  const ctx = canvas.getContext('2d');
  ctx.scale(scale, scale);
  const xStart = 31, xEnd = rect.width - 10, yStart = 14, yEnd = rect.height - 23;
  ctx.font = '11px system-ui';
  ctx.fillStyle = '#466157';
  ctx.strokeStyle = '#dce6dd';
  for (let i = 0; i <= 4; i++) {
    const y = yEnd - i * (yEnd - yStart) / 4;
    ctx.fillText(String(25 * i), 3, y + 4);
    ctx.beginPath(); ctx.moveTo(xStart, y); ctx.lineTo(xEnd, y); ctx.stroke();
  }
  ctx.fillText('−10 min', xStart, yEnd + 17);
  ctx.fillText('jetzt', xEnd - 20, yEnd + 17);
  if (!samples.length) return;
  const latest = samples[samples.length - 1][0];
  for (const [index, color, max] of series) {
    ctx.beginPath();
    ctx.strokeStyle = color;
    ctx.lineWidth = 1.7;
    let connected = false;
    for (const row of samples) {
      const value = row[index];
      if (value === null) { connected = false; continue; }
      const x = xEnd - (latest - row[0]) / historyMs * (xEnd - xStart);
      const y = yEnd - Math.max(0, Math.min(1, value / max)) * (yEnd - yStart);
      if (connected) ctx.lineTo(x, y); else ctx.moveTo(x, y);
      connected = true;
    }
    ctx.stroke();
  }
}

async function refresh() {
  try {
    let batch;
    do {
      const response = await fetch('/api/history?after=' + after, {cache:'no-store'});
      if (!response.ok) throw new Error('Messwerte nicht erreichbar');
      batch = await response.json();
      if (batch.length && batch[0][0] <= after) samples.length = 0;
      for (const row of batch) samples.push(row);
      if (batch.length) after = batch[batch.length - 1][0];
    } while (batch.length === 96);
    while (samples.length && samples[0][0] <= after - historyMs) samples.shift();
    if (samples.length) updateCurrent(samples[samples.length - 1]);
    byId('status').textContent = samples.length
      ? samples.length.toLocaleString('de-DE') + ' Messpunkte im Zeitfenster'
      : 'Warte auf die erste Messung';
    draw();
  } catch (error) {
    byId('status').textContent = 'Messwerte momentan nicht erreichbar.';
  } finally {
    setTimeout(refresh, 1000);
  }
}
addEventListener('resize', draw);
refresh();
</script>
</html>)HTML";
