// Single-page control panel (multi-tab), Russian UI. Served from flash; fully
// inline (no CDN) because the phone joins the ESP32's AP with no internet.
//
// UX layer (v0.8+): resilient fetch with auto-retry + "connection lost" banner
// (the radio leaves ch.1 during scans/attacks, so the panel drops for a few
// seconds and must heal itself), a sticky global status bar with a single
// "stop everything" button, one shared target picked once and pushed to every
// tab, state persisted in localStorage (active tab, last scan, current target),
// toasts, copy buttons, collapsible explainers and busy-locked action buttons.
#pragma once
#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"HTMLPAGE(
<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1">
<title>Панель разведки</title>
<style>
  :root{--bg:#0a0e14;--panel:#121823;--line:#1f2a3a;--txt:#d6e1f0;--muted:#6b7a90;
    --accent:#2ee6a6;--blue:#3b82f6;--danger:#ff5d6c;--warn:#f5c451}
  *{box-sizing:border-box}
  body{margin:0;background:var(--bg);color:var(--txt);
    font:14px/1.45 ui-monospace,Menlo,Consolas,monospace}
  .topbar{position:sticky;top:0;z-index:20;background:#0a0e14}
  header{background:#0a0e14ee;backdrop-filter:blur(6px);
    border-bottom:1px solid var(--line);padding:10px 14px}
  .hrow{display:flex;align-items:flex-start;justify-content:space-between;gap:10px}
  h1{margin:0;font-size:15px;letter-spacing:1px}h1 b{color:var(--accent)}
  .sub{color:var(--muted);font-size:11px;margin-top:2px}
  .gstop{background:var(--danger);color:#2a0a0e;border:0;border-radius:7px;
    padding:9px 12px;font-weight:700;font:inherit;cursor:pointer;white-space:nowrap}
  .hstatus{margin-top:7px;display:flex;flex-wrap:wrap;gap:6px}
  .run-pill{border-radius:20px;padding:3px 10px;font-size:11px;
    background:#06281e;border:1px solid #0d5a42;color:var(--accent)}
  .run-pill.r-warn{background:#2a1a12;border-color:#4a3418;color:var(--warn)}
  .run-pill.r-danger{background:#2a1012;border-color:#5a1a1e;color:var(--danger)}
  .htarget{margin-top:7px;font-size:11px;color:var(--muted);
    display:flex;align-items:center;gap:8px;flex-wrap:wrap}
  .htarget b{color:var(--accent)}
  .htarget .clr{background:none;border:1px solid var(--line);color:var(--muted);
    border-radius:6px;padding:2px 8px;font:inherit;font-size:10px;cursor:pointer}
  .offline{display:none;background:#3a1012;color:#ffd4d8;border-bottom:1px solid #5a1a1e;
    padding:8px 14px;font-size:12px;text-align:center}
  .offline.on{display:block;animation:pulse 1.4s ease-in-out infinite}
  @keyframes pulse{50%{opacity:.6}}
  .warn{background:#2a1a12;color:var(--warn);border:1px solid #4a3418;border-radius:7px;
    padding:6px 10px;font-size:11px;margin:8px 14px}
  nav{display:flex;gap:4px;padding:0 10px;overflow-x:auto;border-bottom:1px solid var(--line);
    background:#0a0e14ee}
  nav button{background:none;border:0;color:var(--muted);padding:11px 12px;font:inherit;
    border-bottom:2px solid transparent;cursor:pointer;white-space:nowrap}
  nav button.on{color:var(--accent);border-bottom-color:var(--accent)}
  .wrap{padding:12px 14px;max-width:780px;margin:0 auto}
  .tab{display:none}.tab.on{display:block}
  .card{background:var(--panel);border:1px solid var(--line);border-radius:10px;
    padding:12px 13px;margin-bottom:12px}
  .card h3{margin:0 0 8px;font-size:13px;color:var(--txt);letter-spacing:.5px}
  .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(110px,1fr));gap:8px}
  .stat .k{color:var(--muted);font-size:10px;text-transform:uppercase}
  .stat .v{font-size:15px;color:var(--accent);margin-top:2px;word-break:break-all}
  label{display:block;color:var(--muted);font-size:11px;margin:8px 0 3px}
  input,select,textarea{width:100%;background:#0a0e14;border:1px solid var(--line);
    color:var(--txt);border-radius:7px;padding:9px;font:inherit}
  textarea{resize:vertical;min-height:64px}
  .row{display:flex;gap:8px}.row>*{flex:1}
  button.act{background:var(--accent);color:#05221a;border:0;border-radius:7px;
    padding:10px;font-weight:700;cursor:pointer;margin-top:10px;width:100%}
  button.stop{background:var(--danger);color:#2a0a0e}
  button.sec{background:var(--panel);color:var(--txt);border:1px solid var(--line)}
  button:disabled,button.busy{opacity:.55;cursor:default;filter:grayscale(.3)}
  .status{font-size:12px;color:var(--muted);margin-top:8px;min-height:15px}
  .on-txt{color:var(--accent)}
  table{width:100%;border-collapse:collapse;font-size:12px;margin-top:8px}
  th,td{text-align:left;padding:6px 5px;border-bottom:1px solid var(--line)}
  th{color:var(--muted);font-size:10px;text-transform:uppercase}
  .mac{color:var(--muted);font-size:10px}
  .pill{display:inline-block;background:#0a0e14;border:1px solid var(--line);
    border-radius:20px;padding:2px 8px;margin:2px;font-size:11px}
  .s-hi{color:var(--accent)}.s-mid{color:var(--warn)}.s-lo{color:var(--danger)}
  .use{background:none;border:1px solid var(--line);color:var(--accent);border-radius:6px;
    padding:4px 10px;font:inherit;font-size:11px;cursor:pointer;white-space:nowrap}
  .copy{background:none;border:1px solid var(--line);color:var(--muted);border-radius:6px;
    padding:3px 9px;font:inherit;font-size:11px;cursor:pointer;margin-left:6px}
  .copy:active{color:var(--accent);border-color:var(--accent)}
  details.info{background:#17110a;border:1px solid #33280f;border-radius:7px;margin:0 0 8px}
  details.info>summary{cursor:pointer;list-style:none;padding:8px 10px;color:var(--warn);
    font-size:11px;font-weight:600}
  details.info>summary::-webkit-details-marker{display:none}
  details.info>summary::before{content:"\25B8 ";}
  details.info[open]>summary::before{content:"\25BE ";}
  details.info[open]>summary{border-bottom:1px solid #33280f}
  details.info .ibody{padding:8px 10px;font-size:11px;color:var(--warn);line-height:1.5}
  details.info .ibody b{color:#ffe08a}
  .toasts{position:fixed;left:0;right:0;bottom:14px;display:flex;flex-direction:column;
    align-items:center;gap:6px;z-index:50;pointer-events:none;padding:0 12px}
  .toast{background:var(--panel);border:1px solid var(--line);border-left:4px solid var(--accent);
    color:var(--txt);border-radius:8px;padding:9px 14px;font-size:12px;max-width:94%;
    box-shadow:0 6px 20px #0008;animation:tin .18s ease}
  .toast.err{border-left-color:var(--danger)}
  .toast.warnt{border-left-color:var(--warn)}
  @keyframes tin{from{opacity:0;transform:translateY(8px)}to{opacity:1;transform:none}}
  footer{color:var(--muted);font-size:10px;text-align:center;padding:16px}
  @media(max-width:560px){
    nav button{padding:13px 12px}
    button.act{padding:13px}
    input,select,textarea{padding:11px}
    th,td{padding:8px 5px}
    .use{padding:6px 11px}
  }
  /* ---- recon radar ---- */
  .stage{position:relative;width:100%;aspect-ratio:1/1;border-radius:12px;overflow:hidden;
    background:radial-gradient(circle at 50% 50%,#0c141c 0%,#070a0f 70%,#05070a 100%);
    border:1px solid var(--line);box-shadow:0 0 36px #000 inset}
  .stage canvas{position:absolute;inset:0;width:100%;height:100%}
  .stage .crt{position:absolute;inset:0;pointer-events:none;mix-blend-mode:overlay;opacity:.45;
    background:repeating-linear-gradient(0deg,rgba(0,0,0,0) 0,rgba(0,0,0,0) 2px,rgba(0,0,0,.35) 3px);
    animation:roll 7s linear infinite}
  @keyframes roll{to{background-position:0 300px}}
  .stage .glow{position:absolute;inset:0;pointer-events:none;border-radius:12px;
    box-shadow:0 0 80px #06281e inset}
  .stage .hud{position:absolute;top:7px;left:9px;right:9px;display:flex;justify-content:space-between;
    font-size:10px;letter-spacing:1px;color:var(--accent);text-shadow:0 0 6px #06281e;pointer-events:none}
  .stage .hud .r{color:var(--muted)} .stage .hud b{color:#fff}
  .rcts{display:flex;gap:8px;margin:10px 0}
  .rcts .ct{flex:1;background:#0a0e14;border:1px solid var(--line);border-radius:8px;padding:7px 8px;text-align:center}
  .rcts .ct .k{color:var(--muted);font-size:9px;letter-spacing:1px}
  .rcts .ct .v{font-size:18px;color:var(--accent);margin-top:2px;font-weight:700}
  .rcts .ct.open .v{color:var(--danger)} .rcts .ct.cli .v{color:var(--blue)}
  .lgd{display:flex;gap:12px;justify-content:center;margin:9px 0 2px;font-size:10px;color:var(--muted)}
  .lgd i{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:4px;vertical-align:middle}
  .rsel{margin-top:10px;background:#0a0e14;border:1px solid #0d5a42;border-radius:8px;padding:10px 11px;display:none}
  .rsel.on{display:block}
  .rsel h4{margin:0 0 6px;font-size:12px;letter-spacing:1px;color:var(--accent)}
  .rgrid{display:grid;grid-template-columns:auto 1fr;gap:3px 12px;font-size:11px}
  .rgrid .k{color:var(--muted)}
  .term{background:#070b10;border:1px solid var(--line);border-radius:8px;padding:8px 10px;margin-top:10px;
    height:104px;overflow:hidden;font-size:11px;line-height:1.5}
  .term .ln{white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
  .term .t{color:var(--muted)} .term .ok{color:var(--accent)}
  .term .op{color:var(--danger)} .term .wk{color:var(--warn)}
  .cli-n{color:var(--blue);font-weight:700}
  details.card summary{cursor:pointer;font-size:13px;letter-spacing:.5px;color:var(--txt);list-style:none}
  details.card summary::-webkit-details-marker{display:none}
  details.card summary::before{content:'▸ ';color:var(--muted)}
  details.card[open] summary::before{content:'▾ '}
</style>
</head>
<body>
<div class="topbar">
  <div class="offline" id="offline">⚠ Связь с панелью потеряна — радио ушло с канала, переподключаемся…</div>
  <header>
    <div class="hrow">
      <div>
        <h1>РАЗВЕДКА<b>//</b>ПАНЕЛЬ</h1>
        <div class="sub" id="dev">подключение…</div>
      </div>
      <button class="gstop" id="gStop" hidden>⛔ СТОП ВСЁ</button>
    </div>
    <div class="hstatus" id="hStatus" hidden></div>
    <div class="htarget" id="hTarget" hidden></div>
  </header>
  <nav id="nav">
    <button data-t="recon" class="on">РАЗВЕДКА</button>
    <button data-t="attack">АТАКА</button>
    <button data-t="twin">ДВОЙНИК</button>
    <button data-t="pmkid">PMKID</button>
    <button data-t="portal">ПОРТАЛ</button>
    <button data-t="ble">BLE</button>
    <button data-t="wids">ЗАЩИТА</button>
    <button data-t="logs">ЛОГИ</button>
  </nav>
</div>
<div class="warn">⚠ Только для авторизованного / лабораторного использования. Применяйте лишь к сетям и устройствам, которыми владеете или имеете разрешение тестировать.</div>

<div class="wrap">

  <!-- RECON -->
  <div class="tab on" id="t-recon">
    <div class="card"><h3>УСТРОЙСТВО</h3><div class="grid" id="stats"></div></div>
    <div class="card">
      <h3>РАДАР · РАЗВЕДКА ЭФИРА</h3>
      <div class="stage">
        <canvas id="radar"></canvas>
        <div class="glow"></div><div class="crt"></div>
        <div class="hud"><div>РЕЖИМ: <b id="rMode">ПРОСТОЙ</b></div>
          <div class="r">СВ: <b id="rDeg">0°</b></div></div>
      </div>
      <div class="rcts">
        <div class="ct"><div class="k">КОНТАКТЫ</div><div class="v" id="rCount">0</div></div>
        <div class="ct open"><div class="k">ОТКРЫТЫЕ</div><div class="v" id="rOpen">0</div></div>
        <div class="ct cli"><div class="k">КЛИЕНТЫ</div><div class="v" id="rCli">—</div></div>
      </div>
      <div class="row">
        <button class="act" id="scan">СКАН</button>
        <button class="act sec" id="auto">АВТО: ВЫКЛ</button>
      </div>
      <div class="status" id="scSt">простой</div>
      <div class="lgd"><span><i style="background:var(--danger)"></i>OPEN</span>
        <span><i style="background:var(--warn)"></i>WEP</span>
        <span><i style="background:var(--accent)"></i>WPA2/3</span>
        <span><i style="background:var(--blue)"></i>клиент</span></div>
      <div class="rsel" id="rSel"><h4 id="rSelName">— ЦЕЛЬ —</h4>
        <div class="rgrid" id="rSelGrid"></div>
        <button class="act" id="rSelTarget" style="margin-top:8px">НАЗНАЧИТЬ ЦЕЛЬЮ</button></div>
      <div class="term" id="rTerm"></div>
    </div>
    <details class="card"><summary>СПИСОК СЕТЕЙ</summary>
      <input class="filter" id="scFilter" placeholder="фильтр по имени / MAC…" style="margin-top:8px" hidden>
      <table><thead><tr><th>SSID</th><th>КАН</th><th>ШИФР</th><th>СИГНАЛ</th><th>КЛ</th><th></th></tr></thead>
      <tbody id="scRows"></tbody></table>
    </details>
  </div>

  <!-- ATTACK -->
  <div class="tab" id="t-attack">
    <div class="card">
      <h3>СПАМ МАЯКОВ (BEACON)</h3>
      <label>Поддельные SSID (по одному в строке)</label>
      <textarea id="bSsids">Free_WiFi
Starbucks
FBI_Van_7
pwned_01</textarea>
      <label>Длительность (сек, 0 = до остановки)</label><input id="bSecs" type="number" value="0">
      <div class="row"><button class="act" id="bStart">СТАРТ</button>
      <button class="act stop" id="bStop">СТОП</button></div>
      <div class="status" id="bSt"></div>
    </div>
    <div class="card">
      <h3>ДЕАУТЕНТИФИКАЦИЯ</h3>
      <label>Цель (из последнего скана)</label>
      <select id="dPick"><option value="">— выберите точку —</option></select>
      <div class="row">
        <div><label>BSSID</label><input id="dB" placeholder="AA:BB:CC:DD:EE:FF"></div>
        <div><label>Канал</label><input id="dC" type="number" value="1"></div>
      </div>
      <label>MAC клиента (пусто = все)</label><input id="dCl" placeholder="широковещательно">
      <label>Длительность (сек)</label><input id="dSecs" type="number" value="20">
      <div class="row"><button class="act" id="dStart">СТАРТ</button>
      <button class="act stop" id="dStop">СТОП</button></div>
      <div class="status" id="dSt"></div>
    </div>
    <div class="card">
      <h3>СНИФФЕР / МОНИТОР</h3>
      <div class="row">
        <div><label>Канал (0 = перебор)</label><input id="sfC" type="number" value="0"></div>
        <div><label>Длительность (сек)</label><input id="sfSecs" type="number" value="30"></div>
      </div>
      <div class="row"><button class="act" id="sfStart">СТАРТ</button>
      <button class="act stop" id="sfStop">СТОП</button></div>
      <div class="status" id="sfSt"></div>
      <div class="grid" id="sfStats" style="margin-top:8px"></div>
      <div id="sfProbe" style="margin-top:8px"></div>
    </div>
  </div>

  <!-- EVIL TWIN -->
  <div class="tab" id="t-twin">
    <div class="card">
      <h3>EVIL TWIN — одна кнопка</h3>
      <div class="warn" style="margin:0 0 8px">Деаутентификация реальной сети и захват её 4-стороннего
        <b>рукопожатия</b> (доказательство: проверяется кандидатом и взламывается офлайн по hc22000). Клон
        <b>WPA/WPA2</b> с тем же именем сети показывает обычное системное окно ввода пароля (не веб-страница)
        и сливается с реальной сетью в одну запись Wi-Fi. Оператор подключается к клону паролем ниже, управление
        на <b>http://192.168.4.1/panel</b>. Только авторизованные тесты.</div>
      <label>Цель (из последнего скана)</label>
      <select id="twPick"><option value="">— выберите точку —</option></select>
      <label>Имя сети (SSID) для клона</label><input id="twSsid" placeholder="Имя целевой сети">
      <div class="row">
        <div><label>BSSID</label><input id="twB" placeholder="AA:BB:CC:DD:EE:FF"></div>
        <div><label>Канал</label><input id="twC" type="number" value="1"></div>
      </div>
      <div class="row"><button class="act" id="twStart">ЗАПУСТИТЬ EVIL TWIN</button>
      <button class="act stop" id="twStop">СТОП</button></div>
      <div class="status" id="twSt"></div>
      <div class="grid" id="twStats" style="margin-top:8px"></div>
    </div>
    <div class="card">
      <h3>ДОКАЗАТЕЛЬСТВА</h3>
      <label>Проверить пароль по перехваченным рукопожатиям</label>
      <div class="row" style="align-items:flex-end">
        <input id="twVer" placeholder="пароль-кандидат">
        <button class="act" id="twVerB" style="margin:0;flex:0 0 130px">ПРОВЕРИТЬ</button>
      </div>
      <div class="row"><button class="act sec" id="twRef">ОБНОВИТЬ</button>
      <button class="act sec" id="twCsv">CSV</button>
      <button class="act sec" id="twHc">HC22000</button>
      <button class="act stop" id="twClr">ОЧИСТИТЬ</button></div>
      <div class="status" id="twEvSt"></div>
      <table><thead><tr><th>Время</th><th>MAC устройства</th><th>Пароль</th><th>Результат</th></tr></thead>
      <tbody id="twRows"></tbody></table>
    </div>
    <div class="card">
      <h3>ЖИВОЙ ЛОГ · ПАКЕТЫ И СОБЫТИЯ</h3>
      <div class="status" id="twTermHint" style="margin:0 0 8px">отправка deauth-кадров, захват рукопожатия,
        подключение жертв и смена фазы — в реальном времени</div>
      <div class="term" id="twTerm" style="height:170px"></div>
    </div>
  </div>

  <!-- PMKID -->
  <div class="tab" id="t-pmkid">
    <div class="card">
      <h3>PMKID — захват без клиента</h3>
      <div class="warn" style="margin:0 0 8px">Многие точки выдают <b>PMKID</b> в первом кадре EAPOL при
        подключении, поэтому хватает <b>одного кадра от точки</b> — клиент и полное рукопожатие не нужны.
        Деаут ненадолго заставляет клиентов переподключиться, чтобы точка снова прислала M1; как только PMKID
        пойман, деаут останавливается сам. Хэш взламывается офлайн: <b>hashcat -m 22000</b>. Не все точки
        отдают PMKID. Только авторизованные тесты.</div>
      <label>Цель (из последнего скана)</label>
      <select id="pmPick"><option value="">— выберите точку —</option></select>
      <label>Имя сети (SSID)</label><input id="pmSsid" placeholder="Имя целевой сети">
      <div class="row">
        <div><label>BSSID</label><input id="pmB" placeholder="AA:BB:CC:DD:EE:FF"></div>
        <div><label>Канал</label><input id="pmC" type="number" value="1"></div>
      </div>
      <div class="row"><button class="act" id="pmStart">ЗАХВАТИТЬ PMKID</button>
      <button class="act stop" id="pmStop">СТОП</button>
      <button class="act sec" id="pmHc">HC22000</button></div>
      <div class="status" id="pmSt"></div>
      <div class="grid" id="pmStats" style="margin-top:8px"></div>
      <div class="status mac" id="pmHash" style="margin-top:6px;word-break:break-all"></div>
    </div>
  </div>

  <!-- PORTAL -->
  <div class="tab" id="t-portal">
    <div class="card">
      <h3>КАПТИВНЫЙ (ФЕЙК) ПОРТАЛ</h3>
      <div class="warn" style="margin:0 0 8px">Запуск портала переводит точку в <b>открытую</b> сеть с именем
        ниже. Переподключитесь к ней и управляйте на <b>http://192.168.4.1/panel</b>. Перехваченные
        данные появятся во вкладке ЛОГИ.</div>
      <label>SSID портала (открытый)</label><input id="pSsid" value="Free WiFi">
      <label>Шаблон</label>
      <select id="pTmpl"><option value="router">Вход в роутер</option>
      <option value="wifi">Доступ к Wi-Fi</option></select>
      <div class="row"><button class="act" id="pStart">СТАРТ</button>
      <button class="act stop" id="pStop">СТОП</button></div>
      <div class="status" id="pSt"></div>
    </div>
  </div>

  <!-- BLE -->
  <div class="tab" id="t-ble">
    <div class="card">
      <h3>СКАНЕР BLE</h3>
      <div class="row">
        <div><label>Длительность (сек)</label><input id="blSecs" type="number" value="10"></div>
        <div style="display:flex;align-items:flex-end"><button class="act" id="blScan" style="margin:0">СКАН</button></div>
      </div>
      <div class="status" id="blSt"></div>
      <table><thead><tr><th>Имя</th><th>MAC</th><th>RSSI</th></tr></thead>
      <tbody id="blRows"></tbody></table>
    </div>
    <div class="card">
      <h3>СПАМ BLE-МАЯКОВ</h3>
      <label>Длительность (сек, 0 = до остановки)</label><input id="bsSecs" type="number" value="0">
      <div class="row"><button class="act" id="bsStart">СТАРТ</button>
      <button class="act stop" id="bsStop">СТОП</button></div>
      <div class="status" id="bsSt"></div>
    </div>
  </div>

  <!-- WIDS / DEFENSE -->
  <div class="tab" id="t-wids">
    <div class="card">
      <h3>ЗАЩИТА — детектор двойников</h3>
      <div class="warn" style="margin:0 0 8px">Ищет <b>злые двойники</b> и подставные точки в эфире.
        Классический признак — одно <b>имя сети (SSID)</b> вещают несколько <b>BSSID</b>. Самое опасное —
        <b>открытая</b> точка с именем защищённой сети (так выглядит фейк-портал). Повтор того же имени с той
        же защитой — обычно легальный <b>mesh</b>, поэтому он помечается как инфо, а не тревога.</div>
      <div class="row"><button class="act" id="wScan">СКАНИРОВАТЬ ЭФИР</button></div>
      <div class="status" id="wSt">Нажмите «Сканировать эфир».</div>
      <div id="wList" style="margin-top:8px"></div>
    </div>
  </div>

  <!-- LOGS -->
  <div class="tab" id="t-logs">
    <div class="card">
      <h3>ПЕРЕХВАЧЕННЫЕ ДАННЫЕ</h3>
      <div class="row"><button class="act sec" id="lgRef">ОБНОВИТЬ</button>
      <button class="act stop" id="lgClr">ОЧИСТИТЬ</button></div>
      <div class="status" id="lgSt"></div>
      <table><thead><tr><th>Логин</th><th>Пароль</th><th>IP</th></tr></thead>
      <tbody id="lgRows"></tbody></table>
    </div>
  </div>

  <footer>ESP32-S3 Панель разведки · v0.9.0 · только авторизованное использование</footer>
</div>
<div class="toasts" id="toasts"></div>

<script>
const $=s=>document.querySelector(s), $$=s=>document.querySelectorAll(s);
const esc=s=>String(s==null?'':s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const qs=o=>Object.entries(o).map(([k,v])=>k+'='+encodeURIComponent(v)).join('&');
let lastScan=[];
const PH={capture:'захват',twin:'клон',finish:'готово',idle:'простой'};
const MAC_RE=/^([0-9a-f]{2}:){5}[0-9a-f]{2}$/i;

// ---- resilient fetch: auto-retry + "connection lost" banner -----------------
// During a scan/deauth/twin the radio leaves ch.1 and the softAP drops for a
// few seconds. Instead of failing, we retry a couple of times and raise the
// offline banner; the first success lowers it again.
let offlineHits=0;
function setOffline(on){
  const el=$('#offline');
  if(on){offlineHits++; el.classList.add('on');}
  else{offlineHits=0; el.classList.remove('on');}
}
async function j(u,{retry=2,silent=false}={}){
  let err;
  for(let a=0;a<=retry;a++){
    try{
      const r=await fetch(u,{cache:'no-store'});
      const d=await r.json();
      setOffline(false);
      return d;
    }catch(e){ err=e; if(a<retry){ if(!silent) setOffline(true); await sleep(700); } }
  }
  throw err;
}

// ---- toasts -----------------------------------------------------------------
function toast(msg,type){
  const c=$('#toasts'); if(!c)return;
  const d=document.createElement('div');
  d.className='toast'+(type==='err'?' err':type==='warn'?' warnt':'');
  d.textContent=msg; c.appendChild(d);
  setTimeout(()=>{d.style.opacity='0';d.style.transform='translateY(8px)';
    setTimeout(()=>d.remove(),300);},2600);
}

// ---- copy (works on plain http at 192.168.4.1 via execCommand fallback) -----
async function copy(text){
  try{ if(navigator.clipboard&&window.isSecureContext){
    await navigator.clipboard.writeText(text); toast('Скопировано'); return; } }catch(e){}
  try{
    const ta=document.createElement('textarea');
    ta.value=text; ta.style.position='fixed'; ta.style.opacity='0';
    document.body.appendChild(ta); ta.select();
    const ok=document.execCommand('copy'); ta.remove();
    toast(ok?'Скопировано':'Не удалось скопировать', ok?'':'err');
  }catch(e){ toast('Не удалось скопировать','err'); }
}

// ---- busy-lock a button while its async action runs -------------------------
async function busy(btn,fn){
  if(!btn||btn.disabled)return;
  btn.disabled=true; btn.classList.add('busy');
  try{ return await fn(); }
  finally{ btn.disabled=false; btn.classList.remove('busy'); }
}

// ---- tabs (persisted) -------------------------------------------------------
function currentTab(){ const el=$('.tab.on'); return el?el.id.slice(2):'recon'; }
function showTab(t){
  $$('#nav button').forEach(x=>x.classList.toggle('on',x.dataset.t===t));
  $$('.tab').forEach(x=>x.classList.toggle('on',x.id==='t-'+t));
  try{localStorage.setItem('rp_tab',t);}catch(e){}
  tick(); // refresh the panel we just switched to
}
$$('#nav button').forEach(b=>b.onclick=()=>showTab(b.dataset.t));

// ---- shared target (picked once, pushed to every tab, persisted) ------------
let target=null;
function loadTarget(){ try{target=JSON.parse(localStorage.getItem('rp_target')||'null');}catch(e){target=null;} }
function setTarget(net){
  if(!net)return;
  target={ssid:net.ssid||'',bssid:net.bssid||'',ch:net.ch||1};
  try{localStorage.setItem('rp_target',JSON.stringify(target));}catch(e){}
  applyTarget();
  toast('Цель: '+(target.ssid||target.bssid));
}
function clearTarget(){ target=null; try{localStorage.removeItem('rp_target');}catch(e){} applyTarget(); }
function applyTarget(){
  const h=$('#hTarget');
  if(!target){ h.hidden=true; h.innerHTML=''; return; }
  const set=(id,v)=>{const el=$(id); if(el&&v!=null)el.value=v;};
  set('#dB',target.bssid); set('#dC',target.ch);
  set('#twB',target.bssid); set('#twC',target.ch); set('#twSsid',target.ssid);
  set('#pmB',target.bssid); set('#pmC',target.ch); set('#pmSsid',target.ssid);
  h.hidden=false;
  h.innerHTML='🎯 Цель: <b>'+(target.ssid||'(скрытая)')+'</b> · '+target.bssid+' · кан'+target.ch+
    ' <button class="clr" id="tClr">сменить</button>';
  $('#tClr').onclick=clearTarget;
}

// ---- device info ------------------------------------------------------------
async function info(){try{const d=await j('/api/info',{silent:true});
  $('#dev').textContent=`${d.chip} · ${d.cores}я@${d.cpuMHz} · куча ${d.freeHeap/1024|0}КБ`;
  $('#stats').innerHTML=[['SSID',d.apSSID],['IP',d.apIP],['Клиентов',d.clients],
    ['PSRAM',d.psramMB+'М'],['Аптайм',d.uptime+'с'],['Прошивка',d.fw]]
    .map(([k,v])=>`<div class="stat"><div class="k">${k}</div><div class="v">${v}</div></div>`).join('');
}catch(e){}}

// ---- recon scan -------------------------------------------------------------
const sig=r=>r>-60?'s-hi':r>-75?'s-mid':'s-lo';
let scanning=false,autoLoop=false;
function saveScan(){ try{localStorage.setItem('rp_scan',JSON.stringify(lastScan));}catch(e){} }

// Poll /api/scan/results until the AP scan finishes. Resolves true on success.
function pollScanResults(timeoutMs){
  return new Promise(res=>{
    const dl=Date.now()+timeoutMs;
    const poll=async()=>{
      let d=null; try{d=await j('/api/scan/results',{silent:true});}catch(e){}
      if(d&&d.status==='done'){lastScan=d.networks||[];saveScan();renderScan();res(true);return;}
      if(Date.now()<dl)setTimeout(poll,700); else res(false);
    };
    setTimeout(poll,800);
  });
}
// Poll /api/recon/clients until the channel-hopping client sweep is done.
function pollClients(timeoutMs){
  return new Promise(res=>{
    const dl=Date.now()+timeoutMs;
    const poll=async()=>{
      let d=null; try{d=await j('/api/recon/clients',{silent:true});}catch(e){}
      if(d&&d.done){res(d);return;}
      if(Date.now()<dl)setTimeout(poll,1000); else res(null);
    };
    setTimeout(poll,1500);
  });
}

// One full recon pass: fast AP scan (blips appear at once), then an automatic
// client-count sweep (hops channels, so the panel briefly drops — same radio).
// Fully awaitable, so the СКАН button stays locked until everything is done and
// re-enables only then (no half-finished / frozen feeling).
async function scan(){
  if(scanning)return;scanning=true;
  try{
    $('#rMode').textContent='СКАН';
    $('#scSt').textContent='сканирование… (панель может ненадолго пропасть)';
    rterm('ok','[*] СКАН запущен');
    try{await j('/api/scan');}catch(e){}
    const ok=await pollScanResults(15000);
    if(!ok){$('#scSt').textContent='таймаут скана — повторите';toast('Таймаут скана','warn');return;}
    rterm('ok','[=] Сетей: '+lastScan.length);
    // automatic client count
    $('#rMode').textContent='ГЛУБОКИЙ';
    $('#scSt').textContent='считаю клиентов… (панель может пропасть)';
    rterm('wk','[*] Считаю клиентов по каналам…');
    try{await j('/api/recon/clients/start?secs=10',{silent:true});}catch(e){}
    const cl=await pollClients(30000);
    if(cl){clientMap={};(cl.aps||[]).forEach(a=>{clientMap[a.bssid]=a.count;});
      const tot=(cl.aps||[]).reduce((s,a)=>s+a.count,0);
      rterm('ok','[=] Клиентов: '+tot+' на '+(cl.aps||[]).length+' точках');
      renderScan();}   // re-render table + radar + counters with client data
    else rterm('op','[!] Клиенты: таймаут (панель была недоступна)');
    $('#scSt').textContent='сетей: '+lastScan.length+' · клиентов: '+
      Object.values(clientMap).reduce((s,v)=>s+v,0)+' · '+new Date().toLocaleTimeString();
  } finally { $('#rMode').textContent='ПРОСТОЙ'; scanning=false; }
}
function renderScan(){
  const flt=($('#scFilter').value||'').toLowerCase();
  const n=[...lastScan].sort((a,b)=>b.rssi-a.rssi);
  window._pn=n;
  $('#scFilter').hidden = n.length<=4;
  const vis=n.filter(x=>!flt||((x.ssid||'').toLowerCase().includes(flt)||(x.bssid||'').toLowerCase().includes(flt)));
  $('#scRows').innerHTML=vis.map(x=>{const i=n.indexOf(x);
    const c=(x.bssid in clientMap)?clientMap[x.bssid]:null;
    const cl=c==null?'<span class="mac">—</span>':('<span class="cli-n">'+c+'</span>');
    return `<tr><td>${x.ssid?esc(x.ssid):'<i>(скрытая)</i>'}<div class="mac">${esc(x.bssid)}</div></td>
    <td>${x.ch}</td><td>${esc(x.enc)}</td><td class="${sig(x.rssi)}">${x.rssi}</td>
    <td>${cl}</td>
    <td><button class="use" data-i="${i}">ЦЕЛЬ</button></td></tr>`;}).join('');
  const opts='<option value="">— выберите точку —</option>'+
    n.map((x,i)=>`<option value="${i}">${(x.ssid||x.bssid)} (кан${x.ch})</option>`).join('');
  $('#dPick').innerHTML=opts; $('#twPick').innerHTML=opts; $('#pmPick').innerHTML=opts;
  // keep the persisted target selected in the dropdowns if it is in this scan
  if(target){ const idx=n.findIndex(x=>x.bssid===target.bssid);
    if(idx>=0){ $('#dPick').value=idx; $('#twPick').value=idx; $('#pmPick').value=idx; } }
  renderRadar(n);
}
$('#scRows').addEventListener('click',e=>{
  const b=e.target.closest('.use'); if(!b)return;
  const x=window._pn&&window._pn[b.dataset.i]; if(x)setTarget(x);
});
$('#scFilter').oninput=renderScan;
$('#scan').onclick=()=>busy($('#scan'),scan);
// АВТО-СКАН: 2-state toggle. When ON it re-runs a full scan (APs + clients) after
// each pass completes, with a short gap, and stops cleanly when toggled off.
$('#auto').onclick=async e=>{
  if(autoLoop){ autoLoop=false; e.target.textContent='АВТО: ВЫКЛ'; return; }
  autoLoop=true; e.target.textContent='АВТО: ВКЛ';
  while(autoLoop){ await scan(); if(!autoLoop)break; await sleep(4000); }
};
const pickFrom=i=>{const x=window._pn&&window._pn[i]; if(x)setTarget(x);};
$('#dPick').onchange=e=>pickFrom(e.target.value);
$('#twPick').onchange=e=>pickFrom(e.target.value);
$('#pmPick').onchange=e=>pickFrom(e.target.value);

// ---- recon radar ------------------------------------------------------------
// Blip placement: radius = signal (RSSI), angle = STABLE hash of BSSID.
// NOTE: a single antenna cannot direction-find; the angle is a stable decorative
// placement (same AP always lands in the same spot), not a physical bearing.
const ENCCOL=e=>/OPEN|ОТКР/i.test(e)?'#ff5d6c':/WEP/i.test(e)?'#f5c451':'#2ee6a6';
const encIsOpen=e=>/OPEN|ОТКР/i.test(e);
function hashAngle(b){let h=2166136261;b=b||'';for(let i=0;i<b.length;i++){h^=b.charCodeAt(i);h=Math.imul(h,16777619);}
  return ((h>>>0)%3600)/3600*Math.PI*2;}
function rssiR(r){let t=(-30-r)/65;return Math.max(.08,Math.min(1,t));}  // -30..-95 -> center..edge
let radarBlips=[],radarSel=null,clientMap={},sweepA=0,rafPrev=0;
const rcv=$('#radar'),rcx=rcv?rcv.getContext('2d'):null;
let RW=0,RH=0,RCX=0,RCY=0,RR=0,RDPR=Math.min(2,window.devicePixelRatio||1);
function rResize(){if(!rcv)return;const b=rcv.getBoundingClientRect();if(!b.width)return;
  RW=rcv.width=b.width*RDPR;RH=rcv.height=b.height*RDPR;RCX=RW/2;RCY=RH/2;RR=Math.min(RW,RH)/2-6*RDPR;}
if(rcv){new ResizeObserver(rResize).observe(rcv);rResize();}
function rterm(cls,txt){const t=$('#rTerm');if(!t)return;const d=document.createElement('div');d.className='ln';
  const now=new Date().toLocaleTimeString('ru-RU',{hour12:false});
  d.innerHTML='<span class="t">'+now+'</span> <span class="'+cls+'">'+esc(txt)+'</span>';
  t.prepend(d);while(t.children.length>7)t.removeChild(t.lastChild);}
function renderRadar(list){
  const n=list||window._pn||[];
  radarBlips=n.map(x=>({ssid:x.ssid||'(скрытая)',bssid:x.bssid,rssi:x.rssi,ch:x.ch,enc:x.enc,
    ang:hashAngle(x.bssid),rr:rssiR(x.rssi),clients:(x.bssid in clientMap)?clientMap[x.bssid]:null,
    ping:1,ref:x}));
  $('#rCount').textContent=radarBlips.length;
  $('#rOpen').textContent=radarBlips.filter(b=>encIsOpen(b.enc)).length;
  const anyCli=radarBlips.some(b=>b.clients!=null);
  $('#rCli').textContent=anyCli?radarBlips.reduce((s,b)=>s+(b.clients||0),0):'—';
  if(radarSel){const nb=radarBlips.find(b=>b.bssid===radarSel.bssid);radarSel=nb||null;
    if(!radarSel)$('#rSel').classList.remove('on');}
}
function rdraw(ts){
  if(!rcx){return;}
  if(!RR)rResize();
  const dt=Math.min(50,ts-rafPrev);rafPrev=ts;
  const active=document.getElementById('t-recon').classList.contains('on');
  if(active&&RR){
    sweepA=(sweepA+dt*0.0016)%(Math.PI*2);
    const dg=$('#rDeg');if(dg)dg.textContent=Math.round(sweepA*180/Math.PI)+'°';
    rcx.clearRect(0,0,RW,RH);
    rcx.lineWidth=1*RDPR;rcx.font=(9*RDPR)+'px ui-monospace';
    const rings=[[.25,'-40'],[.5,'-60'],[.75,'-80'],[1,'-95']];
    for(const g of rings){rcx.beginPath();rcx.strokeStyle='rgba(46,230,166,.13)';
      rcx.arc(RCX,RCY,RR*g[0],0,Math.PI*2);rcx.stroke();
      rcx.fillStyle='rgba(107,122,144,.55)';rcx.fillText(g[1],RCX+3*RDPR,RCY-RR*g[0]+11*RDPR);}
    rcx.strokeStyle='rgba(46,230,166,.10)';rcx.beginPath();
    rcx.moveTo(RCX-RR,RCY);rcx.lineTo(RCX+RR,RCY);rcx.moveTo(RCX,RCY-RR);rcx.lineTo(RCX,RCY+RR);rcx.stroke();
    rcx.save();rcx.translate(RCX,RCY);
    for(let i=0;i<26;i++){const a=sweepA-i*0.028,al=(1-i/26)*0.26;
      rcx.beginPath();rcx.moveTo(0,0);rcx.arc(0,0,RR,a-0.03,a+0.001);rcx.closePath();
      rcx.fillStyle='rgba(46,230,166,'+al+')';rcx.fill();}
    rcx.beginPath();rcx.moveTo(0,0);rcx.lineTo(Math.cos(sweepA)*RR,Math.sin(sweepA)*RR);
    rcx.strokeStyle='rgba(46,230,166,.85)';rcx.lineWidth=1.5*RDPR;rcx.stroke();rcx.restore();
    for(const b of radarBlips){
      const bx=RCX+Math.cos(b.ang)*RR*b.rr,by=RCY+Math.sin(b.ang)*RR*b.rr;
      let da=((sweepA-b.ang)%(Math.PI*2)+Math.PI*2)%(Math.PI*2);if(da<0.22)b.ping=1;
      b.ping=Math.max(0,b.ping-0.012);const col=ENCCOL(b.enc);
      const base=4*RDPR+(b.rr<.5?2*RDPR:0)+(-b.rssi<60?1.5*RDPR:0);
      if(b.ping>0.02){rcx.beginPath();rcx.globalAlpha=b.ping;rcx.strokeStyle=col;rcx.lineWidth=1.3*RDPR;
        rcx.arc(bx,by,base+(1-b.ping)*15*RDPR,0,Math.PI*2);rcx.stroke();rcx.globalAlpha=1;}
      if(b.clients){for(let k=0;k<Math.min(b.clients,12);k++){
        const ca=b.ang+(k/Math.max(1,Math.min(b.clients,12)))*Math.PI*2+ts*0.0004,cr=base+9*RDPR;
        rcx.beginPath();rcx.fillStyle='rgba(59,130,246,.9)';
        rcx.arc(bx+Math.cos(ca)*cr,by+Math.sin(ca)*cr,1.6*RDPR,0,Math.PI*2);rcx.fill();}}
      rcx.beginPath();rcx.fillStyle=col;rcx.shadowColor=col;rcx.shadowBlur=(10+b.ping*18)*RDPR;
      rcx.arc(bx,by,base,0,Math.PI*2);rcx.fill();rcx.shadowBlur=0;
      if(radarSel&&radarSel.bssid===b.bssid){rcx.strokeStyle='#fff';rcx.lineWidth=1.2*RDPR;
        const s=base+6*RDPR;rcx.strokeRect(bx-s,by-s,s*2,s*2);}
      rcx.fillStyle='rgba(214,225,240,.92)';rcx.font=(9.5*RDPR)+'px ui-monospace';
      rcx.fillText(b.ssid.slice(0,16),bx+base+4*RDPR,by+3*RDPR);
      if(b.clients){rcx.fillStyle='rgba(59,130,246,.95)';
        rcx.fillText(b.clients+' кл.',bx+base+4*RDPR,by+14*RDPR);}
    }
    rcx.beginPath();rcx.fillStyle='#fff';rcx.shadowColor='#2ee6a6';rcx.shadowBlur=12*RDPR;
    rcx.arc(RCX,RCY,3*RDPR,0,Math.PI*2);rcx.fill();rcx.shadowBlur=0;
  }
  requestAnimationFrame(rdraw);
}
requestAnimationFrame(rdraw);
if(rcv)rcv.addEventListener('click',e=>{
  const b=rcv.getBoundingClientRect();const mx=(e.clientX-b.left)*RDPR,my=(e.clientY-b.top)*RDPR;
  let best=null,bd=1e9;
  for(const bl of radarBlips){const bx=RCX+Math.cos(bl.ang)*RR*bl.rr,by=RCY+Math.sin(bl.ang)*RR*bl.rr;
    const d=Math.hypot(mx-bx,my-by);if(d<bd&&d<22*RDPR){bd=d;best=bl;}}
  if(best){radarSel=best;rshowSel(best);rterm('ok','[>] ЦЕЛЬ: '+best.ssid+' ('+best.bssid+')');}
});
function rshowSel(b){
  $('#rSel').classList.add('on');$('#rSelName').textContent='▣ '+b.ssid;
  $('#rSelGrid').innerHTML='<span class="k">BSSID</span><span>'+esc(b.bssid)+'</span>'+
    '<span class="k">Сигнал</span><span>'+b.rssi+' dBm</span>'+
    '<span class="k">Канал</span><span>'+b.ch+'</span>'+
    '<span class="k">Защита</span><span style="color:'+ENCCOL(b.enc)+'">'+esc(b.enc)+'</span>'+
    '<span class="k">Клиенты</span><span style="color:#3b82f6">'+(b.clients==null?'? (глуб. скан)':b.clients)+'</span>';
}
$('#rSelTarget').onclick=()=>{if(radarSel&&radarSel.ref){setTarget(radarSel.ref);
  toast('Цель назначена: '+(radarSel.ssid));}};

// ---- attack -----------------------------------------------------------------
let deauthEnd=0;
$('#bStart').onclick=()=>busy($('#bStart'),async()=>{
  await j('/api/beacon/start?'+qs({ssids:$('#bSsids').value,secs:$('#bSecs').value}));
  toast('Спам маяков запущен');tick();});
$('#bStop').onclick=async()=>{await j('/api/beacon/stop');toast('Маяки остановлены','warn');tick();};
$('#dStart').onclick=()=>busy($('#dStart'),async()=>{
  const r=await j('/api/deauth/start?'+qs({bssid:$('#dB').value,ch:$('#dC').value,client:$('#dCl').value,secs:$('#dSecs').value}));
  if(r.ok){deauthEnd=Date.now()+(parseInt($('#dSecs').value)||0)*1000;toast('Деаут запущен');}
  else{toast('Ошибка: неверный BSSID','err');$('#dSt').textContent='ошибка: неверный BSSID';}
  tick();});
$('#dStop').onclick=async()=>{await j('/api/deauth/stop');deauthEnd=0;toast('Деаут остановлен','warn');tick();};
$('#sfStart').onclick=()=>busy($('#sfStart'),async()=>{await j('/api/sniffer/start?'+qs({ch:$('#sfC').value,secs:$('#sfSecs').value}));toast('Сниффер запущен');});
$('#sfStop').onclick=async()=>{await j('/api/sniffer/stop');toast('Сниффер остановлен','warn');};
function renderAtk(d){
  $('#bSt').innerHTML=d.beacon?`<span class="on-txt">● вещание ${d.beaconN} SSID</span>`:'остановлено';
  let dt='остановлено';
  if(d.deauth){ const left=deauthEnd?Math.max(0,Math.round((deauthEnd-Date.now())/1000)):0;
    dt=`<span class="on-txt">● деаут · ${d.deauthSent} кадров${deauthEnd?' · осталось '+left+'с':''}</span>`; }
  $('#dSt').innerHTML=dt;
}
async function sfStatus(){
  try{const d=await j('/api/sniffer/stats',{silent:true});
  $('#sfSt').innerHTML=d.running?`<span class="on-txt">● сниффинг кан${d.channel||'перебор'}</span>`:'остановлено';
  $('#sfStats').innerHTML=[['упр.',d.mgmt],['данные',d.data],['контр.',d.ctrl],['маяки',d.beacon],['пробы',d.probe],['деаут',d.deauth]]
    .map(([k,v])=>`<div class="stat"><div class="k">${k}</div><div class="v">${v}</div></div>`).join('');
  $('#sfProbe').innerHTML='<div class="k" style="color:var(--muted);font-size:10px">PROBE SSID</div>'+
    (d.probeSsids||[]).map(s=>`<span class="pill">${s}</span>`).join('')+
    '<div class="k" style="color:var(--muted);font-size:10px;margin-top:6px">КЛИЕНТЫ</div>'+
    (d.clients||[]).map(s=>`<span class="pill mac">${s}</span>`).join('');}catch(e){}}

// ---- evil twin --------------------------------------------------------------
$('#twStart').onclick=()=>busy($('#twStart'),async()=>{
  const r=await j('/api/eviltwin/start?'+qs({bssid:$('#twB').value,ssid:$('#twSsid').value,ch:$('#twC').value}));
  if(r.ok){$('#twSt').innerHTML='<span class="on-txt">● запущено — WPA2-клон + деаут; подключитесь к клону паролем оператора, управление на /panel</span>';toast('Evil twin запущен');}
  else{$('#twSt').textContent='ошибка: неверный BSSID / SSID / канал';toast('Ошибка запуска','err');}
  tick();});
$('#twStop').onclick=async()=>{await j('/api/eviltwin/stop');$('#twSt').textContent='остановлено';toast('Evil twin остановлен','warn');tick();};
$('#twVerB').onclick=()=>busy($('#twVerB'),async()=>{const p=$('#twVer').value;if(!p){toast('Введите пароль','warn');return;}
  const r=await j('/api/eviltwin/verify?'+qs({pass:p}));
  $('#twEvSt').textContent='проверка завершена · совпадений: '+r.correct;
  toast(r.correct>0?'✓ Пароль подошёл':'Совпадений нет',r.correct>0?'':'warn');twEvidence();});
$('#twRef').onclick=twEvidence;
$('#twCsv').onclick=()=>{location.href='/api/eviltwin/evidence.csv';};
$('#twHc').onclick=()=>{location.href='/api/eviltwin/evidence.hc22000';};
$('#twClr').onclick=async()=>{if(confirm('Очистить доказательства?')){await j('/api/eviltwin/evidence/clear');toast('Очищено','warn');twEvidence();}};
function renderTw(d){
  $('#twStats').innerHTML=[['Фаза',PH[d.phase]||d.phase],['Жертв',d.victims],['Канал',d.ch],['Рукопожатие',d.handshake?'✓ есть':'—']]
    .map(([k,v])=>`<div class="stat"><div class="k">${k}</div><div class="v">${v}</div></div>`).join('');
}

// ---- twin live packet/event log ---------------------------------------------
// Shows real activity, not a raw per-frame dump (streaming every 802.11 frame
// would flood the link): deauth frames as they are sent (real deauthSent delta),
// handshake capture, victim joins and phase changes. Polled fast while the
// ДВОЙНИК tab is open so deauth output reads like a live packet stream.
function twlog(cls,txt){const t=$('#twTerm');if(!t)return;const d=document.createElement('div');d.className='ln';
  const now=new Date().toLocaleTimeString('ru-RU',{hour12:false});
  d.innerHTML='<span class="t">'+now+'</span> <span class="'+cls+'">'+esc(txt)+'</span>';
  t.prepend(d);while(t.children.length>60)t.removeChild(t.lastChild);}
let twPrev={phase:null,deauth:0,hs:false,victims:0,run:false};
function twPulseLog(a,et){
  if(!et)return;
  const run=!!et.running;
  if(run&&!twPrev.run) twlog('ok','[*] EVIL TWIN запущен → цель '+(et.ssid||'?')+' '+(et.bssid||'')+' · ch'+et.ch);
  if(!run&&twPrev.run) twlog('wk','[=] EVIL TWIN остановлен');
  if(run&&et.phase!==twPrev.phase) twlog('ok','[>] ФАЗА → '+(PH[et.phase]||et.phase));
  if(run&&twPrev.run&&a&&a.deauth){
    const d=(a.deauthSent||0)-twPrev.deauth;
    if(d>0) twlog('op','→ DEAUTH ×'+d+' кадров → '+(et.bssid||'цель')+'  (всего '+a.deauthSent+')');
  }
  if(et.handshake&&!twPrev.hs) twlog('ok','✓ EAPOL рукопожатие захвачено (M1+M2) — проверяемо/взламываемо');
  if((et.victims||0)>twPrev.victims) twlog('wk','• жертва подключилась к клону (всего '+et.victims+')');
  twPrev={phase:et.phase,deauth:(a&&a.deauthSent!=null)?a.deauthSent:twPrev.deauth,
          hs:!!et.handshake,victims:et.victims||0,run};
}
async function twPulse(){
  if(currentTab()!=='twin')return;              // only poll while the operator watches
  let a=null,et=null;
  try{a=await j('/api/attack/status',{silent:true});}catch(e){}
  try{et=await j('/api/eviltwin/status',{silent:true});}catch(e){}
  twPulseLog(a,et);
}
setInterval(twPulse,800);
async function twEvidence(){try{const d=await j('/api/eviltwin/evidence',{silent:true});
  $('#twEvSt').textContent='перехвачено паролей: '+d.count+(d.handshake?' · рукопожатие захвачено (можно проверить)':' · рукопожатие ещё не захвачено');
  const pr=r=>r==='correct'?'<span class="s-hi">✓ ВЕРНО</span>':r==='wrong'?'<span class="s-lo">✗ неверно</span>':r==='captured'?'<span class="s-mid">ожидает проверки</span>':'<span class="s-mid">? не проверено</span>';
  $('#twRows').innerHTML=(d.rows||[]).slice().reverse().map(x=>
    `<tr><td>${(x.t/1000|0)}с</td><td class="mac">${x.mac}</td><td class="mac">${(x.pass||'').replace(/</g,'&lt;')||'—'}</td><td>${pr(x.result)}</td></tr>`).join('');}catch(e){}}

// ---- pmkid ------------------------------------------------------------------
$('#pmStart').onclick=()=>busy($('#pmStart'),async()=>{
  const r=await j('/api/pmkid/start?'+qs({bssid:$('#pmB').value,ssid:$('#pmSsid').value,ch:$('#pmC').value}));
  if(r.ok){$('#pmSt').innerHTML='<span class="on-txt">● захват + деаут… ждём M1 от точки</span>';toast('Захват PMKID запущен');}
  else{$('#pmSt').textContent='ошибка: неверный BSSID / SSID / канал';toast('Ошибка запуска','err');}});
$('#pmStop').onclick=async()=>{await j('/api/pmkid/stop');$('#pmSt').textContent='остановлено';toast('PMKID остановлен','warn');};
$('#pmHc').onclick=()=>{location.href='/api/pmkid/export.hc22000';};
let pmWasCap=false;
function renderPm(d){
  $('#pmStats').innerHTML=[['Статус',d.running?(d.captured?'✓ пойман':'захват…'):'стоп'],['Канал',d.ch],
    ['M1 кадров',d.m1seen],['PMKID',d.captured?'✓':'—']]
    .map(([k,v])=>`<div class="stat"><div class="k">${k}</div><div class="v">${v}</div></div>`).join('');
  if(d.captured){
    $('#pmHash').innerHTML='<b>PMKID:</b> '+d.pmkid+' <button class="copy" id="pmCopy">копировать</button>'+
      '<br><b>AP:</b> '+d.ap+' <b>STA:</b> '+d.sta+'<br>hashcat -m 22000 (кнопка HC22000 для экспорта)';
    const cb=$('#pmCopy'); if(cb)cb.onclick=()=>copy(d.pmkid);
    if(!pmWasCap){toast('✓ PMKID пойман');pmWasCap=true;}
  }else{$('#pmHash').innerHTML='';pmWasCap=false;}
}

// ---- portal -----------------------------------------------------------------
$('#pStart').onclick=()=>busy($('#pStart'),async()=>{
  const r=await j('/api/portal/start?'+qs({ssid:$('#pSsid').value,tmpl:$('#pTmpl').value}));
  if(r.ok){$('#pSt').innerHTML='<span class="on-txt">● портал запущен — переподключитесь к открытой сети, управление на /panel</span>';
    try{localStorage.setItem('rp_portal',$('#pSsid').value);}catch(e){}toast('Портал запущен');}
  else{$('#pSt').textContent='ошибка';toast('Ошибка','err');}
  tick();});
$('#pStop').onclick=async()=>{await j('/api/portal/stop');$('#pSt').textContent='остановлено';
  try{localStorage.removeItem('rp_portal');}catch(e){}toast('Портал остановлен','warn');tick();};

// ---- ble --------------------------------------------------------------------
$('#blScan').onclick=()=>busy($('#blScan'),async()=>{try{await j('/api/ble/scan/start?'+qs({secs:$('#blSecs').value}));}catch(e){}
  $('#blSt').textContent='сканирование…';const dl=Date.now()+($('#blSecs').value*1000+8000);
  const poll=async()=>{let d=null;try{d=await j('/api/ble/scan/results',{silent:true});}catch(e){}
    if(d){$('#blRows').innerHTML=(d.devices||[]).sort((a,b)=>b.rssi-a.rssi).map(x=>
      `<tr><td>${x.name}</td><td class="mac">${x.mac}</td><td class="${sig(x.rssi)}">${x.rssi}</td></tr>`).join('');
      $('#blSt').textContent=(d.running?'сканирование… ':'готово · ')+d.count+' устройств';
      if(!d.running)return;}
    if(Date.now()<dl)setTimeout(poll,1000);};setTimeout(poll,1200);});
$('#bsStart').onclick=()=>busy($('#bsStart'),async()=>{await j('/api/ble/spam/start?'+qs({secs:$('#bsSecs').value}));toast('BLE-спам запущен');tick();});
$('#bsStop').onclick=async()=>{await j('/api/ble/spam/stop');toast('BLE-спам остановлен','warn');tick();};
function renderBle(d){
  $('#bsSt').innerHTML=d.spam?`<span class="on-txt">● спам · ${d.spamSent} маяков</span>`:'остановлено';
}

// ---- logs -------------------------------------------------------------------
async function logs(){try{const d=await j('/api/portal/creds');
  $('#lgSt').textContent='перехвачено: '+d.count;
  $('#lgRows').innerHTML=(d.creds||[]).reverse().map(x=>
    `<tr><td>${x.user}</td><td>${x.pass}</td><td class="mac">${x.ip}</td></tr>`).join('');}catch(e){}}
$('#lgRef').onclick=logs;
$('#lgClr').onclick=async()=>{if(confirm('Очистить перехваченные данные?')){await j('/api/portal/clear');toast('Очищено','warn');logs();}};

// ---- wids / defense ---------------------------------------------------------
$('#wScan').onclick=()=>busy($('#wScan'),async()=>{
  $('#wList').innerHTML='';$('#wSt').textContent='сканирование эфира…';
  try{await j('/api/scan');}catch(e){}
  const dl=Date.now()+16000;   // the scan briefly drops the softAP; allow the phone to re-join
  const poll=async()=>{let s=null;try{s=await j('/api/scan/results',{silent:true});}catch(e){}
    if(s&&s.status==='done')return widsRender();
    if(Date.now()<dl)setTimeout(poll,800);else $('#wSt').textContent='скан не завершился, повторите';};
  setTimeout(poll,1000);});
async function widsRender(){
  let d=null;try{d=await j('/api/wids');}catch(e){}
  if(!d||d.status!=='done'){$('#wSt').textContent='нет данных скана';return;}
  if(!d.alerts.length){$('#wSt').innerHTML='<span class="on-txt">✓ двойников не обнаружено</span> · просканировано '+d.scanned+' точек';$('#wList').innerHTML='';return;}
  const sv=['ИНФО','ВНИМАНИЕ','ТРЕВОГА'],col=['#6b7280','#d97706','#dc2626'];
  $('#wSt').textContent='просканировано '+d.scanned+' точек · совпадений: '+d.alerts.length;
  $('#wList').innerHTML=d.alerts.map(a=>{
    const rows=a.bssids.map(b=>`<tr><td class="mac">${b.bssid}</td><td>${b.enc}</td><td>${b.ch}</td><td class="${sig(b.rssi)}">${b.rssi}</td></tr>`).join('');
    const label=a.kind==='open-clone'?'открытый клон защищённой сети':'одно имя на нескольких BSSID (возможно mesh)';
    return `<div class="card" style="border-left:4px solid ${col[a.sev]};margin-top:8px">`+
      `<b style="color:${col[a.sev]}">${sv[a.sev]}</b> — <b>${a.ssid}</b><br><small>${label} · ${a.count} точек</small>`+
      `<table style="margin-top:6px"><thead><tr><th>BSSID</th><th>Защита</th><th>Кан</th><th>RSSI</th></tr></thead><tbody>${rows}</tbody></table></div>`;
  }).join('');}

// ---- global status bar + single "stop everything" ---------------------------
function renderGlobal(a,et,pm,bl){
  const ops=[];
  if(a&&a.deauth)ops.push(['деаут','r-danger']);
  if(a&&a.beacon)ops.push(['маяки','r-warn']);
  if(et&&et.phase&&et.phase!=='idle')ops.push(['двойник','r-danger']);
  if(pm&&pm.running)ops.push(['pmkid','r-warn']);
  if(bl&&bl.spam)ops.push(['BLE-спам','r-warn']);
  if(localStorage.getItem('rp_portal'))ops.push(['портал','r-warn']);
  const h=$('#hStatus');
  if(ops.length){h.hidden=false;h.innerHTML=ops.map(([t,c])=>`<span class="run-pill ${c}">● ${t}</span>`).join('');
    $('#gStop').hidden=false;}
  else{h.hidden=true;h.innerHTML='';$('#gStop').hidden=true;}
}
$('#gStop').onclick=()=>busy($('#gStop'),async()=>{
  await Promise.allSettled(['/api/deauth/stop','/api/beacon/stop','/api/sniffer/stop',
    '/api/eviltwin/stop','/api/pmkid/stop','/api/ble/spam/stop','/api/portal/stop'].map(u=>j(u,{retry:1,silent:true})));
  deauthEnd=0; try{localStorage.removeItem('rp_portal');}catch(e){}
  toast('Все операции остановлены','warn'); tick();
});

// ---- unified poll: one pass updates the global bar and the active tab -------
async function tick(){
  let a={},et={},pm={},bl={};
  try{a=await j('/api/attack/status',{silent:true});}catch(e){}
  try{et=await j('/api/eviltwin/status',{silent:true});}catch(e){}
  try{pm=await j('/api/pmkid/status',{silent:true});}catch(e){}
  try{bl=await j('/api/ble/status',{silent:true});}catch(e){}
  renderGlobal(a,et,pm,bl);
  const t=currentTab();
  if(t==='attack'){renderAtk(a);sfStatus();}
  else if(t==='twin'){renderTw(et);twEvidence();}
  else if(t==='pmkid'){renderPm(pm);}
  else if(t==='ble'){renderBle(bl);}
}

// ---- turn the long per-tab explainers into collapsible details --------------
function foldWarnings(){
  $$('.card .warn').forEach(w=>{
    const d=document.createElement('details'); d.className='info';
    const s=document.createElement('summary'); s.textContent='ℹ Зачем это и как работает';
    const body=document.createElement('div'); body.className='ibody'; body.innerHTML=w.innerHTML;
    d.appendChild(s); d.appendChild(body);
    w.replaceWith(d);
  });
}

// ---- boot -------------------------------------------------------------------
(function boot(){
  foldWarnings();
  loadTarget();
  // restore last scan so dropdowns / target survive a reload
  try{const s=JSON.parse(localStorage.getItem('rp_scan')||'null'); if(s&&s.length){lastScan=s;renderScan();}}catch(e){}
  applyTarget();
  // restore active tab
  let t='recon'; try{t=localStorage.getItem('rp_tab')||'recon';}catch(e){}
  if($('#t-'+t)) showTab(t);
  // first-run hint
  try{if(!localStorage.getItem('rp_seen')){localStorage.setItem('rp_seen','1');
    setTimeout(()=>toast('Начните: РАЗВЕДКА → СКАН → кнопка «ЦЕЛЬ» у сети'),600);}}catch(e){}
  info(); setInterval(info,4000);
  tick(); setInterval(tick,2500);
})();
</script>
</body>
</html>
)HTMLPAGE";
