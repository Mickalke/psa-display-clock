#pragma once

#ifndef _index_html_h
#define _index_html_h

const char index_html[] PROGMEM = R"HTML(
<!doctype html>
<html lang="pl">
  <head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1, shrink-to-fit=no">
    <title>Peugeot 207 CAN Panel</title>
    <style>
      * { box-sizing: border-box; }
      body {
        margin: 0;
        padding: 10px;
        background-color: #f1f5f9;
        color: #1e293b;
        font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
      }
      .container {
        max-width: 480px;
        margin: 0 auto;
      }
      .topbar {
        display: flex;
        justify-content: space-between;
        align-items: center;
        padding: 6px 4px 10px 4px;
        font-size: 0.82rem;
        color: #475569;
      }
      .dot {
        display: inline-block;
        width: 8px;
        height: 8px;
        border-radius: 50%;
        margin-right: 5px;
        background: #94a3b8;
      }
      .dot-ok { background: #16a34a; }
      .tabs {
        display: grid;
        grid-template-columns: repeat(4, 1fr);
        gap: 6px;
        margin-bottom: 12px;
      }
      .tab-btn {
        cursor: pointer;
        border: 1px solid #cbd5e1;
        background: #ffffff;
        color: #334155;
        font-weight: 600;
        font-size: 0.82rem;
        padding: 9px 4px;
        border-radius: 8px;
        text-align: center;
      }
      .tab-btn.active {
        background: #0f172a;
        color: #ffffff;
        border-color: #0f172a;
      }
      .tab-pane { display: none; }
      .tab-pane.active { display: block; }
      .card {
        background: #ffffff;
        border-radius: 10px;
        padding: 13px;
        margin-bottom: 12px;
        box-shadow: 0 1px 3px rgba(15, 23, 42, 0.08);
      }
      h3 {
        margin: 0 0 10px 0;
        font-size: 1.05rem;
        display: flex;
        justify-content: space-between;
        align-items: center;
      }
      .field { margin-bottom: 10px; }
      label {
        display: block;
        font-size: 0.85rem;
        font-weight: 600;
        margin-bottom: 4px;
        color: #334155;
      }
      input[type="text"], input[type="number"], select {
        width: 100%;
        padding: 9px 10px;
        font-size: 0.95rem;
        border: 1px solid #cbd5e1;
        border-radius: 8px;
        background: #fff;
        color: #0f172a;
      }
      .checkbox-row {
        display: flex;
        align-items: center;
        gap: 8px;
        margin-bottom: 10px;
        font-size: 0.88rem;
      }
      .checkbox-row input {
        width: 18px;
        height: 18px;
        flex-shrink: 0;
      }
      .emf-preview {
        background: #231107;
        color: #ff6b1a;
        font-family: "Courier New", Courier, monospace;
        font-weight: 700;
        font-size: 1.2rem;
        letter-spacing: 2px;
        text-align: center;
        padding: 11px 8px;
        border-radius: 7px;
        margin-bottom: 10px;
        min-height: 42px;
        overflow-x: auto;
        white-space: pre;
      }
      .btn {
        cursor: pointer;
        display: block;
        width: 100%;
        font-weight: 600;
        text-align: center;
        user-select: none;
        border: 1px solid transparent;
        padding: 10px 10px;
        font-size: 0.95rem;
        line-height: 1.35;
        border-radius: 8px;
        transition: transform 0.06s ease, opacity 0.12s ease;
      }
      .btn:active { transform: scale(0.97); }
      .btn-primary { color: #fff; background-color: #0284c7; }
      .btn-dark { color: #fb923c; background-color: #1e293b; }
      .btn-success { color: #fff; background-color: #16a34a; }
      .btn-danger { color: #fff; background-color: #dc2626; }
      .btn-secondary { color: #1e293b; background-color: #e2e8f0; }
      .btn-sm { padding: 7px 10px; font-size: 0.84rem; }
      .btn-arrow { font-size: 1.4rem; padding: 11px; }
      .btn-row { display: flex; gap: 8px; }
      table.pad-grid { border-collapse: collapse; width: 100%; }
      table.pad-grid td { padding: 4px; width: 33.33%; }
      .badge {
        display: inline-block;
        padding: 2px 8px;
        border-radius: 999px;
        font-size: 0.75rem;
        font-weight: 600;
      }
      .badge-on { background: #dcfce7; color: #166534; }
      .badge-off { background: #f1f5f9; color: #475569; }
      .badge-warn { background: #fef3c7; color: #92400e; }
      .badge-err { background: #fee2e2; color: #991b1b; }
      .status-line {
        margin-top: 8px;
        font-size: 0.82rem;
        text-align: center;
        color: #475569;
        min-height: 1.1em;
      }
      .kpi-grid {
        display: grid;
        grid-template-columns: repeat(2, 1fr);
        gap: 8px;
        margin-bottom: 10px;
      }
      .kpi {
        background: #f8fafc;
        border: 1px solid #e2e8f0;
        border-radius: 8px;
        padding: 9px 10px;
      }
      .kpi-label {
        font-size: 0.76rem;
        color: #64748b;
        margin-bottom: 2px;
      }
      .kpi-val {
        font-size: 1.15rem;
        font-weight: 700;
        color: #0f172a;
      }
      .kpi-cold { border-color: #93c5fd; background: #eff6ff; }
      .kpi-ok { border-color: #86efac; background: #f0fdf4; }
      .kpi-hot { border-color: #fca5a5; background: #fef2f2; }
      .pills {
        display: flex;
        flex-wrap: wrap;
        gap: 6px;
      }
      .trip-grid {
        display: grid;
        grid-template-columns: 1fr 1fr;
        gap: 8px;
      }
      .trip-box {
        border: 1px solid #e2e8f0;
        border-radius: 8px;
        padding: 9px;
        background: #f8fafc;
      }
      .trip-box h4 {
        margin: 0 0 6px 0;
        font-size: 0.9rem;
      }
      .trip-row {
        display: flex;
        justify-content: space-between;
        font-size: 0.84rem;
        margin-bottom: 4px;
      }
      .alert-item {
        border-bottom: 1px solid #e2e8f0;
        padding: 8px 0;
      }
      .alert-item:last-child { border-bottom: none; }
      .alert-title {
        font-weight: 600;
        font-size: 0.9rem;
        color: #0f172a;
      }
      .alert-meta {
        font-size: 0.78rem;
        color: #64748b;
        margin-top: 2px;
      }
      .sniff-wrap {
        overflow-x: auto;
        max-height: 300px;
        overflow-y: auto;
        border: 1px solid #e2e8f0;
        border-radius: 6px;
      }
      table.sniff-tbl {
        width: 100%;
        border-collapse: collapse;
        font-family: "Courier New", Courier, monospace;
        font-size: 0.78rem;
      }
      table.sniff-tbl th, table.sniff-tbl td {
        padding: 5px 6px;
        text-align: left;
        border-bottom: 1px solid #f1f5f9;
        white-space: nowrap;
      }
      table.sniff-tbl th {
        background: #f8fafc;
        position: sticky;
        top: 0;
      }
      .hint {
        font-size: 0.79rem;
        color: #64748b;
        line-height: 1.35;
        margin-top: 6px;
      }
    </style>
  </head>
  <body>
    <div class="container">
      <div class="topbar">
        <div><span id="canDot" class="dot"></span><span id="canTopText">CAN: oczekiwanie</span></div>
        <div id="wifiTopText">WiFi: aktywne</div>
      </div>

      <div class="tabs">
        <button type="button" class="tab-btn active" data-tab="tabDisplay">Ekran</button>
        <button type="button" class="tab-btn" data-tab="tabCar">Auto / Trip</button>
        <button type="button" class="tab-btn" data-tab="tabAlerts">Błędy BSI</button>
        <button type="button" class="tab-btn" data-tab="tabDiag">CAN / WiFi</button>
      </div>

      <div id="tabDisplay" class="tab-pane active">
        <div class="card">
          <h3>Wyświetlacz EMF-A <span id="stateBadge" class="badge badge-off">Wyłączony</span></h3>
          <div class="emf-preview" id="emfPreview">PEUGEOT 207</div>

          <div class="field">
            <label for="contentSource">Co pokazywać w dolnej linii ekranu</label>
            <select id="contentSource">
              <option value="0">Własny napis</option>
              <option value="1">Asystent rozgrzewania (woda °C do progu, potem spalanie)</option>
              <option value="2">Temperatura płynu chłodzącego (na stałe)</option>
              <option value="3">Paliwo w baku w litrach (BAK xx.xL)</option>
              <option value="4">Cyfrowy obrotomierz (RPM)</option>
              <option value="5">Cyfrowa prędkość (KM/H)</option>
              <option value="6">Temperatura oleju silnikowego</option>
            </select>
          </div>

          <div id="customTextGroup">
            <div class="field">
              <label for="customText">Własny tekst (do 64 znaków)</label>
              <input type="text" id="customText" maxlength="64" placeholder="np. PEUGEOT 207" autocomplete="off">
            </div>
            <div class="checkbox-row">
              <input type="checkbox" id="scrollEnabled" checked>
              <label for="scrollEnabled" style="margin:0; font-weight:500;">Przewijaj napis dłuższy niż 8 znaków</label>
            </div>
            <div class="field">
              <label for="scrollSpeed">Tempo przewijania</label>
              <select id="scrollSpeed">
                <option value="600">Wolno (600 ms)</option>
                <option value="400" selected>Średnio (400 ms)</option>
                <option value="250">Szybko (250 ms)</option>
              </select>
            </div>
          </div>

          <div id="warmupGroup" style="display:none;">
            <div class="field">
              <label for="warmupTarget">Próg rozgrzania silnika (powrót na spalanie)</label>
              <select id="warmupTarget">
                <option value="70">70 °C</option>
                <option value="75">75 °C</option>
                <option value="80" selected>80 °C (zalecany)</option>
                <option value="85">85 °C</option>
                <option value="90">90 °C</option>
              </select>
            </div>
          </div>

          <div class="field">
            <label for="displayMode">Format ramki CAN</label>
            <select id="displayMode">
              <option value="1">RDS z pasmem FM1 (zalecany dla EMF-A)</option>
              <option value="0">RDS czysty (8 znaków bez pasma)</option>
              <option value="2">RDS + RadioText ISO-TP (12+ znaków)</option>
            </select>
          </div>

          <div class="btn-row">
            <button type="button" class="btn btn-success" id="saveShowBtn">Zapisz i włącz</button>
            <button type="button" class="btn btn-secondary" id="disableTextBtn">Wyłącz (spalanie)</button>
          </div>
          <div class="status-line" id="textStatus">Ustawienia pamiętane po wyłączeniu zapłonu.</div>
        </div>

        <div class="card">
          <h3>Pilot zegara i ekranu (RD4)</h3>
          <table class="pad-grid">
            <tr>
              <td><button type="button" class="btn btn-dark nav-btn" data-mode="107">DARK</button></td>
              <td><button type="button" class="btn btn-primary btn-arrow nav-btn" data-mode="119">&#9650;</button></td>
              <td><button type="button" class="btn btn-secondary nav-btn" data-mode="108">Trip</button></td>
            </tr>
            <tr>
              <td><button type="button" class="btn btn-primary btn-arrow nav-btn" data-mode="97">&#9664;</button></td>
              <td><button type="button" class="btn btn-primary btn-arrow nav-btn" data-mode="101">OK</button></td>
              <td><button type="button" class="btn btn-primary btn-arrow nav-btn" data-mode="100">&#9654;</button></td>
            </tr>
            <tr>
              <td></td>
              <td><button type="button" class="btn btn-primary btn-arrow nav-btn" data-mode="115">&#9660;</button></td>
              <td></td>
            </tr>
            <tr>
              <td><button type="button" class="btn btn-primary nav-btn" data-mode="110">Mode</button></td>
              <td><button type="button" class="btn btn-primary nav-btn" data-mode="109">Menu</button></td>
              <td><button type="button" class="btn btn-primary nav-btn" data-mode="113">Esc</button></td>
            </tr>
          </table>
          <div class="hint">DARK wygasza ekran w nocy na trasie. Menu + OK ustawia zegar i datę.</div>
        </div>
      </div>

      <div id="tabCar" class="tab-pane">
        <div class="card">
          <h3>Parametry z BSI na żywo</h3>
          <div class="kpi-grid">
            <div class="kpi" id="kpiCoolantBox">
              <div class="kpi-label">Płyn chłodzący</div>
              <div class="kpi-val" id="valCoolant">-</div>
            </div>
            <div class="kpi">
              <div class="kpi-label">Paliwo w baku</div>
              <div class="kpi-val" id="valFuel">-</div>
            </div>
            <div class="kpi">
              <div class="kpi-label">Obroty / Prędkość</div>
              <div class="kpi-val" id="valRpmSpeed">-</div>
            </div>
            <div class="kpi">
              <div class="kpi-label">Spalanie chwil. / Zasięg</div>
              <div class="kpi-val" id="valInstRange">-</div>
            </div>
            <div class="kpi">
              <div class="kpi-label">Temp. oleju / Poziom</div>
              <div class="kpi-val" id="valOil">-</div>
            </div>
            <div class="kpi">
              <div class="kpi-label">Przebieg / Temp. zewn.</div>
              <div class="kpi-val" id="valMileageExt">-</div>
            </div>
          </div>
          <div class="pills" id="carStatePills"></div>
        </div>

        <div class="card">
          <h3>Liczniki tras (Tankowanie)</h3>
          <div class="trip-grid">
            <div class="trip-box">
              <h4>Trasa 1 (Trip 1)</h4>
              <div class="trip-row"><span>Dystans:</span><strong id="t1Dist">-</strong></div>
              <div class="trip-row"><span>Śr. spalanie:</span><strong id="t1Cons">-</strong></div>
              <div class="trip-row"><span>Śr. prędkość:</span><strong id="t1Spd">-</strong></div>
              <button type="button" class="btn btn-secondary btn-sm" style="margin-top:6px;" onclick="resetTrip(1)">Zeruj Trip 1</button>
            </div>
            <div class="trip-box">
              <h4>Trasa 2 (Trip 2)</h4>
              <div class="trip-row"><span>Dystans:</span><strong id="t2Dist">-</strong></div>
              <div class="trip-row"><span>Śr. spalanie:</span><strong id="t2Cons">-</strong></div>
              <div class="trip-row"><span>Śr. prędkość:</span><strong id="t2Spd">-</strong></div>
              <button type="button" class="btn btn-secondary btn-sm" style="margin-top:6px;" onclick="resetTrip(2)">Zeruj Trip 2</button>
            </div>
          </div>
          <div class="status-line" id="tripStatus"></div>
        </div>
      </div>

      <div id="tabAlerts" class="tab-pane">
        <div class="card">
          <h3>Historia ostrzeżeń BSI <span id="alertsCountBadge" class="badge badge-off">0</span></h3>
          <div id="alertsList">
            <div class="hint">Brak zapisanych ostrzeżeń lub błędów.</div>
          </div>
          <div class="btn-row" style="margin-top:10px;">
            <button type="button" class="btn btn-secondary btn-sm" id="refreshAlertsBtn">Odśwież</button>
            <button type="button" class="btn btn-danger btn-sm" id="clearAlertsBtn">Wyczyść historię</button>
          </div>
          <div class="hint">Zapisuje w pamięci NVS komunikaty wyskakujące (0x1A1) i flagi błędów (0x168), nawet jeśli mignęły tylko na chwilę podczas jazdy.</div>
        </div>
      </div>

      <div id="tabDiag" class="tab-pane">
        <div class="card">
          <h3>Bluetooth BLE i zapasowe WiFi AP <span id="bleBadge" class="badge badge-on">BLE aktywne</span></h3>
          <div class="checkbox-row">
            <input type="checkbox" id="wifiOnBoot">
            <label for="wifiOnBoot" style="margin:0; font-weight:500;">Włączaj zapasowe WiFi AP od razu po zapłonie (odznaczone = tylko BLE + wybudzanie z manetki)</label>
          </div>
          <div class="field">
            <label for="wifiAutoOff">Auto-uśpienie zapasowego WiFi AP po bezczynności</label>
            <select id="wifiAutoOff">
              <option value="2">Po 2 minutach</option>
              <option value="3" selected>Po 3 minutach (zalecane pod CarPlay)</option>
              <option value="5">Po 5 minutach</option>
              <option value="10">Po 10 minutach</option>
              <option value="0">Zawsze włączone (nie usypiaj)</option>
            </select>
          </div>
          <div class="field">
            <label for="tankCapInput">Pojemność zbiornika paliwa (litry)</label>
            <input type="number" id="tankCapInput" min="30" max="90" value="50">
          </div>
          <div class="checkbox-row">
            <input type="checkbox" id="onDemand3E5" checked>
            <label for="onDemand3E5" style="margin:0; font-weight:500;">Nadawaj 0x3E5 tylko przy kliknięciu przycisku (czysta szyna CAN)</label>
          </div>
          <div class="btn-row">
            <button type="button" class="btn btn-primary btn-sm" id="saveSysBtn">Zapisz ustawienia</button>
            <button type="button" class="btn btn-dark btn-sm" id="sleepWifiNowBtn">Uśpij WiFi teraz</button>
          </div>
          <div class="status-line" id="sysStatus"></div>
          <div class="hint">Wybudzanie i wyłączanie WiFi w czasie jazdy: przytrzymaj jednocześnie <strong>Seek+ i Seek- przez 2 sekundy</strong> na manetce radia przy kierownicy (na ekranie pojawi się WIFI ON / WIFI OFF).</div>
        </div>

        <div class="card">
          <h3>Diagnostyka i Sniffer CAN (125 kbps)</h3>
          <div class="pills" id="twaiStats" style="margin-bottom:8px;"></div>
          <div class="btn-row" style="margin-bottom:8px;">
            <input type="text" id="sniffFilter" placeholder="Filtr ID, np. 165 lub 21F" style="flex:1;">
            <button type="button" class="btn btn-secondary btn-sm" id="toggleSniffBtn" style="width:auto;">Pauza</button>
            <button type="button" class="btn btn-secondary btn-sm" id="clearSniffBtn" style="width:auto;">Zeruj</button>
          </div>
          <div class="sniff-wrap">
            <table class="sniff-tbl">
              <thead>
                <tr><th>ID</th><th>DLC</th><th>Dane HEX</th><th>ms</th><th>Ile</th></tr>
              </thead>
              <tbody id="sniffBody"></tbody>
            </table>
          </div>
        </div>
      </div>
    </div>

    <script type="text/javascript">
      var activeTab = 'tabDisplay';
      var sniffPaused = false;
      var currentEnabledState = false;

      function normalizeLocalPreview(str) {
        var map = {
          'ą':'A','ć':'C','ę':'E','ł':'L','ń':'N','ó':'O','ś':'S','ź':'Z','ż':'Z',
          'Ą':'A','Ć':'C','Ę':'E','Ł':'L','Ń':'N','Ó':'O','Ś':'S','Ź':'Z','Ż':'Z',
          '–':'-','—':'-'
        };
        var out = '';
        for (var i = 0; i < str.length; i++) {
          var ch = str[i];
          if (map[ch]) {
            out += map[ch];
          } else {
            var up = ch.toUpperCase();
            var code = up.charCodeAt(0);
            out += (code >= 32 && code <= 95) ? up : ' ';
          }
        }
        return out || ' ';
      }

      var contentSourceSel = document.getElementById('contentSource');
      var customTextGroup = document.getElementById('customTextGroup');
      var warmupGroup = document.getElementById('warmupGroup');
      var textInput = document.getElementById('customText');
      var modeSelect = document.getElementById('displayMode');
      var scrollCheckbox = document.getElementById('scrollEnabled');
      var speedSelect = document.getElementById('scrollSpeed');
      var warmupSelect = document.getElementById('warmupTarget');
      var wifiAutoOffSel = document.getElementById('wifiAutoOff');
      var wifiOnBootChk = document.getElementById('wifiOnBoot');
      var tankCapInput = document.getElementById('tankCapInput');
      var onDemand3E5Chk = document.getElementById('onDemand3E5');
      var emfPreview = document.getElementById('emfPreview');
      var stateBadge = document.getElementById('stateBadge');
      var textStatus = document.getElementById('textStatus');

      function syncSourceVisibility() {
        var src = parseInt(contentSourceSel.value, 10);
        customTextGroup.style.display = (src === 0) ? 'block' : 'none';
        warmupGroup.style.display = (src === 1) ? 'block' : 'none';
        if (src === 0) {
          emfPreview.textContent = normalizeLocalPreview(textInput.value);
        }
      }

      contentSourceSel.addEventListener('change', syncSourceVisibility);
      textInput.addEventListener('input', function() {
        if (parseInt(contentSourceSel.value, 10) === 0) {
          emfPreview.textContent = normalizeLocalPreview(textInput.value);
        }
      });

      function updateBadge(enabled, warmupDone, src) {
        currentEnabledState = Boolean(enabled);
        if (!enabled) {
          stateBadge.textContent = 'Wyłączony';
          stateBadge.className = 'badge badge-off';
        } else if (src === 1 && warmupDone) {
          stateBadge.textContent = 'Rozgrzany -> Spalanie';
          stateBadge.className = 'badge badge-warn';
        } else {
          stateBadge.textContent = 'Aktywny';
          stateBadge.className = 'badge badge-on';
        }
      }

      function applyTextState(data) {
        if (typeof data.src === 'number') contentSourceSel.value = String(data.src);
        if (typeof data.text === 'string') textInput.value = data.text;
        if (typeof data.mode === 'number') modeSelect.value = String(data.mode);
        if (typeof data.scroll === 'boolean') scrollCheckbox.checked = data.scroll;
        if (typeof data.speed === 'number') speedSelect.value = String(data.speed);
        if (typeof data.warmup === 'number') warmupSelect.value = String(data.warmup);
        if (typeof data.wifiMin === 'number') wifiAutoOffSel.value = String(data.wifiMin);
        if (typeof data.wifiOnBoot === 'boolean') wifiOnBootChk.checked = data.wifiOnBoot;
        if (typeof data.tank === 'number') tankCapInput.value = String(data.tank);
        if (typeof data.onDemand3E5 === 'boolean') onDemand3E5Chk.checked = data.onDemand3E5;

        syncSourceVisibility();
        if (typeof data.preview === 'string' && data.preview.length > 0) {
          emfPreview.textContent = data.preview;
        }
        updateBadge(data.enabled, data.warmupDone, data.src);
      }

      function fetchJson(url, method, bodyObj, cb) {
        var xhr = new XMLHttpRequest();
        xhr.open(method, url, true);
        if (bodyObj !== null) {
          xhr.setRequestHeader('Content-Type', 'application/json');
        }
        xhr.onreadystatechange = function() {
          if (xhr.readyState === 4) {
            if (xhr.status === 200) {
              try { cb(null, JSON.parse(xhr.responseText)); }
              catch (e) { cb(e, null); }
            } else {
              cb(new Error('HTTP ' + xhr.status), null);
            }
          }
        };
        xhr.send(bodyObj !== null ? JSON.stringify(bodyObj) : null);
      }

      function loadTextSettings() {
        fetchJson('/rest/text', 'GET', null, function(err, data) {
          if (!err && data) applyTextState(data);
        });
      }

      function saveAllSettings(enableDisplay, statusEl) {
        statusEl.textContent = 'Zapisywanie...';
        var payload = {
          enabled: enableDisplay,
          src: parseInt(contentSourceSel.value, 10),
          text: textInput.value,
          mode: parseInt(modeSelect.value, 10),
          scroll: scrollCheckbox.checked,
          speed: parseInt(speedSelect.value, 10),
          warmup: parseInt(warmupSelect.value, 10),
          wifiMin: parseInt(wifiAutoOffSel.value, 10),
          wifiOnBoot: wifiOnBootChk.checked,
          tank: parseInt(tankCapInput.value, 10) || 50,
          onDemand3E5: onDemand3E5Chk.checked
        };

        fetchJson('/rest/text', 'POST', payload, function(err, resp) {
          if (!err && resp) {
            applyTextState(resp);
            statusEl.textContent = 'Zapisano w pamięci NVS.';
          } else {
            statusEl.textContent = 'Błąd połączenia z ESP32.';
          }
        });
      }

      document.getElementById('saveShowBtn').addEventListener('click', function() {
        saveAllSettings(true, textStatus);
      });

      document.getElementById('disableTextBtn').addEventListener('click', function() {
        saveAllSettings(false, textStatus);
      });

      document.getElementById('saveSysBtn').addEventListener('click', function() {
        saveAllSettings(currentEnabledState, document.getElementById('sysStatus'));
      });

      document.getElementById('sleepWifiNowBtn').addEventListener('click', function() {
        if (!confirm('Uśpić WiFi teraz? Wybudzisz je przytrzymując Seek+ i Seek- przez 2 s na manetce radia.')) return;
        fetchJson('/rest/wifi/sleep', 'POST', {}, function() {
          document.getElementById('sysStatus').textContent = 'WiFi usypia się — możesz wrócić do CarPlay.';
        });
      });

      var navButtons = document.getElementsByClassName('nav-btn');
      for (var i = 0; i < navButtons.length; i++) {
        navButtons[i].addEventListener('click', function(event) {
          event.preventDefault();
          fetchJson('/rest/button', 'POST', { button: parseInt(this.dataset.mode, 10) }, function() {});
        });
      }

      function renderTelemetry(t) {
        var dot = document.getElementById('canDot');
        var topTxt = document.getElementById('canTopText');
        if (t.canActive) {
          dot.className = 'dot dot-ok';
          topTxt.textContent = 'CAN: aktywny (' + t.totalRx + ')';
        } else {
          dot.className = 'dot';
          topTxt.textContent = 'CAN: brak ramek';
        }

        var wifiTop = document.getElementById('wifiTopText');
        if (typeof t.wifiRemSec === 'number' && t.wifiRemSec >= 0) {
          var m = Math.floor(t.wifiRemSec / 60);
          var s = t.wifiRemSec % 60;
          wifiTop.textContent = 'AP auto-sen: ' + m + ':' + (s < 10 ? '0' : '') + s;
        } else {
          wifiTop.textContent = 'AP: stałe';
        }

        var cBox = document.getElementById('kpiCoolantBox');
        if (typeof t.coolant === 'number') {
          document.getElementById('valCoolant').textContent = t.coolant + ' °C';
          cBox.className = t.coolant < 70 ? 'kpi kpi-cold' : (t.coolant > 102 ? 'kpi kpi-hot' : 'kpi kpi-ok');
        } else {
          document.getElementById('valCoolant').textContent = '-';
          cBox.className = 'kpi';
        }

        if (typeof t.fuelPct === 'number') {
          document.getElementById('valFuel').textContent = t.fuelL + ' L (' + t.fuelPct + '%)';
        } else {
          document.getElementById('valFuel').textContent = '-';
        }

        var rpmStr = (typeof t.rpm === 'number') ? (t.rpm + ' rpm') : '-';
        var spdStr = (typeof t.speed === 'number') ? (t.speed + ' km/h') : '-';
        document.getElementById('valRpmSpeed').textContent = rpmStr + ' / ' + spdStr;

        var icStr = (typeof t.instCons === 'number') ? (t.instCons + ' L') : '-';
        var rngStr = (typeof t.range === 'number') ? (t.range + ' km') : '-';
        document.getElementById('valInstRange').textContent = icStr + ' / ' + rngStr;

        var oilTStr = (typeof t.oilTemp === 'number') ? (t.oilTemp + ' °C') : '-';
        var oilLStr = (typeof t.oilPct === 'number') ? (t.oilPct + '%') : '-';
        document.getElementById('valOil').textContent = oilTStr + ' / ' + oilLStr;

        var milStr = (typeof t.mileage === 'number') ? (t.mileage + ' km') : '-';
        var extStr = (typeof t.extTemp === 'number') ? (t.extTemp + ' °C') : '-';
        document.getElementById('valMileageExt').textContent = milStr + ' / ' + extStr;

        var pills = [];
        pills.push('<span class="badge ' + (t.eng ? 'badge-on">Silnik pracuje' : (t.ign ? 'badge-warn">Zapłon' : 'badge-off">Silnik stop')) + '</span>');
        if (t.chg) pills.push('<span class="badge badge-on">Ładowanie OK</span>');
        if (t.eco) pills.push('<span class="badge badge-warn">Economy Mode</span>');
        if (t.rev) pills.push('<span class="badge badge-warn">Bieg wsteczny</span>');
        if (t.doors) pills.push('<span class="badge badge-err">Otwarte drzwi/klapa</span>');
        if (t.faultMask) pills.push('<span class="badge badge-err">Aktywny alert BSI</span>');
        document.getElementById('carStatePills').innerHTML = pills.join('');

        if (t.trip1) {
          document.getElementById('t1Dist').textContent = (typeof t.trip1.dist === 'number') ? (t.trip1.dist + ' km') : '-';
          document.getElementById('t1Cons').textContent = (typeof t.trip1.cons === 'number') ? (t.trip1.cons + ' L/100') : '-';
          document.getElementById('t1Spd').textContent = (typeof t.trip1.spd === 'number') ? (t.trip1.spd + ' km/h') : '-';
        }
        if (t.trip2) {
          document.getElementById('t2Dist').textContent = (typeof t.trip2.dist === 'number') ? (t.trip2.dist + ' km') : '-';
          document.getElementById('t2Cons').textContent = (typeof t.trip2.cons === 'number') ? (t.trip2.cons + ' L/100') : '-';
          document.getElementById('t2Spd').textContent = (typeof t.trip2.spd === 'number') ? (t.trip2.spd + ' km/h') : '-';
        }
      }

      function pollTelemetry() {
        if (document.hidden) return;
        fetchJson('/rest/telemetry?bg=1', 'GET', null, function(err, data) {
          if (!err && data) renderTelemetry(data);
        });
        if (activeTab === 'tabDisplay' && parseInt(contentSourceSel.value, 10) !== 0 && currentEnabledState) {
          fetchJson('/rest/text?bg=1', 'GET', null, function(err, d) {
            if (!err && d && typeof d.preview === 'string') {
              emfPreview.textContent = d.preview;
              updateBadge(d.enabled, d.warmupDone, d.src);
            }
          });
        }
      }

      window.resetTrip = function(num) {
        if (!confirm('Wyzerować licznik Trasy ' + num + '?')) return;
        var st = document.getElementById('tripStatus');
        st.textContent = 'Trwa zerowanie Trip ' + num + ' (ok. 2 s)...';
        fetchJson('/rest/trip/reset', 'POST', { trip: num }, function(err) {
          st.textContent = err ? 'Błąd komunikacji.' : ('Wysłano żądanie zerowania Trip ' + num + '.');
        });
      };

      function loadAlerts() {
        fetchJson('/rest/alerts', 'GET', null, function(err, data) {
          if (err || !data || !data.alerts) return;
          var arr = data.alerts;
          document.getElementById('alertsCountBadge').textContent = String(arr.length);
          var listEl = document.getElementById('alertsList');
          if (arr.length === 0) {
            listEl.innerHTML = '<div class="hint">Brak zapisanych ostrzeżeń lub błędów.</div>';
            return;
          }
          var html = '';
          for (var i = 0; i < arr.length; i++) {
            var a = arr[i];
            var kmTxt = (typeof a.km === 'number') ? (a.km + ' km') : 'brak przebiegu';
            html += '<div class="alert-item">' +
              '<div class="alert-title">' + a.desc + '</div>' +
              '<div class="alert-meta">Kod: ' + a.code + ' | Przebieg: ' + kmTxt + ' | Wystąpień: ' + a.count + 'x</div>' +
              '</div>';
          }
          listEl.innerHTML = html;
        });
      }

      document.getElementById('refreshAlertsBtn').addEventListener('click', loadAlerts);
      document.getElementById('clearAlertsBtn').addEventListener('click', function() {
        if (!confirm('Wyczyścić zapisaną historię ostrzeżeń BSI?')) return;
        fetchJson('/rest/alerts/clear', 'POST', null, function() { loadAlerts(); });
      });

      function pollSniffer() {
        if (document.hidden || sniffPaused || activeTab !== 'tabDiag') return;
        fetchJson('/rest/can/sniff?bg=1', 'GET', null, function(err, data) {
          if (err || !data) return;
          var stNames = ['STOPPED', 'RUNNING', 'BUS_OFF', 'RECOVERING'];
          var stTxt = stNames[data.state] || String(data.state);
          document.getElementById('twaiStats').innerHTML =
            '<span class="badge ' + (data.state === 1 ? 'badge-on' : 'badge-err') + '">TWAI: ' + stTxt + '</span>' +
            '<span class="badge badge-off">TX err: ' + data.txErr + '</span>' +
            '<span class="badge badge-off">RX err: ' + data.rxErr + '</span>' +
            '<span class="badge badge-off">Bus err: ' + data.busErr + '</span>' +
            '<span class="badge badge-off">Odwieszeń: ' + (data.recov || 0) + '</span>';

          var flt = document.getElementById('sniffFilter').value.trim().toUpperCase();
          var rows = '';
          var frames = data.frames || [];
          for (var i = 0; i < frames.length; i++) {
            var f = frames[i];
            if (flt && f.id.toUpperCase().indexOf(flt) === -1) continue;
            rows += '<tr><td><strong>' + f.id + '</strong></td><td>' + f.dlc + '</td><td>' + f.data + '</td><td>' + (f.per || '-') + '</td><td>' + f.cnt + '</td></tr>';
          }
          document.getElementById('sniffBody').innerHTML = rows || '<tr><td colspan="5">Brak ramek</td></tr>';
        });
      }

      document.getElementById('toggleSniffBtn').addEventListener('click', function() {
        sniffPaused = !sniffPaused;
        this.textContent = sniffPaused ? 'Wznów' : 'Pauza';
      });

      document.getElementById('clearSniffBtn').addEventListener('click', function() {
        fetchJson('/rest/can/sniff/clear', 'POST', null, function() { pollSniffer(); });
      });

      var tabButtons = document.getElementsByClassName('tab-btn');
      for (var t = 0; t < tabButtons.length; t++) {
        tabButtons[t].addEventListener('click', function() {
          activeTab = this.dataset.tab;
          for (var k = 0; k < tabButtons.length; k++) {
            tabButtons[k].classList.toggle('active', tabButtons[k] === this);
          }
          var panes = document.getElementsByClassName('tab-pane');
          for (var p = 0; p < panes.length; p++) {
            panes[p].classList.toggle('active', panes[p].id === activeTab);
          }
          if (activeTab === 'tabAlerts') loadAlerts();
          if (activeTab === 'tabDiag') pollSniffer();
          if (activeTab === 'tabCar') pollTelemetry();
        });
      }

      loadTextSettings();
      pollTelemetry();
      setInterval(pollTelemetry, 1500);
      setInterval(pollSniffer, 1000);
    </script>
  </body>
</html>
)HTML";

#endif
