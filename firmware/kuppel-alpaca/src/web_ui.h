#pragma once

static const char WEB_UI[] PROGMEM = R"HTML(
<!doctype html>
<html lang="de">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#101a20">
  <title>Sternwarte Huefingen | Kuppel</title>
  <style>
    :root{color-scheme:light;--bg:#eef2ed;--panel:#fbfcf9;--line:#c8d2cb;--text:#192820;--muted:#607168;--mint:#267254;--amber:#a45a17;--red:#b54234;--blue:#17637a;font:16px/1.45 "Bahnschrift", "Trebuchet MS", sans-serif}
    *{box-sizing:border-box}body{margin:0;background-color:var(--bg);background-image:linear-gradient(135deg,#e7eee8 0%,#f4f4ed 56%,#e9efec 100%);color:var(--text);min-height:100vh}
    header{padding:22px clamp(18px,5vw,64px);border-bottom:1px solid var(--line);display:flex;justify-content:space-between;align-items:center;gap:16px;background:#fbfcf9cc}
    .brand{font-size:14px;letter-spacing:1.4px;text-transform:uppercase;color:var(--muted)}h1{font-size:22px;letter-spacing:0;margin:3px 0 0;font-weight:600}
    .connection{font-size:13px;color:var(--mint);display:flex;align-items:center;gap:9px}.dot{width:9px;height:9px;border-radius:50%;background:var(--mint);box-shadow:0 0 12px #26725444}
    main{max-width:1100px;margin:auto;padding:28px clamp(18px,5vw,64px) 48px}
    .overview{display:grid;grid-template-columns:1.15fr .85fr;gap:18px}
    section{border:1px solid var(--line);background:var(--panel);border-radius:6px;padding:22px}
    h2{font-size:14px;text-transform:uppercase;letter-spacing:1px;color:var(--muted);margin:0 0 18px;font-weight:600}
    .position{display:flex;align-items:baseline;gap:9px;min-height:100px}.value{font-size:76px;line-height:1;font-variant-numeric:tabular-nums;font-weight:600}.unit{font-size:22px;color:var(--muted)}
    .meter{height:5px;background:#d6ded8;border-radius:3px;overflow:hidden;margin:6px 0 20px}.meter>i{display:block;width:0;height:100%;background:var(--mint);transition:width .25s ease}
    .facts{display:grid;grid-template-columns:1fr 1fr;gap:14px}.fact{border-top:1px solid var(--line);padding-top:12px}.label{display:block;color:var(--muted);font-size:13px;margin-bottom:4px}.fact strong{font-size:17px;font-weight:500}
    .direction{color:var(--blue)}.target{color:var(--amber)}
    .control{margin-top:18px}.entry{display:flex;gap:10px;align-items:end;max-width:520px}.field{flex:1;min-width:0}label{display:block;color:var(--muted);font-size:13px;margin-bottom:7px}input{width:100%;height:46px;background:#fff;border:1px solid var(--line);border-radius:4px;color:var(--text);padding:0 12px;font:inherit;font-variant-numeric:tabular-nums}input:focus{outline:2px solid var(--mint);outline-offset:1px}
    button{height:46px;padding:0 20px;border:0;border-radius:4px;background:var(--mint);color:#fff;font:inherit;font-size:15px;font-weight:600;cursor:pointer}button:hover{background:#1d5f45}button:disabled{opacity:.55;cursor:not-allowed}
    .hint{color:var(--muted);font-size:13px;margin:12px 0 0}.notice{min-height:22px;color:var(--amber);font-size:14px;margin-top:12px}
    .rfid{display:flex;align-items:center;justify-content:space-between;gap:16px}.rfid-name{font-size:25px;font-weight:600}.rfid-state{color:var(--muted);font-size:14px;text-align:right}
    .card-points{display:grid;grid-template-columns:repeat(4,1fr);margin-top:19px;border-top:1px solid var(--line);padding-top:13px;gap:8px}.point{font-size:13px;color:var(--muted)}.point.active{color:var(--mint)}
    footer{margin-top:18px;color:var(--muted);font-size:12px;display:flex;justify-content:space-between;gap:12px}
    @media(max-width:700px){header{align-items:flex-start;flex-direction:column}.overview{grid-template-columns:1fr}.value{font-size:64px}section{padding:18px}.rfid{align-items:flex-start;flex-direction:column}.rfid-state{text-align:left}.card-points{grid-template-columns:repeat(2,1fr)}footer{flex-direction:column}}
  </style>
</head>
<body>
  <header>
    <div><div class="brand">Sternwarte Huefingen</div><h1>Kuppelsteuerung</h1></div>
    <div class="connection"><i class="dot" id="dot"></i><span id="connection">Verbinde…</span></div>
  </header>
  <main>
    <div class="overview">
      <section aria-labelledby="position-heading">
        <h2 id="position-heading">Aktueller Stand</h2>
        <div class="position"><span class="value" id="azimuth">--.-</span><span class="unit">°</span></div>
        <div class="meter" aria-hidden="true"><i id="meter"></i></div>
        <div class="facts">
          <div class="fact"><span class="label">Drehrichtung</span><strong class="direction" id="direction">Unbekannt</strong></div>
          <div class="fact"><span class="label">Zielposition</span><strong class="target" id="target">Kein Ziel</strong></div>
        </div>
      </section>
      <section aria-labelledby="reference-heading">
        <h2 id="reference-heading">Letzte RFID-Referenz</h2>
        <div class="rfid"><div class="rfid-name" id="rfid">Keine Karte</div><div class="rfid-state" id="rfid-state">RFID nicht konfiguriert</div></div>
        <div class="card-points" aria-label="Bekannte Referenzpunkte">
          <span class="point" data-card="Nord">Nord</span><span class="point" data-card="Ost">Ost</span><span class="point" data-card="Süd">Süd</span><span class="point" data-card="West">West</span>
        </div>
      </section>
    </div>
    <section class="control" aria-labelledby="control-heading">
      <h2 id="control-heading">Manuelle Position</h2>
      <form class="entry" id="move-form">
        <div class="field"><label for="degrees">Zielazimut (0 bis unter 360°)</label><input id="degrees" name="azimuth" type="number" min="0" max="359.9" step="0.1" placeholder="z. B. 125.0" required></div>
        <button id="move-button" type="submit" disabled>Anfahren</button>
      </form>
      <p class="hint" id="motion-hint">Die Bewegung wird nur freigegeben, wenn Motorverdrahtung und Encoder sicher verifiziert sind.</p>
      <div class="notice" role="status" id="notice"></div>
    </section>
    <footer><span>Alpaca Dome Controller</span><span id="updated">Warte auf Status</span></footer>
  </main>
  <script>
    const byId = id => document.getElementById(id);
    function showStatus(s) {
      byId('connection').textContent = 'ESP32 verbunden';
      byId('dot').style.background = 'var(--mint)';
      byId('azimuth').textContent = Number.isFinite(s.azimuth) ? s.azimuth.toFixed(1) : '--.-';
      byId('meter').style.width = Number.isFinite(s.azimuth) ? `${Math.max(0, Math.min(100, s.azimuth / 360 * 100))}%` : '0';
      byId('direction').textContent = s.direction || 'Unbekannt';
      byId('target').textContent = Number.isFinite(s.target) ? `${s.target.toFixed(1)}°` : 'Kein Ziel';
      byId('rfid').textContent = s.lastRfid || 'Keine Karte';
      byId('rfid-state').textContent = s.rfidAvailable ? 'Zuletzt erkannt' : 'RFID nicht konfiguriert';
      byId('move-button').disabled = s.motionAllowed !== true;
      byId('motion-hint').textContent = s.motionAllowed === true ? 'Bewegung freigegeben.' : 'Bewegung gesperrt: Motorverdrahtung und Encoder sind noch nicht verifiziert.';
      document.querySelectorAll('.point').forEach(p => p.classList.toggle('active', p.dataset.card === s.lastRfid));
      byId('updated').textContent = `Aktualisiert ${new Date().toLocaleTimeString('de-DE')}`;
    }
    function showStatusLine(line) {
      const value = line.trim();
      if (value) showStatus(JSON.parse(value));
    }
    async function readStatusStream() {
      const response = await fetch('/api/status.ndjson', {cache:'no-store'});
      if (!response.ok || !response.body) throw new Error('Status stream unavailable');
      const reader = response.body.getReader();
      const decoder = new TextDecoder();
      let pending = '';
      while (true) {
        const {value, done} = await reader.read();
        pending += decoder.decode(value || new Uint8Array(), {stream:!done});
        const lines = pending.split('\n');
        pending = lines.pop();
        lines.forEach(showStatusLine);
        if (done) { showStatusLine(pending); return; }
      }
    }
    async function statusLoop() {
      while (true) {
        try { await readStatusStream(); }
        catch (_) { byId('connection').textContent = 'Keine Verbindung'; byId('dot').style.background = 'var(--red)'; }
        await new Promise(resolve => setTimeout(resolve, 1000));
      }
    }
    byId('move-form').addEventListener('submit', async event => {
      event.preventDefault();
      const degrees = Number(byId('degrees').value);
      if (!Number.isFinite(degrees) || degrees < 0 || degrees >= 360) { byId('notice').textContent = 'Bitte einen Winkel von 0 bis unter 360° eingeben.'; return; }
      let r;
      try {
        r = await fetch('/api/move', {method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body:new URLSearchParams({azimuth:String(degrees)})});
      } catch (_) { byId('notice').textContent = 'ESP32 nicht erreichbar.'; return; }
      const result = await r.json().catch(() => ({}));
      byId('notice').textContent = result.message || (r.ok ? 'Fahrt gestartet.' : `Fahrt nicht gestartet (HTTP ${r.status}).`);
    });
    statusLoop();
  </script>
</body>
</html>
)HTML";