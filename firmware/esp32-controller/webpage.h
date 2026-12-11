// webpage.h - Handy-Seite des ESP32-Controllers (wird unter http://192.168.4.1 ausgeliefert)
#pragma once
#include <Arduino.h>

static const char WEBPAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Bobbycar</title>
<style>
:root{--bg:#121519;--card:#1c2026;--line:#2d333c;--fg:#e8ebef;--mut:#8d95a3;--ok:#5fd38a;--warn:#ffcf5c;--bad:#ff7b7b;--acc:#4ea1ff}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.4 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;padding:12px;max-width:560px;margin:auto}
h1{font-size:20px;margin:4px 0 12px}h2{font-size:13px;color:var(--mut);text-transform:uppercase;letter-spacing:.05em;margin:0 0 10px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:14px;margin-bottom:12px}
.big{font-size:40px;font-weight:700;line-height:1}.unit{font-size:16px;color:var(--mut);font-weight:400}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}.k{color:var(--mut);font-size:13px}.v{font-size:20px;font-weight:600}
.bar{height:14px;background:#0d0f12;border-radius:7px;overflow:hidden;margin-top:6px}.bar>div{height:100%;background:var(--acc);width:0}
.pill{display:inline-block;padding:3px 10px;border-radius:99px;background:#2a3039;font-size:13px;font-weight:600}
label{display:block;margin:10px 0 4px;color:var(--mut);font-size:14px}
.row{display:flex;gap:10px;align-items:center}.row input[type=range]{flex:1}
input[type=range]{width:100%}input[type=number],input[type=text],input[type=password]{width:100%;background:#0d0f12;color:var(--fg);border:1px solid var(--line);border-radius:8px;padding:10px;font:inherit}
.val{min-width:64px;text-align:right;font-weight:600}
button{width:100%;padding:13px;margin-top:10px;border-radius:10px;border:1px solid #3a414d;background:#2b313b;color:var(--fg);font:inherit;font-weight:600}
button.p{background:#2f5d8a;border-color:#3f74a8}button.w{background:#6b4a14;border-color:#8a6420}
.msg{margin-top:8px;font-size:14px;color:var(--warn);min-height:1em}.chk{display:flex;gap:10px;align-items:center;margin-top:10px;color:var(--fg)}
.chk input{width:22px;height:22px}
</style></head><body>
<h1>Bobbycar <span class="pill" id="mode">...</span></h1>

<div class="card">
 <div class="grid">
  <div><div class="k">Geschwindigkeit (Wert der Platine)</div><div class="big" id="spd">-</div></div>
  <div><div class="k">Akku</div><div class="big" id="volt">-<span class="unit"> V</span></div><div class="k" id="pct"></div></div>
  <div><div class="k">Strom #0 / #1</div><div class="v" id="amp">-</div></div>
  <div><div class="k">Stufe / Richtung</div><div class="v" id="gear">-</div></div>
 </div>
 <div class="k" style="margin-top:12px">Sollwert an die Motoren: <b id="out">0</b></div>
 <div class="bar"><div id="outbar"></div></div>
 <div class="k" style="margin-top:8px">Gasgriff (Rohwert): <b id="raw">-</b> &nbsp; Antwort #0: <b id="age0">-</b> &nbsp; #1: <b id="age1">-</b></div>
 <div class="msg" id="pend"></div>
</div>

<div class="card">
 <h2>Leistung</h2>
 <label>Stufe 1 (braun)</label><div class="row"><input type="range" id="gear1" min="50" max="1000" step="10"><span class="val" id="gear1v"></span></div>
 <label>Stufe 2 (Mitte)</label><div class="row"><input type="range" id="gear2" min="50" max="1000" step="10"><span class="val" id="gear2v"></span></div>
 <label>Stufe 3 (weiss)</label><div class="row"><input type="range" id="gear3" min="50" max="1000" step="10"><span class="val" id="gear3v"></span></div>
 <label>Rueckwaerts maximal</label><div class="row"><input type="range" id="reverse" min="50" max="1000" step="10"><span class="val" id="reversev"></span></div>
 <h2 style="margin-top:16px">Fahrgefuehl</h2>
 <label>Anfahren: 0 auf 100 % in</label><div class="row"><input type="range" id="rampUp" min="200" max="10000" step="100"><span class="val" id="rampUpv"></span></div>
 <label>Gas weg: 100 % auf 0 in</label><div class="row"><input type="range" id="rampDown" min="100" max="5000" step="100"><span class="val" id="rampDownv"></span></div>
 <label>Totzone am Gasgriff</label><div class="row"><input type="range" id="deadzone" min="0" max="200" step="5"><span class="val" id="deadzonev"></span></div>
 <div class="chk"><input type="checkbox" id="invLeft"> Motor #0 umkehren</div>
 <div class="chk"><input type="checkbox" id="invRight"> Motor #1 umkehren</div>
 <button class="p" onclick="save()">Speichern</button>
 <div class="msg" id="smsg"></div>
</div>

<div class="card">
 <h2>Gasgriff kalibrieren</h2>
 <div class="k">Im Kalibriermodus bekommen die Motoren immer 0. Leerlauf: <b id="cidle">-</b>, Vollgas: <b id="cfull">-</b></div>
 <button id="cbtn" onclick="calib(state.calib?'off':'on')">Kalibriermodus starten</button>
 <div id="cbox" style="display:none">
  <button onclick="calib('idle')">1. Gas losgelassen &rarr; Leerlauf uebernehmen</button>
  <button onclick="calib('full')">2. Gas ganz aufgedreht &rarr; Vollgas uebernehmen</button>
 </div>
 <div class="msg" id="cmsg"></div>
</div>

<div class="card">
 <h2>WLAN-Passwort</h2>
 <input type="password" id="pass" placeholder="neues Passwort (8-32 Zeichen, leer = Start-Passwort)">
 <button onclick="setPass()">Passwort speichern</button>
 <div class="msg" id="pmsg"></div>
 <button class="w" onclick="defaults()">Werkseinstellungen (Passwort bleibt)</button>
</div>

<script>
const F=['gear1','gear2','gear3','reverse','rampUp','rampDown','deadzone'];
let state={}, loaded=false, dirty=false;
function fmt(id,v){if(id.indexOf('ramp')==0)return (v/1000).toFixed(1)+' s';return Math.round(v/10)+' %';}
F.forEach(id=>{const e=document.getElementById(id);e.addEventListener('input',()=>{dirty=true;document.getElementById(id+'v').textContent=fmt(id,+e.value);});});
['invLeft','invRight'].forEach(id=>document.getElementById(id).addEventListener('change',()=>dirty=true));
function post(path,data){return fetch(path,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(data||{})}).then(r=>r.json());}
function fill(s){F.forEach(id=>{document.getElementById(id).value=s[id];document.getElementById(id+'v').textContent=fmt(id,s[id]);});
 document.getElementById('invLeft').checked=!!s.invLeft;document.getElementById('invRight').checked=!!s.invRight;}
function age(a){return a>99999?'nie':(a<1000?'ok':Math.round(a/1000)+' s alt');}
async function poll(){try{const d=await (await fetch('/api/status')).json();state=d;
 const m=document.getElementById('mode');m.textContent=d.mode;m.style.color=d.mode=='BEREIT'?'var(--ok)':(d.mode=='FEHLER'?'var(--bad)':'var(--warn)');
 document.getElementById('spd').textContent=d.t0.age<1000?Math.abs(d.t0.speed).toFixed(1):'-';
 const v=d.t0.age<1000?d.t0.volt:(d.t1.age<1000?d.t1.volt:0);
 document.getElementById('volt').innerHTML=(v?v.toFixed(1):'-')+'<span class="unit"> V</span>';
 document.getElementById('pct').textContent=v?('ca. '+Math.max(0,Math.min(100,Math.round((v-30)/12*100)))+' % (10 Zellen, 30-42 V)'):'';
 document.getElementById('amp').textContent=(d.t0.age<1000?d.t0.amp.toFixed(1):'-')+' / '+(d.t1.age<1000?d.t1.amp.toFixed(1):'-')+' A';
 document.getElementById('gear').textContent=d.gear+' / '+(d.rev?'rueckwaerts':'vorwaerts');
 document.getElementById('out').textContent=d.out;document.getElementById('outbar').style.width=Math.abs(d.out)/10+'%';
 document.getElementById('outbar').style.background=d.out<0?'var(--warn)':'var(--acc)';
 document.getElementById('raw').textContent=d.raw;document.getElementById('age0').textContent=age(d.t0.age);document.getElementById('age1').textContent=age(d.t1.age);
 document.getElementById('pend').textContent=d.pending?'Neue Einstellungen werden im Stillstand uebernommen.':'';
 document.getElementById('cidle').textContent=d.settings.idleRaw;document.getElementById('cfull').textContent=d.settings.fullRaw;
 document.getElementById('cbtn').textContent=d.calib?'Kalibriermodus beenden':'Kalibriermodus starten';
 document.getElementById('cbox').style.display=d.calib?'':'none';
 if(!loaded||!dirty){fill(d.settings);loaded=true;}
}catch(e){document.getElementById('mode').textContent='keine Verbindung';}}
setInterval(poll,500);poll();
async function save(){const d={};F.forEach(id=>d[id]=document.getElementById(id).value);
 d.invLeft=document.getElementById('invLeft').checked?1:0;d.invRight=document.getElementById('invRight').checked?1:0;
 const r=await post('/api/settings',d);document.getElementById('smsg').textContent=r.msg||'';dirty=false;}
async function calib(w){const r=await post('/api/calib',{what:w});document.getElementById('cmsg').textContent=r.msg||'';}
async function setPass(){const r=await post('/api/password',{pass:document.getElementById('pass').value});document.getElementById('pmsg').textContent=r.msg||'';document.getElementById('pass').value='';}
async function defaults(){if(!confirm('Alle Einstellungen auf Werkseinstellung?'))return;const r=await post('/api/defaults');document.getElementById('smsg').textContent=r.msg||'';dirty=false;loaded=false;}
</script></body></html>)HTML";
