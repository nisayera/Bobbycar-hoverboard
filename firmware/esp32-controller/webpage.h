// webpage.h - Handy-Seite des ESP32-Controllers (wird unter http://192.168.4.1 ausgeliefert)
// Dieselbe Datei nutzt der Simulator in tools/esp32-sim.
#pragma once
#include <Arduino.h>

static const char WEBPAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0e1116">
<title>Bobbycar</title>
<style>
:root{--bg:#0e1116;--card:#171b22;--card2:#1d222b;--line:#272d38;--fg:#eef1f5;--mut:#8a93a3;--ok:#4ade80;--warn:#fbbf24;--bad:#f87171;--acc:#38bdf8;--rev:#f59e0b}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.35 -apple-system,BlinkMacSystemFont,"SF Pro Text","Segoe UI",Roboto,sans-serif}
body{padding:calc(env(safe-area-inset-top) + 10px) 12px calc(env(safe-area-inset-bottom) + 84px);max-width:560px;margin:auto}
header{display:flex;align-items:center;gap:10px;margin:2px 2px 12px}
header h1{font-size:22px;margin:0;letter-spacing:-.02em;flex:1}
.dot{width:10px;height:10px;border-radius:50%;background:var(--mut);box-shadow:0 0 0 3px rgba(255,255,255,.04)}
.pill{padding:5px 11px;border-radius:99px;font-size:12px;font-weight:700;letter-spacing:.04em;background:#232934;color:var(--mut)}
.card{background:var(--card);border:1px solid var(--line);border-radius:18px;padding:16px;margin-bottom:12px}
.card h2{font-size:12px;color:var(--mut);text-transform:uppercase;letter-spacing:.08em;margin:0 0 12px;font-weight:700}
.tab{display:none}.tab.on{display:block}
/* Tacho */
.gauge{position:relative;width:100%;max-width:340px;margin:0 auto}
.gauge svg{width:100%;display:block}
.gauge .num{position:absolute;left:0;right:0;top:46%;text-align:center}
.gauge .num b{display:block;font-size:64px;font-weight:800;letter-spacing:-.04em;line-height:1;font-variant-numeric:tabular-nums}
.gauge .num span{color:var(--mut);font-size:13px}
.chips{display:flex;justify-content:center;gap:8px;margin-top:6px}
.chip{min-width:46px;text-align:center;padding:7px 10px;border-radius:12px;background:var(--card2);border:1px solid var(--line);color:var(--mut);font-weight:700}
.chip.on{background:#123044;border-color:var(--acc);color:var(--acc)}
.chip.rev.on{background:#3a2a0b;border-color:var(--rev);color:var(--rev)}
/* Sollwert */
.out{position:relative;height:12px;background:#0b0d11;border-radius:6px;margin-top:14px;overflow:hidden}
.out i{position:absolute;top:0;bottom:0;left:50%;width:0;background:var(--acc);border-radius:6px}
.out:after{content:"";position:absolute;left:50%;top:0;bottom:0;width:2px;background:#3a4250}
.row2{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.mini{background:var(--card);border:1px solid var(--line);border-radius:18px;padding:14px}
.mini .k{color:var(--mut);font-size:12px;text-transform:uppercase;letter-spacing:.06em;font-weight:700}
.mini .v{font-size:26px;font-weight:800;margin-top:4px;font-variant-numeric:tabular-nums}
.mini .s{color:var(--mut);font-size:13px;margin-top:2px}
.bat{height:10px;background:#0b0d11;border-radius:5px;margin-top:10px;overflow:hidden}.bat i{display:block;height:100%;width:0;background:var(--ok);border-radius:5px}
.amp{height:6px;background:#0b0d11;border-radius:3px;margin-top:8px;overflow:hidden}.amp i{display:block;height:100%;width:0;background:var(--acc)}
.note{font-size:13px;color:var(--warn);margin-top:10px;display:none}
/* Einstellen */
.presets{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.presets button{margin:0;padding:12px 6px;font-size:14px}
.presets small{display:block;color:var(--mut);font-weight:500;font-size:11px;margin-top:2px}
.sl{margin:16px 0 2px}
.sl .t{display:flex;justify-content:space-between;align-items:baseline;font-size:15px}
.sl .t b{font-variant-numeric:tabular-nums;color:var(--acc)}
.sl .h{color:var(--mut);font-size:12px;margin-top:2px}
input.num{width:100%;margin:6px 0 0;padding:8px 10px;background:#0d1117;color:inherit;border:1px solid #2a313c;border-radius:8px;font:inherit}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:30px;background:transparent;margin:4px 0 0}
input[type=range]::-webkit-slider-runnable-track{height:6px;background:#2a313c;border-radius:3px}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:26px;height:26px;border-radius:50%;background:#fff;margin-top:-10px;box-shadow:0 2px 6px rgba(0,0,0,.5)}
input[type=range]::-moz-range-track{height:6px;background:#2a313c;border-radius:3px}
input[type=range]::-moz-range-thumb{width:24px;height:24px;border-radius:50%;background:#fff;border:0}
.sw{display:flex;justify-content:space-between;align-items:center;padding:12px 0;border-top:1px solid var(--line)}
.sw:first-of-type{border-top:0}
.tg{position:relative;width:52px;height:32px;flex:none}.tg input{opacity:0;width:0;height:0}
.tg span{position:absolute;inset:0;background:#2a313c;border-radius:16px;transition:.2s}
.tg span:before{content:"";position:absolute;width:26px;height:26px;left:3px;top:3px;background:#fff;border-radius:50%;transition:.2s}
.tg input:checked+span{background:var(--ok)}.tg input:checked+span:before{transform:translateX(20px)}
button{width:100%;padding:14px;margin-top:10px;border-radius:14px;border:1px solid #333b48;background:#232934;color:var(--fg);font:inherit;font-weight:700}
button:active{transform:scale(.98)}
button.p{background:var(--acc);border-color:var(--acc);color:#04202e}
button.w{background:transparent;border-color:#5a3a3a;color:var(--bad)}
.save{position:sticky;bottom:calc(env(safe-area-inset-bottom) + 76px);z-index:2;display:none;margin-top:4px}
.save.on{display:block}
/* Kalibrieren */
.cal{position:relative;height:44px;background:#0b0d11;border-radius:12px;margin:12px 0 6px;overflow:hidden}
.cal i{position:absolute;top:0;bottom:0;left:0;width:0;background:linear-gradient(90deg,#155e75,var(--acc))}
.cal .m{position:absolute;top:18px;bottom:0;width:3px;margin-left:-1px}
.cal .lab{position:absolute;top:3px;font-size:10px;font-weight:700;color:#cfd6e0;transform:translateX(-50%);background:rgba(11,13,17,.75);padding:1px 5px;border-radius:5px}
.step{display:flex;gap:12px;align-items:flex-start;margin-top:12px}
.step b{flex:none;width:26px;height:26px;border-radius:50%;background:#232934;display:grid;place-items:center;font-size:13px}
input[type=password]{width:100%;background:#0b0d11;color:var(--fg);border:1px solid var(--line);border-radius:12px;padding:13px;font:inherit}
.kv{display:flex;justify-content:space-between;padding:8px 0;border-top:1px solid var(--line);font-size:14px}.kv:first-of-type{border-top:0}
.kv span{color:var(--mut)}.kv b{font-variant-numeric:tabular-nums}
/* Navigation */
nav{position:fixed;left:0;right:0;bottom:0;background:rgba(14,17,22,.92);backdrop-filter:blur(12px);-webkit-backdrop-filter:blur(12px);border-top:1px solid var(--line);
 display:flex;justify-content:center;padding:6px 8px calc(env(safe-area-inset-bottom) + 6px);z-index:5}
nav a{flex:1;max-width:140px;text-align:center;color:var(--mut);text-decoration:none;font-size:11px;font-weight:700;padding:6px 0;border-radius:12px}
nav a svg{display:block;margin:0 auto 3px;width:24px;height:24px;stroke:currentColor;fill:none;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
nav a.on{color:var(--acc);background:#13202b}
#toast{position:fixed;left:50%;top:calc(env(safe-area-inset-top) + 56px);transform:translateX(-50%) translateY(-20px);opacity:0;background:#2a313c;color:var(--fg);
 padding:11px 16px;border-radius:12px;font-size:14px;font-weight:600;transition:.25s;z-index:9;max-width:90%;text-align:center;pointer-events:none}
#toast.on{opacity:1;transform:translateX(-50%) translateY(0)}
#toast.bad{background:#4a1f1f}
/* Wheelie */
.wh{display:flex;align-items:center;gap:12px;margin-top:12px;padding:10px 12px;border-radius:14px;background:var(--card2);border:1px solid var(--line);font-size:14px}
.wh b{font-variant-numeric:tabular-nums}.wh .lvl{flex:1;height:8px;background:#0b0d11;border-radius:4px;overflow:hidden}.wh .lvl i{display:block;height:100%;width:100%;background:var(--ok)}
.axes{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;margin-top:8px}.axes button{margin:0;padding:10px 4px;font-size:14px}.axes button.on{background:#123044;border-color:var(--acc);color:var(--acc)}
.tilt{display:flex;justify-content:space-between;align-items:baseline;margin-top:6px}.tilt b{font-size:30px;font-weight:800;font-variant-numeric:tabular-nums}
</style></head><body>
<header><div class="dot" id="dot"></div><h1>Bobbycar</h1><span class="pill" id="mode">...</span></header>

<!-- ============ FAHREN ============ -->
<section class="tab on" id="t-drive">
 <div id="simslot"></div>
 <div class="card">
  <div class="gauge">
   <svg viewBox="0 0 200 120" aria-hidden="true">
    <path d="M20 110 A80 80 0 0 1 180 110" stroke="#232934" stroke-width="14" fill="none" stroke-linecap="round"/>
    <path id="arc" d="M20 110 A80 80 0 0 1 180 110" stroke="#38bdf8" stroke-width="14" fill="none" stroke-linecap="round" stroke-dasharray="251.3" stroke-dashoffset="251.3"/>
   </svg>
   <div class="num"><b id="spd">0</b><span>km/h (laut Platine)</span></div>
  </div>
  <div class="chips">
   <div class="chip" id="c1">1</div><div class="chip" id="c2">2</div><div class="chip" id="c3">3</div>
   <div class="chip rev" id="cr">R</div>
  </div>
  <div class="out"><i id="outbar"></i></div>
  <div style="display:flex;justify-content:space-between;color:var(--mut);font-size:12px;margin-top:6px"><span>rückwärts</span><span>Sollwert <b id="out" style="color:var(--fg)">0</b></span><span>vorwärts</span></div>
  <div class="wh" id="whbox" style="display:none"><span>Wheelie</span><b id="whst">-</b><div class="lvl"><i id="whlim"></i></div><b id="whpitch">-</b></div>
   <button class="p" id="armbtn" style="width:100%;margin-top:12px;padding:14px;font-size:16px" onclick="arm()">Scharf schalten</button>
  <div class="note" id="pend">Neue Einstellungen werden übernommen, sobald das Fahrzeug steht.</div>
 </div>
 <div class="row2">
  <div class="mini"><div class="k">Akku</div><div class="v" id="volt">-</div><div class="s" id="pct">keine Daten</div><div class="bat"><i id="batbar"></i></div></div>
  <div class="mini"><div class="k">Motoren</div>
   <div class="s" style="margin-top:6px">#0 <b id="a0" style="color:var(--fg)">-</b> <span id="s0"></span></div><div class="amp"><i id="ab0"></i></div>
   <div class="s" style="margin-top:8px">#1 <b id="a1" style="color:var(--fg)">-</b> <span id="s1"></span></div><div class="amp"><i id="ab1"></i></div>
  </div>
 </div>
</section>

<!-- ============ EINSTELLEN ============ -->
<section class="tab" id="t-set">
 <div class="card"><h2>Fahrprofil</h2>
  <div class="presets">
   <button onclick="preset(300,450,600,300,2500,1000)">Gemütlich<small>30/45/60 %</small></button>
   <button onclick="preset(500,750,1000,500,1500,800)">Normal<small>50/75/100 %</small></button>
   <button onclick="preset(700,900,1000,600,900,600)">Sport<small>70/90/100 %</small></button>
  </div>
 </div>
 <div class="card"><h2>Leistung</h2>
  <div class="h" style="margin-bottom:6px">Das Zahlenfeld unter jedem Regler nimmt jeden Wert, der Regler ist nur eine Hilfe. Es gibt keine Grenzen und keine Sicherheitsprüfung für diese Werte: 1000 = 100 % des Platinen-Befehls, mehr wird unverändert an die Platinen geschickt.</div>
  <div class="sl"><div class="t">Stufe 1 <span class="h">(braun)</span><b id="gear1v"></b></div><input type="range" id="gear1" min="50" max="1000" step="10"></div>
  <div class="sl"><div class="t">Stufe 2 <span class="h">(Mitte)</span><b id="gear2v"></b></div><input type="range" id="gear2" min="50" max="1000" step="10"></div>
  <div class="sl"><div class="t">Stufe 3 <span class="h">(weiß)</span><b id="gear3v"></b></div><input type="range" id="gear3" min="50" max="1000" step="10"></div>
  <div class="sl"><div class="t">Rückwärts max.<b id="reversev"></b></div><input type="range" id="reverse" min="50" max="1000" step="10"></div>
 </div>
 <div class="card"><h2>Fahrgefühl</h2>
  <div class="sl"><div class="t">Anfahren<b id="rampUpv"></b></div><div class="h">Zeit von 0 auf 100 % - länger = sanfter</div><input type="range" id="rampUp" min="200" max="10000" step="100"></div>
  <div class="sl"><div class="t">Ausrollen<b id="rampDownv"></b></div><div class="h">Zeit von 100 % auf 0 beim Loslassen</div><input type="range" id="rampDown" min="100" max="5000" step="100"></div>
  <div class="sl"><div class="t">Totzone<b id="deadzonev"></b></div><div class="h">so viel Gasweg passiert noch nichts</div><input type="range" id="deadzone" min="0" max="200" step="5"></div>
 </div>
 <div class="card"><h2>Motoren</h2>
  <div class="sw"><span>Motor #0 umkehren</span><label class="tg"><input type="checkbox" id="invLeft"><span></span></label></div>
  <div class="sw"><span>Motor #1 umkehren</span><label class="tg"><input type="checkbox" id="invRight"><span></span></label></div>
  <div class="h" style="color:var(--mut);font-size:12px">Im Fahrzeug müssen beide Räder bei Gas vorwärts drehen (Fahrzeug aufbocken und prüfen).</div>
 </div>
 <div class="card"><h2>Wheelie-Kontrolle</h2>
  <div class="sw"><span>Wheelie-Kontrolle ein<br><span class="h" style="color:var(--mut);font-size:12px">braucht den Lagesensor MPU-6050</span></span><label class="tg"><input type="checkbox" id="whOn"><span></span></label></div>
  <div class="tilt"><span class="h" style="color:var(--mut);font-size:13px">Neigung jetzt (+ = Front hoch)<br>Sensor: <b id="whimu" style="font-size:13px">-</b></span><b id="whnow">-</b></div>
  <div class="sl"><div class="t">Sensor-Achse nach vorn</div><div class="h">Aufdruck auf dem Modul. Test: Front anheben – die Neigung muss positiv werden.</div>
   <div class="axes"><button data-ax="0">+X</button><button data-ax="1">−X</button><button data-ax="2">+Y</button><button data-ax="3">−Y</button></div></div>
  <div class="sl"><div class="t">Modus</div>
   <div class="axes" style="grid-template-columns:1fr 1fr"><button data-md="0">Verhindern</button><button data-md="1">Halten</button></div>
   <div class="h" id="mdh"></div></div>
  <div id="hold-only">
   <div class="sl"><div class="t">Zielwinkel<b id="whTargetv"></b></div><div class="h">auf diesem Winkel hält der ESP32 die Front. Muss unter dem Kipppunkt deines Fahrzeugs liegen!</div><input type="range" id="whTarget" min="50" max="600" step="5"></div>
  </div>
  <div class="sl"><div class="t" id="whStartl">Greift ab<b id="whStartv"></b></div><div class="h" id="whStarth">ab dieser Neigung wird vorwärts Leistung weggenommen</div><input type="range" id="whStart" min="10" max="300" step="5"></div>
  <div id="prev-only">
   <div class="sl"><div class="t">Leistung 0 bei<b id="whFullv"></b></div><div class="h">bei dieser Neigung bekommt der Antrieb vorwärts nichts mehr</div><input type="range" id="whFull" min="30" max="450" step="5"></div>
  </div>
  <div class="sl"><div class="t">Wieder freigeben in<b id="whRecoverv"></b></div><div class="h">nach dem Aufsetzen bzw. Überschlag-Schutz langsam zurück auf volle Leistung</div><input type="range" id="whRecover" min="100" max="5000" step="100"></div>
  <div id="hold-tune">
   <h2 style="margin-top:18px">Feineinstellung Halten</h2>
   <div class="sl"><div class="t">Kraft (P)<b id="whKpv"></b></div><div class="h">wie stark auf Abweichung vom Ziel reagiert wird – zu hoch: zittert</div><input type="range" id="whKp" min="0" max="300" step="5"></div>
   <div class="sl"><div class="t">Nachführen (I)<b id="whKiv"></b></div><div class="h">gleicht bleibende Abweichung aus – zu hoch: schaukelt langsam</div><input type="range" id="whKi" min="0" max="300" step="5"></div>
   <div class="sl"><div class="t">Dämpfung (D)<b id="whKdv"></b></div><div class="h">bremst schnelles Hochkommen – zu hoch: zittert, zu niedrig: schießt übers Ziel</div><input type="range" id="whKd" min="0" max="100" step="1"></div>
   <div class="sl"><div class="t">Bremsen beim Überziehen<b id="whBrakev"></b></div><div class="h">0 = nie. Bremst der Motor, speist er in den Akku zurück – manche Akkus schalten dabei ab!</div><input type="range" id="whBrake" min="0" max="300" step="10"></div>
  </div>
  <button onclick="level()">Waagerecht speichern</button>
  <div class="h" style="color:var(--mut);font-size:12px;margin-top:8px">Fahrzeug auf ebenen Boden stellen, nicht bewegen, dann drücken. Achse/Ein erst mit „Änderungen speichern" übernehmen, dann waagerecht speichern.</div>
 </div>
 <div class="save" id="savebar"><button class="p" onclick="save()">Änderungen speichern</button></div>
</section>

<!-- ============ KALIBRIEREN ============ -->
<section class="tab" id="t-cal">
 <div class="card"><h2>Gasgriff</h2>
  <div class="cal" id="calbar"><i id="calfill"></i>
   <div class="m" id="mi" style="background:var(--ok)"></div><div class="lab" id="li">Leerlauf</div>
   <div class="m" id="mf" style="background:var(--warn)"></div><div class="lab" id="lf">Vollgas</div>
  </div>
  <div style="display:flex;justify-content:space-between;color:var(--mut);font-size:13px"><span>Rohwert jetzt: <b id="raw" style="color:var(--fg)">-</b></span><span>Leerlauf <b id="cidle">-</b> / Voll <b id="cfull">-</b></span></div>
  <button id="cbtn" onclick="calib(state.calib?'off':'on')">Kalibrieren starten</button>
  <div id="cbox" style="display:none">
   <div class="step"><b>1</b><div>Gas ganz loslassen, dann:<button onclick="calib('idle')">Leerlauf übernehmen</button></div></div>
   <div class="step"><b>2</b><div>Gas ganz aufdrehen und halten, dann:<button onclick="calib('full')">Vollgas übernehmen</button></div></div>
   <div class="step"><b>3</b><div>Gas loslassen und Kalibrieren beenden.</div></div>
  </div>
  <div class="h" style="color:var(--mut);font-size:12px;margin-top:10px">Während des Kalibrierens bekommen die Motoren immer 0.</div>
 </div>
</section>

<!-- ============ SYSTEM ============ -->
<section class="tab" id="t-sys">
 <div class="card"><h2>Werte</h2>
  <div class="kv"><span>Zustand</span><b id="k-mode">-</b></div>
  <div class="kv"><span>Antwort #0 / #1</span><b id="k-age">-</b></div>
  <div class="kv"><span>Spannung #0 / #1</span><b id="k-volt">-</b></div>
  <div class="kv"><span>Kilometerzähler #0 (Hall-Schritte)</span><b id="k-odo">-</b></div>
 </div>
 <div class="card"><h2>WLAN-Passwort</h2>
  <input type="password" id="pass" placeholder="neues Passwort, 8-32 Zeichen" autocomplete="new-password">
  <button onclick="setPass()">Passwort speichern</button>
  <div class="h" style="color:var(--mut);font-size:12px;margin-top:8px">Leer lassen und speichern = Start-Passwort. Gilt nach dem nächsten Neustart.</div>
 </div>
 <div class="card"><h2>Zurücksetzen</h2>
  <button class="w" onclick="defaults()">Werkseinstellungen (Passwort bleibt)</button>
 </div>
 <div class="card"><h2>Platinen flashen</h2>
  <div class="h" style="color:var(--mut);font-size:13px">Neue Firmware per SWD auf eine Hoverboard-Platine schreiben. Braucht die SWD-Drähte (#0: GPIO18/19, #1: GPIO21/22). Nur im Stillstand, Fahrzeug aufgebockt.</div>
  <div class="axes" style="grid-template-columns:1fr 1fr;margin-top:12px"><button data-fb="0">Platine #0</button><button data-fb="1">Platine #1</button></div>
  <button onclick="flProbe()">Verbindung testen</button>
  <input type="file" id="flfile" accept=".bin" style="margin-top:12px;width:100%;color:var(--mut)">
  <div class="sw" style="margin-top:10px"><span style="font-size:14px">Fahrzeug aufgebockt, richtige Datei für die gewählte Platine</span><label class="tg"><input type="checkbox" id="flok"><span></span></label></div>
  <button class="w" id="flgo" onclick="flStart()">Flashen</button>
  <div class="kv" style="margin-top:12px"><span>Status</span><b id="flst">-</b></div>
  <div class="wh" style="margin-top:6px"><div class="lvl"><i id="flbar" style="width:0%"></i></div><b id="flpct">0 %</b></div>
  <div class="h" id="flmsg" style="color:var(--mut);font-size:12px;margin-top:6px"></div>
 </div>
</section>

<nav>
 <a href="#" data-t="drive" class="on"><svg viewBox="0 0 24 24"><path d="M12 14l4-4"/><path d="M3.3 17a9 9 0 1 1 17.4 0"/></svg>Fahren</a>
 <a href="#" data-t="set"><svg viewBox="0 0 24 24"><path d="M4 21v-7M4 10V3M12 21v-9M12 8V3M20 21v-5M20 12V3M1 14h6M9 8h6M17 16h6"/></svg>Einstellen</a>
 <a href="#" data-t="cal"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 3"/></svg>Kalibrieren</a>
 <a href="#" data-t="sys"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.7 1.7 0 0 0 .3 1.8l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-1.8-.3 1.7 1.7 0 0 0-1 1.5V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-1.1-1.5 1.7 1.7 0 0 0-1.8.3l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1a1.7 1.7 0 0 0 .3-1.8 1.7 1.7 0 0 0-1.5-1H3a2 2 0 1 1 0-4h.1a1.7 1.7 0 0 0 1.5-1.1 1.7 1.7 0 0 0-.3-1.8l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1a1.7 1.7 0 0 0 1.8.3H9a1.7 1.7 0 0 0 1-1.5V3a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 1 1.5 1.7 1.7 0 0 0 1.8-.3l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0-.3 1.8V9a1.7 1.7 0 0 0 1.5 1H21a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.5 1z"/></svg>System</a>
</nav>
<div id="toast"></div>

<script>
const $=id=>document.getElementById(id);
const F=['gear1','gear2','gear3','reverse','rampUp','rampDown','deadzone','whStart','whFull','whRecover','whTarget','whKp','whKi','whKd','whBrake'];
let whAxis=0, whMode=0;
const WHT={HAELT:'HÄLT'};
const VMAX=20, ARC=251.3;
let state={calib:false}, loaded=false, dirty=false, lastOk=0, tt=null;
function toast(m,bad){const t=$('toast');t.textContent=m;t.className='on'+(bad?' bad':'');clearTimeout(tt);tt=setTimeout(()=>t.className='',2400);}
function fmt(id,v){if(id=='whStart'||id=='whFull'||id=='whTarget')return (v/10).toFixed(1)+'°';if(id=='whKp'||id=='whKi'||id=='whKd')return v;return (id.indexOf('ramp')==0||id=='whRecover')?(v/1000).toFixed(1)+' s':Math.round(v/10)+' %';}
function paintAx(){document.querySelectorAll('.axes button[data-ax]').forEach(b=>b.classList.toggle('on',+b.dataset.ax==whAxis));}
document.querySelectorAll('.axes button[data-ax]').forEach(b=>b.addEventListener('click',()=>{whAxis=+b.dataset.ax;paintAx();setDirty(true);}));
function paintMd(){document.querySelectorAll('.axes button[data-md]').forEach(b=>b.classList.toggle('on',+b.dataset.md==whMode));
 const h=whMode==1;$('hold-only').style.display=h?'':'none';$('hold-tune').style.display=h?'':'none';$('prev-only').style.display=h?'none':'';
 $('whStartl').firstChild.textContent=h?'Regler übernimmt ab':'Greift ab';
 $('whStarth').textContent=h?'ab dieser Neigung regelt der ESP32 auf den Zielwinkel, darunter volle Leistung zum Hochziehen':'ab dieser Neigung wird vorwärts Leistung weggenommen';
 $('mdh').textContent=h?'Front mit Gas hochziehen, der ESP32 hält sie auf dem Zielwinkel. Dein Gas bleibt die Obergrenze: loslassen = Front kommt runter. Über Ziel + 8° greift der Überschlag-Schutz.':'Hebt die Front ab, wird Leistung weggenommen, bis sie wieder unten ist.';}
document.querySelectorAll('.axes button[data-md]').forEach(b=>b.addEventListener('click',()=>{whMode=+b.dataset.md;paintMd();setDirty(true);}));
function setDirty(d){dirty=d;$('savebar').classList.toggle('on',d);}
// Zahlenfeld unter jedem Regler: nimmt jeden Wert, der Regler ist nur eine Hilfe (sein Bereich begrenzt nichts)
function val(id){return $(id+'n').value;}
function setVal(id,v){$(id+'n').value=v;$(id).value=v;$(id+'v').textContent=fmt(id,+v);}
F.forEach(id=>{const n=document.createElement('input');n.type='number';n.id=id+'n';n.className='num';n.step='any';n.inputMode='decimal';$(id).insertAdjacentElement('afterend',n);
 $(id).addEventListener('input',()=>{n.value=$(id).value;$(id+'v').textContent=fmt(id,+n.value);setDirty(true);});
 n.addEventListener('input',()=>{if(n.value===''||isNaN(+n.value))return;$(id).value=n.value;$(id+'v').textContent=fmt(id,+n.value);setDirty(true);});});
['invLeft','invRight','whOn'].forEach(id=>$(id).addEventListener('change',()=>setDirty(true)));
document.querySelectorAll('nav a').forEach(a=>a.addEventListener('click',e=>{e.preventDefault();
 document.querySelectorAll('nav a').forEach(x=>x.classList.toggle('on',x==a));
 document.querySelectorAll('.tab').forEach(t=>t.classList.toggle('on',t.id=='t-'+a.dataset.t));window.scrollTo(0,0);}));
function post(path,data){return fetch(path,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(data||{})}).then(r=>r.json());}
function fill(s){F.forEach(id=>{if(s[id]===undefined)return;setVal(id,s[id]);});$('invLeft').checked=!!s.invLeft;$('invRight').checked=!!s.invRight;
 $('whOn').checked=!!s.whOn;whAxis=s.whAxis||0;paintAx();whMode=s.whMode||0;paintMd();}
function preset(g1,g2,g3,r,up,dn){[['gear1',g1],['gear2',g2],['gear3',g3],['reverse',r],['rampUp',up],['rampDown',dn]].forEach(([id,v])=>setVal(id,v));setDirty(true);toast('Profil gewählt – jetzt speichern');}
function fresh(t){return t.age<1000;}
async function poll(){
 try{const d=await (await fetch('/api/status',{cache:'no-store'})).json();state=d;lastOk=Date.now();
  const m=$('mode');m.textContent=d.mode;const col=d.mode=='BEREIT'?'var(--ok)':(d.mode=='FEHLER'?'var(--bad)':'var(--warn)');
  m.style.color=col;m.style.background=d.mode=='BEREIT'?'#0f2a1a':(d.mode=='FEHLER'?'#2e1515':'#2e2410');$('dot').style.background='var(--ok)';
  const sp=fresh(d.t0)?Math.abs(d.t0.speed):0;$('spd').textContent=sp<10?sp.toFixed(1):Math.round(sp);
  const arc=$('arc');arc.style.strokeDashoffset=ARC*(1-Math.min(1,sp/VMAX));arc.style.stroke=d.out<0?'var(--rev)':'var(--acc)';
  [1,2,3].forEach(g=>$('c'+g).classList.toggle('on',d.gear==g));$('cr').classList.toggle('on',!!d.rev);
  const ob=$('outbar'),w=Math.abs(d.out)/20;ob.style.width=w+'%';ob.style.left=d.out<0?(50-w)+'%':'50%';ob.style.background=d.out<0?'var(--rev)':'var(--acc)';$('out').textContent=d.out;
  const v=fresh(d.t0)?d.t0.volt:(fresh(d.t1)?d.t1.volt:0);
  if(v){const p=Math.max(0,Math.min(100,Math.round((v-30)/12*100)));$('volt').textContent=v.toFixed(1)+' V';$('pct').textContent='ca. '+p+' %';
   const b=$('batbar');b.style.width=p+'%';b.style.background=p>40?'var(--ok)':(p>15?'var(--warn)':'var(--bad)');}
  else{$('volt').textContent='-';$('pct').textContent='keine Daten';$('batbar').style.width='0';}
  [0,1].forEach(i=>{const t=d['t'+i];$('a'+i).textContent=fresh(t)?t.amp.toFixed(1)+' A':'-';$('s'+i).textContent=fresh(t)?'':'(keine Antwort)';
   $('ab'+i).style.width=fresh(t)?Math.min(100,Math.abs(t.amp)/15*100)+'%':'0';});
  $('pend').style.display=d.pending?'block':'none';
  const ab=$('armbtn');ab.textContent=d.armed?'Sperren (Fahrzeug ist scharf)':'Scharf schalten';ab.className=d.armed?'':'p';
  const fl=d.fl;
  if(fl&&(fl.active||fl.st!='BEREIT')){$('flst').textContent=fl.st+(fl.board>=0?' (#'+fl.board+')':'');
   $('flst').style.color=fl.st=='FERTIG'?'var(--ok)':(fl.st=='FEHLER'?'var(--bad)':'var(--acc)');
   $('flbar').style.width=fl.pct+'%';$('flpct').textContent=fl.pct+' %';$('flmsg').textContent=fl.msg;$('flgo').disabled=fl.active;}
  // Wheelie
  const wh=d.wh;
  if(wh){const on=wh.st!='AUS';$('whbox').style.display=on?'flex':'none';$('whst').textContent=WHT[wh.st]||wh.st;
   const wc=wh.st=='BEREIT'?'var(--ok)':(wh.st=='GREIFT'?'var(--warn)':(wh.st=='HAELT'?'var(--acc)':'var(--bad)'));$('whst').style.color=wc;
   $('whlim').style.width=(wh.limit/10)+'%';$('whlim').style.background=wh.limit>=999?'var(--ok)':(wh.limit>300?'var(--warn)':'var(--bad)');
   $('whpitch').textContent=wh.imu?wh.pitch.toFixed(1)+'°':'-';$('whnow').textContent=wh.imu?(wh.pitch>0?'+':'')+wh.pitch.toFixed(1)+'°':'-';
   $('whimu').textContent=wh.imu?'ok':'nicht gefunden';$('whimu').style.color=wh.imu?'var(--ok)':'var(--bad)';}
  // Kalibrieren
  $('raw').textContent=d.raw;$('cidle').textContent=d.settings.idleRaw;$('cfull').textContent=d.settings.fullRaw;
  const pct=x=>Math.min(100,x/3600*100);$('calfill').style.width=pct(d.raw)+'%';
  [['mi','li',d.settings.idleRaw],['mf','lf',d.settings.fullRaw]].forEach(([m,l,x])=>{$(m).style.left=pct(x)+'%';$(l).style.left=pct(x)+'%';});
  $('cbtn').textContent=d.calib?'Kalibrieren beenden':'Kalibrieren starten';$('cbtn').className=d.calib?'p':'';$('cbox').style.display=d.calib?'':'none';
  // System
  const ag=t=>t.age>99999?'nie':(fresh(t)?'ok':Math.round(t.age/1000)+' s alt');
  $('k-mode').textContent=d.mode;$('k-age').textContent=ag(d.t0)+' / '+ag(d.t1);
  $('k-volt').textContent=(fresh(d.t0)?d.t0.volt.toFixed(1):'-')+' / '+(fresh(d.t1)?d.t1.volt.toFixed(1):'-')+' V';$('k-odo').textContent=d.t0.odom;
  if(!loaded||!dirty){fill(d.settings);loaded=true;}
 }catch(e){if(Date.now()-lastOk>1500){$('mode').textContent='KEINE VERBINDUNG';$('mode').style.color='var(--bad)';$('dot').style.background='var(--bad)';}}
}
setInterval(poll,400);poll();
async function save(){const d={};F.forEach(id=>{const v=val(id);if(v!==''&&!isNaN(+v))d[id]=v;});d.invLeft=$('invLeft').checked?1:0;d.invRight=$('invRight').checked?1:0;d.whOn=$('whOn').checked?1:0;d.whAxis=whAxis;d.whMode=whMode;
 try{const r=await post('/api/settings',d);setDirty(false);toast(r.msg||'gespeichert');}catch(e){toast('Speichern fehlgeschlagen',1);}}
async function arm(){try{const r=await post('/api/arm',{on:state.armed?0:1});toast(r.msg||'',!r.ok);poll();}catch(e){toast('keine Verbindung',1);}}
async function calib(w){try{const r=await post('/api/calib',{what:w});if(r.msg)toast(r.msg,!r.ok);}catch(e){toast('keine Verbindung',1);}}
async function level(){try{const r=await post('/api/level');toast(r.msg||'',!r.ok);}catch(e){toast('keine Verbindung',1);}}
let flBoard=0;
function paintFb(){document.querySelectorAll('.axes button[data-fb]').forEach(b=>b.classList.toggle('on',+b.dataset.fb==flBoard));}
document.querySelectorAll('.axes button[data-fb]').forEach(b=>b.addEventListener('click',()=>{flBoard=+b.dataset.fb;paintFb();}));paintFb();
async function flProbe(){try{const r=await post('/api/flashprobe',{board:flBoard});toast(r.msg||'',!r.ok);$('flmsg').textContent=r.msg||'';}catch(e){toast('keine Verbindung',1);}}
async function flStart(){
 const f=$('flfile').files[0];
 if(!f){toast('erst eine .bin-Datei wählen',1);return;}
 if(!$('flok').checked){toast('erst bestätigen: aufgebockt, richtige Datei',1);return;}
 const m=f.name.match(/#\s*([01])/);
 if(m&&+m[1]!=flBoard){toast('Datei ist für #'+m[1]+', gewählt ist #'+flBoard,1);return;}
 if(f.size>65536){toast('Datei zu groß (max. 64 KB)',1);return;}
 const fd=new FormData();fd.append('fw',f,f.name);
 $('flmsg').textContent='lade hoch …';
 try{const r=await (await fetch('/api/flash?board='+flBoard,{method:'POST',body:fd})).json();toast(r.msg||'',!r.ok);$('flmsg').textContent=r.msg||'';$('flok').checked=false;}
 catch(e){toast('Hochladen fehlgeschlagen',1);}
}
async function setPass(){try{const r=await post('/api/password',{pass:$('pass').value});toast(r.msg||'',!r.ok);$('pass').value='';}catch(e){toast('keine Verbindung',1);}}
async function defaults(){if(!confirm('Alle Einstellungen auf Werkseinstellung?'))return;try{const r=await post('/api/defaults');setDirty(false);loaded=false;toast(r.msg||'');}catch(e){toast('keine Verbindung',1);}}
</script></body></html>)HTML";
