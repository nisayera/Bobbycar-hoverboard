#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32-Simulator fuer den Bobbycar-Controller - laeuft auf dem Mac/PC.

Liefert dieselbe Handy-Seite wie der ESP32 (webpage.h) unter http://localhost:8766 aus und rechnet mit
derselben Gas-Logik (throttle.c, beim Start mit dem C-Compiler uebersetzt). Gasgriff und Schalter werden
ueber ein zusaetzliches Simulator-Feld oben auf der Seite eingestellt.

Ohne Hardware (Standard): Motoren, Spannung und Strom werden simuliert.
Mit --port /dev/cu.usbserial-0001: schickt die Sollwerte per uartBus an die echten Platinen
  (wie der ESP32 es spaeter tut) und zeigt deren Rueckmeldung. Vorher die Bridge beenden (Port belegt).
  Totmann: Kommt 0,5 s lang kein Signal von der Simulator-Seite, gilt der Gasgriff als abgezogen -> 0.

Start:  python3 esp32_sim.py               (nur Simulation)
        python3 esp32_sim.py --port auto   (echte Platinen ueber den USB-Adapter)
        python3 esp32_sim.py --lan         (auch vom Handy im selben WLAN erreichbar, Link mit Schluessel
                                            wird im Terminal angezeigt; macOS fragt evtl. nach Freigabe)
Ende:   Strg+C

Benoetigt: python3 und einen C-Compiler (cc), auf dem Mac aus den Xcode Command Line Tools.
"""

import argparse
import ctypes
import json
import math
import os
import re
import secrets
import signal
import socket
import subprocess
import sys
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_FW = os.path.join(HERE, "..", "..", "firmware")


def find(name, *subdirs):
    for d in (HERE,) + tuple(os.path.join(REPO_FW, s) for s in subdirs):
        p = os.path.join(d, name)
        if os.path.exists(p):
            return os.path.abspath(p)
    sys.exit("Datei nicht gefunden: %s (muss neben esp32_sim.py liegen)" % name)


# ---------------- Gas-Logik aus throttle.c laden ----------------
def load_throttle():
    src_t = find("throttle.c", "esp32-controller", "throttle")
    src_h = find("wheelie.c", "esp32-controller", "wheelie")
    src_w = find("sim_wrapper.c")
    inc = os.path.dirname(find("throttle.h", "esp32-controller", "throttle"))
    inc_w = os.path.dirname(find("wheelie.h", "esp32-controller", "wheelie"))
    lib = os.path.join(HERE, "libthrottle_sim" + (".dylib" if sys.platform == "darwin" else ".so"))
    newest = max(os.path.getmtime(src_t), os.path.getmtime(src_h), os.path.getmtime(src_w))
    if not os.path.exists(lib) or os.path.getmtime(lib) < newest:
        cmd = ["cc", "-shared", "-fPIC", "-O2", "-std=c99", "-I", inc, "-I", inc_w, "-o", lib, src_w, src_t, src_h, "-lm"]
        try:
            subprocess.check_call(cmd)
        except (OSError, subprocess.CalledProcessError) as e:
            sys.exit("C-Compiler fehlgeschlagen (%s). Auf dem Mac: xcode-select --install" % e)
    L = ctypes.CDLL(lib)
    L.sim_update.restype = ctypes.c_int
    L.sim_mode.restype = ctypes.c_int
    L.sim_shift_speed_max.restype = ctypes.c_int
    for f in ("sim_wh_update", "sim_wh_level", "sim_wh_status", "sim_wh_imu", "sim_wh_pitch_d10", "sim_wh_limit"):
        getattr(L, f).restype = ctypes.c_int
    return L


WH_TEXT = {0: "AUS", 1: "KEIN SENSOR", 2: "BEREIT", 3: "GREIFT", 4: "UMGEKIPPT", 5: "SENSOR WEG", 6: "HAELT"}


def load_page():
    txt = open(find("webpage.h", "esp32-controller"), encoding="utf-8").read()
    m = re.search(r'R"HTML\((.*)\)HTML"', txt, re.S)
    if not m:
        sys.exit("webpage.h: Seite nicht gefunden")
    return m.group(1)


SIM_PANEL = r"""
<div class="card" style="border-color:#6d4fd6;background:#1a1530" id="simcard">
 <h2 style="color:#b9a3ff">Simulator &middot; nur am Mac</h2>
 <div style="color:#8a93a3;font-size:12px;margin-bottom:6px" id="simhw"></div>
 <div style="display:flex;justify-content:space-between;font-size:15px"><span>Gasgriff</span><b id="mvv" style="color:#b9a3ff">418 mV</b></div>
 <input type="range" id="mv" min="0" max="3300" step="10" value="418">
 <div style="display:grid;grid-template-columns:repeat(4,1fr);gap:6px">
  <button style="margin:0;padding:10px 4px;font-size:13px" onclick="setMv(418)">Los</button><button style="margin:0;padding:10px 4px;font-size:13px" onclick="setMv(1260)">Halb</button>
  <button style="margin:0;padding:10px 4px;font-size:13px" onclick="setMv(2100)">Voll</button><button style="margin:0;padding:10px 4px;font-size:13px" onclick="setMv(0)">Kabel ab</button>
 </div>
 <div style="display:grid;grid-template-columns:repeat(4,1fr);gap:6px;margin-top:6px">
  <button style="margin:0;padding:10px 4px;font-size:13px" id="g0" onclick="setGear(0)">Stufe 1</button><button style="margin:0;padding:10px 4px;font-size:13px" id="g1" onclick="setGear(1)">Stufe 2</button>
  <button style="margin:0;padding:10px 4px;font-size:13px" id="g2" onclick="setGear(2)">Stufe 3</button><button style="margin:0;padding:10px 4px;font-size:13px" id="gr" onclick="simRev=!simRev;paint()">R</button>
 </div>
 <div style="display:flex;justify-content:space-between;font-size:15px;margin-top:10px"><span>Neigung (Front hoch)</span><b id="tiltv" style="color:#b9a3ff">0.0&deg;</b></div>
 <input type="range" id="tilt" min="-100" max="900" step="5" value="0">
 <div style="display:grid;grid-template-columns:repeat(3,1fr);gap:6px">
  <button style="margin:0;padding:10px 4px;font-size:13px" onclick="setTilt(0)">Eben</button><button style="margin:0;padding:10px 4px;font-size:13px" onclick="setTilt(80)">Wheelie 8&deg;</button>
  <button style="margin:0;padding:10px 4px;font-size:13px" id="imub" onclick="simImu=!simImu;paint()">Sensor ab</button>
 </div>
 <button style="margin:6px 0 0;padding:10px 4px;font-size:13px" id="physb" onclick="simPhys=!simPhys;paint()">Physik aus</button>
 <div style="color:#8a93a3;font-size:11px;margin-top:4px">Physik an: Neigung kommt aus einem einfachen Modell (Kipppunkt 40&deg;) und reagiert auf die Leistung – zum Ausprobieren von &bdquo;Halten&ldquo;.</div>
</div>
<script>
let simGear=1, simRev=false, simImu=true, simPhys=false;
function paint(){[0,1,2].forEach(i=>document.getElementById('g'+i).style.background=i==simGear?'#6d4fd6':'');document.getElementById('gr').style.background=simRev?'#b45309':'';
 document.getElementById('imub').style.background=simImu?'':'#b45309';document.getElementById('imub').textContent=simImu?'Sensor ab':'Sensor dran';
 document.getElementById('physb').style.background=simPhys?'#6d4fd6':'';document.getElementById('physb').textContent=simPhys?'Physik an':'Physik aus';}
function setTilt(v){document.getElementById('tilt').value=v;document.getElementById('tiltv').textContent=(v/10).toFixed(1)+'\u00b0';}
document.getElementById('tilt').addEventListener('input',e=>setTilt(+e.target.value));
function setMv(v){document.getElementById('mv').value=v;document.getElementById('mvv').textContent=v+' mV';}
function setGear(g){simGear=g;paint();}
document.getElementById('mv').addEventListener('input',e=>document.getElementById('mvv').textContent=e.target.value+' mV');
paint();
document.getElementById('simslot').appendChild(document.getElementById('simcard'));
setInterval(()=>{fetch('/api/sim',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},
 body:new URLSearchParams({mv:document.getElementById('mv').value,gear:simGear,rev:simRev?1:0,tilt:document.getElementById('tilt').value,imu:simImu?1:0,phys:simPhys?1:0})})
 .then(r=>r.json()).then(d=>{document.getElementById('simhw').textContent=d.hw;if(simPhys)setTilt(d.tilt);}).catch(()=>{});},100);
</script>
"""


# ---------------- Einstellungen (wie im Sketch) ----------------
DEFAULTS = {"gear1": 500, "gear2": 750, "gear3": 1000, "reverse": 500, "rampUp": 1500, "rampDown": 800,
            "deadzone": 50, "idleRaw": 518, "fullRaw": 2606, "invLeft": 0, "invRight": 1, "wifiPass": "",
            "whOn": 0, "whAxis": 0, "whStart": 40, "whFull": 120, "whRecover": 800, "whOffset": 0,
            "whMode": 0, "whTarget": 150, "whKp": 60, "whKi": 60, "whKd": 12, "whBrake": 0}
LIMITS = {"gear1": (50, 1000), "gear2": (50, 1000), "gear3": (50, 1000), "reverse": (50, 1000),
          "rampUp": (200, 10000), "rampDown": (100, 5000), "deadzone": (0, 200),
          "whAxis": (0, 3), "whStart": (10, 300), "whFull": (30, 450), "whRecover": (100, 5000),
          "whTarget": (50, 600), "whKp": (0, 300), "whKi": (0, 300), "whKd": (0, 100), "whBrake": (0, 300)}


def clamp(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


class Sim:
    def __init__(self, L, settings_file, link):
        self.L = L
        self.file = settings_file
        self.link = link
        self.lock = threading.Lock()
        self.S = dict(DEFAULTS)
        try:
            with open(self.file, encoding="utf-8") as f:
                self.S.update({k: v for k, v in json.load(f).items() if k in DEFAULTS})
        except (OSError, ValueError):
            pass
        self.pending = False
        self.calib = False
        self.mv = 418
        self.gear = 1
        self.rev = False
        self.sim_hb = 0.0
        self.raw = 0
        self.out = 0
        self.tele = [{"volt": 0.0, "amp": 0.0, "speed": 0.0, "odom": 0, "t": 0.0} for _ in range(2)]
        self.vsim = [0.0, 0.0]
        self.rxbuf = b""
        self.tilt = 0          # Zehntel Grad
        self.tilt_last = 0
        self.imu = True
        self.physics = False   # Neigung aus einem einfachen Fahrzeug-Modell statt vom Regler
        self.ph_p = 0.0
        self.ph_r = 0.0
        self.apply(restart=True)
        L.sim_restart()

    def save(self):
        with open(self.file, "w", encoding="utf-8") as f:
            json.dump(self.S, f, indent=1)

    def apply(self, restart=False):
        s = self.S
        s["whFull"] = clamp(s["whFull"], s["whStart"] + 20, 450)
        self.L.sim_apply(s["gear1"], s["gear2"], s["gear3"], s["reverse"], s["rampUp"], s["rampDown"],
                         s["deadzone"], s["idleRaw"], s["fullRaw"])
        self.wh_apply(1 if restart else 0)

    def wh_apply(self, restart):
        s = self.S
        self.L.sim_wh_apply(s["whOn"], s["whAxis"], s["whStart"], s["whFull"], s["whRecover"], s["whOffset"], restart,
                            s["whMode"], s["whTarget"], s["whKp"], s["whKi"], s["whKd"], s["whBrake"])

    # ---- Regelschleife 50 Hz ----
    def loop(self):
        last = time.time()
        n = 0
        while True:
            time.sleep(0.02)
            now = time.time()
            dt = int(min(200, (now - last) * 1000))
            last = now
            with self.lock:
                mv = self.mv if now - self.sim_hb < 0.5 else 0      # Seite weg = Gaskabel ab
                self.raw = min(4095, int(mv * 4095 / 3300))
                t0 = self.tele[0]
                speed_abs = int(abs(t0["speed"]) * 100) if now - t0["t"] < 0.5 else 0
                if self.pending and self.out == 0 and speed_abs <= self.L.sim_shift_speed_max():
                    self.apply()
                    self.pending = False
                if self.calib:
                    self.out = 0
                    self.L.sim_restart()
                else:
                    self.out = self.L.sim_update(self.raw, 1 if self.rev else 0, self.gear, speed_abs, dt)
                rate = int((self.tilt - self.tilt_last) * 1000 / max(dt, 1))
                if self.physics:
                    rate = int(self.ph_r * 10)
                self.tilt_last = self.tilt
                still = self.out == 0 and speed_abs <= self.L.sim_shift_speed_max()
                self.out = self.L.sim_wh_update(self.out, 1 if self.imu else 0, self.tilt, rate, 1 if still else 0, dt)
                if self.physics:
                    self.step_physics(dt / 1000.0)
                sp = [(-self.out if self.S["invLeft"] else self.out), (-self.out if self.S["invRight"] else self.out)]
            n += 1
            if self.link is not None:
                self.read_link()
                if n % 2 == 0 and self.link.fd is not None:
                    try:
                        for sl in (0, 1):
                            self.link.write(frame(sl, sp[sl]))
                    except OSError:
                        pass
            else:
                self.simulate(sp, dt / 1000.0)

    def step_physics(self, dt):
        # Pendel um die Hinterachse: Kipppunkt 40 Grad, ab ca. 39 % Leistung hebt die Front ab
        # (dasselbe Modell wie in firmware/wheelie/test_wheelie.c - echte Fahrzeuge sind anders!)
        acc = 500.0 * self.out / 1000.0 - 300.0 * math.sin(math.radians(40.0 - self.ph_p)) - 2.0 * self.ph_r
        self.ph_r += acc * dt
        self.ph_p += self.ph_r * dt
        if self.ph_p <= 0.0:
            self.ph_p = 0.0
            self.ph_r = max(0.0, self.ph_r)
        if self.ph_p >= 90.0:
            self.ph_p = 90.0
            self.ph_r = min(0.0, self.ph_r)
        self.tilt = int(self.ph_p * 10)

    def simulate(self, sp, dt):
        # einfache Motor-Attrappe: Drehzahl folgt dem Sollwert, Spannung sackt unter Last etwas ab
        for i in (0, 1):
            target = sp[i] / 1000.0 * 4.5
            self.vsim[i] += (target - self.vsim[i]) * min(1.0, dt * 2.5)
            amp = 0.15 + abs(target - self.vsim[i]) * 3.0 + abs(self.vsim[i]) * 0.1
            self.tele[i] = {"volt": round(38.5 - amp * 0.3, 2), "amp": round(amp, 2), "speed": round(self.vsim[i], 2),
                            "odom": self.tele[i]["odom"] + int(abs(self.vsim[i]) * 10 * dt), "t": time.time()}

    def read_link(self):
        pass  # Antworten kommen ueber on_data

    def on_data(self, data):
        buf = self.rxbuf + data
        while True:
            i = buf.find(b"\xcd\xab")
            if i < 0 or len(buf) - i < 15:
                buf = buf[i:] if i >= 0 else buf[-1:]
                break
            fr = buf[i:i + 15]
            if crc16(fr[:13]) == fr[13] | (fr[14] << 8):
                sl = fr[2]
                if sl <= 1:
                    spd = int.from_bytes(fr[3:5], "little", signed=True)
                    volt = int.from_bytes(fr[5:7], "little")
                    amp = int.from_bytes(fr[7:9], "little", signed=True)
                    odo = int.from_bytes(fr[9:13], "little", signed=True)
                    self.tele[sl] = {"volt": volt / 100.0, "amp": amp / 100.0, "speed": spd / 100.0, "odom": odo, "t": time.time()}
                buf = buf[i + 15:]
            else:
                buf = buf[i + 2:]
        self.rxbuf = buf[-64:]

    # ---- API wie auf dem ESP32 ----
    def status(self):
        now = time.time()
        mode = "KALIBRIEREN" if self.calib else {1: "BEREIT", 2: "FEHLER"}.get(self.L.sim_mode(), "GAS LOSLASSEN")

        def t(i):
            d = self.tele[i]
            age = int((now - d["t"]) * 1000) if d["t"] else 999999
            return {"volt": d["volt"], "amp": d["amp"], "speed": d["speed"], "odom": d["odom"], "age": age}
        s = {k: v for k, v in self.S.items() if k != "wifiPass"}
        s["customPass"] = bool(self.S["wifiPass"])
        imu = bool(self.L.sim_wh_imu())
        wh = {"st": WH_TEXT.get(self.L.sim_wh_status(), "?"), "imu": imu,
              "pitch": self.L.sim_wh_pitch_d10() / 10.0 if imu else 0.0, "rate": 0.0, "limit": self.L.sim_wh_limit()}
        return {"mode": mode, "raw": self.raw, "gear": self.gear + 1, "rev": self.rev, "out": self.out,
                "pending": self.pending, "calib": self.calib, "t0": t(0), "t1": t(1), "wh": wh, "settings": s}

    def set_settings(self, a):
        with self.lock:
            for k, (lo, hi) in LIMITS.items():
                if k in a:
                    try:
                        self.S[k] = clamp(int(a[k]), lo, hi)
                    except ValueError:
                        pass
            for k in ("invLeft", "invRight", "whOn", "whMode"):
                if k in a:
                    self.S[k] = 1 if a[k] not in ("0", "") else 0
            self.save()
            self.pending = True
        return {"ok": True, "msg": "gespeichert, wird im Stillstand uebernommen"}

    def do_calib(self, what):
        with self.lock:
            if what == "on":
                self.calib = True
                return {"ok": True}
            if what == "off":
                self.calib = False
                self.L.sim_restart()
                return {"ok": True}
            if not self.calib:
                return {"ok": False, "msg": "erst Kalibriermodus einschalten"}
            if what == "idle":
                if not 150 <= self.raw <= 1500:
                    return {"ok": False, "msg": "Leerlaufwert unplausibel - Gas wirklich losgelassen und angeschlossen?"}
                self.S["idleRaw"] = self.raw
            elif what == "full":
                if not self.S["idleRaw"] + 400 <= self.raw <= 3600:
                    return {"ok": False, "msg": "Vollgaswert unplausibel - Gas ganz aufgedreht?"}
                self.S["fullRaw"] = self.raw
            else:
                return {"ok": False, "msg": "unbekannt"}
            self.save()
            self.pending = True
            return {"ok": True, "msg": "uebernommen"}

    def level(self):
        with self.lock:
            t0 = self.tele[0]
            speed_abs = int(abs(t0["speed"]) * 100) if time.time() - t0["t"] < 0.5 else 0
            if self.out != 0 or speed_abs > self.L.sim_shift_speed_max():
                return {"ok": False, "msg": "nur im Stillstand (Gas los, Raeder stehen)"}
            off = self.L.sim_wh_level()
            if off == -99999:
                return {"ok": False, "msg": "kein Sensor oder Fahrzeug bewegt sich"}
            self.S["whOffset"] = clamp(off, -3000, 3000)
            self.save()
            self.wh_apply(0)
        return {"ok": True, "msg": "waagerecht gespeichert"}

    def defaults(self):
        with self.lock:
            pw = self.S["wifiPass"]
            keep = {k: self.S[k] for k in ("whAxis", "whOffset")}
            self.S = dict(DEFAULTS)
            self.S.update(keep)
            self.S["wifiPass"] = pw
            self.save()
            self.pending = True
        return {"ok": True, "msg": "Werkseinstellungen gespeichert"}

    def password(self, p):
        if p and not 8 <= len(p) <= 32:
            return {"ok": False, "msg": "Passwort muss 8 bis 32 Zeichen haben (leer = Start-Passwort)"}
        with self.lock:
            self.S["wifiPass"] = p
            self.save()
        return {"ok": True, "msg": "gespeichert (im Simulator ohne Wirkung)"}


def crc16(data):
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def frame(slave, speed):
    speed = max(-1000, min(1000, int(speed)))
    body = bytes([0x2F, 0, slave]) + speed.to_bytes(2, "little", signed=True) + bytes([32])
    c = crc16(body)
    return body + bytes([c & 0xFF, c >> 8])


def lan_ip():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("10.255.255.255", 1))   # sendet nichts, ermittelt nur die eigene WLAN-Adresse
        return s.getsockname()[0]
    except OSError:
        return "IP-des-Mac"
    finally:
        s.close()


def make_handler(sim, page, key=None):
    class H(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def _authorized(self):
            if key is None:
                return True
            c = self.headers.get("Cookie", "")
            return ("simkey=%s" % key) in [x.strip() for x in c.split(";")]

        def _send(self, code, body, ctype):
            b = body.encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(b)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(b)

        def _json(self, obj):
            self._send(200, json.dumps(obj), "application/json")

        def do_GET(self):
            u = urlparse(self.path)
            p = u.path
            if key is not None and p == "/" and parse_qs(u.query).get("k", [""])[0] == key:
                b = page.encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(b)))
                self.send_header("Set-Cookie", "simkey=%s; Path=/; SameSite=Strict; HttpOnly" % key)
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                self.wfile.write(b)
                return
            if not self._authorized():
                return self._send(403, "Zugang nur ueber den Link mit Schluessel aus dem Terminal", "text/plain; charset=utf-8")
            if p == "/":
                self._send(200, page, "text/html; charset=utf-8")
            elif p == "/api/status":
                self._json(sim.status())
            else:
                self._send(404, "nicht gefunden", "text/plain")

        def do_POST(self):
            # wie beim ESP32: Formulardaten; fremde Seiten koennen per CORS nichts lesen, aber senden -
            # deshalb nur Anfragen ohne fremden Origin annehmen
            origin = self.headers.get("Origin")
            if origin and urlparse(origin).netloc != self.headers.get("Host", ""):
                return self._send(403, "verboten", "text/plain")
            if not self._authorized():
                return self._send(403, "verboten", "text/plain")
            n = int(self.headers.get("Content-Length", "0") or 0)
            body = self.rfile.read(n)
            p = urlparse(self.path).path
            if p in ("/api/flash", "/api/flashprobe"):
                return self._json({"ok": False, "msg": "Platinen flashen geht nur am echten ESP32"})
            a = {k: v[0] for k, v in parse_qs(body.decode("utf-8", "replace")).items()}
            if p == "/api/settings":
                return self._json(sim.set_settings(a))
            if p == "/api/calib":
                return self._json(sim.do_calib(a.get("what", "")))
            if p == "/api/defaults":
                return self._json(sim.defaults())
            if p == "/api/password":
                return self._json(sim.password(a.get("pass", "")))
            if p == "/api/level":
                return self._json(sim.level())
            if p == "/api/sim":
                with sim.lock:
                    try:
                        sim.mv = clamp(int(a.get("mv", 418)), 0, 3300)
                        sim.gear = clamp(int(a.get("gear", 1)), 0, 2)
                        phys = a.get("phys") == "1"
                        if not phys:
                            sim.tilt = clamp(int(a.get("tilt", 0)), -900, 900)
                        elif not sim.physics:
                            sim.ph_p, sim.ph_r = max(0.0, sim.tilt / 10.0), 0.0
                        sim.physics = phys
                    except ValueError:
                        pass
                    sim.rev = a.get("rev") == "1"
                    sim.imu = a.get("imu", "1") == "1"
                    sim.sim_hb = time.time()
                if sim.link is None:
                    hw = "Modus: reine Simulation (keine Hardware)"
                else:
                    hw = "Modus: ECHTE PLATINEN ueber %s (%s)" % (sim.link.path or "?", "verbunden" if sim.link.fd is not None else "nicht verbunden")
                return self._json({"ok": True, "hw": hw, "tilt": sim.tilt})
            self._send(404, "nicht gefunden", "text/plain")
    return H


def main():
    ap = argparse.ArgumentParser(description="ESP32-Simulator (Handy-Seite + Gas-Logik) fuer den Mac")
    ap.add_argument("--port", help="'auto' oder z. B. /dev/cu.usbserial-0001: echte Platinen ansteuern")
    ap.add_argument("--http-port", type=int, default=8766)
    ap.add_argument("--no-browser", action="store_true")
    ap.add_argument("--lan", action="store_true", help="auch im WLAN erreichbar (Handy), nur mit Schluessel-Link")
    a = ap.parse_args()

    L = load_throttle()
    L.sim_init()
    page = load_page()
    if 'id="simslot"' not in page:                       # aeltere webpage.h ohne Platzhalter
        page = page.replace("<body>", '<body><div id="simslot"></div>', 1)
    page = page.replace("</body>", SIM_PANEL + "</body>", 1)

    link = None
    if a.port:
        print("ACHTUNG: echte Platinen werden angesteuert. Raeder frei, Achsen fest, Hand am Netzteil.")
        if input("Weiter? (ja/nein) ").strip().lower() != "ja":
            sys.exit("abgebrochen")
        sys.path.insert(0, HERE)
        sys.path.insert(0, os.path.join(HERE, "..", "bridge"))
        try:
            from bridge import SerialLink
        except ImportError:
            sys.exit("bridge.py nicht gefunden (muss neben esp32_sim.py oder in tools/bridge liegen)")
        sim_holder = {}
        link = SerialLink(None if a.port == "auto" else a.port, 19200,
                          lambda d: sim_holder["sim"].on_data(d), lambda k, t: print(k, t))
    settings_file = os.path.join(HERE, "sim_settings.json")
    sim = Sim(L, settings_file, link)
    if link is not None:
        sim_holder["sim"] = sim
        threading.Thread(target=link.run, daemon=True).start()
    threading.Thread(target=sim.loop, daemon=True).start()

    def _term(*_):
        raise KeyboardInterrupt
    signal.signal(signal.SIGTERM, _term)      # auch beim Beenden von aussen zum Schluss 0 senden
    key = secrets.token_urlsafe(9) if a.lan else None
    httpd = ThreadingHTTPServer(("0.0.0.0" if a.lan else "127.0.0.1", a.http_port), make_handler(sim, page, key))
    url = "http://localhost:%d" % a.http_port + ("/?k=%s" % key if key else "")
    print("\n  ESP32-Simulator laeuft:  %s\n  Modus: %s\n  Beenden: Strg+C\n" %
          (url, "echte Platinen" if link else "reine Simulation"))
    if a.lan:
        print("  Handy (im selben WLAN):  http://%s:%d/?k=%s" % (lan_ip(), a.http_port, key))
        print("  Diesen Link nicht weitergeben. Neuer Schluessel bei jedem Start.\n")
    if not a.no_browser:
        try:
            webbrowser.open(url)
        except Exception:
            pass
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nSimulator beendet.")
    finally:
        if link is not None:
            # zum Schluss sicherheitshalber 0 senden
            try:
                for _ in range(5):
                    for sl in (0, 1):
                        link.write(frame(sl, 0))
                    time.sleep(0.02)
            except OSError:
                pass
            link.stop = True
            link.close()


if __name__ == "__main__":
    main()
