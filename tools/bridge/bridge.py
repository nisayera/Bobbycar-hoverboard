#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Hoverboard-Bridge (USB-TTL <-> Browser + Claude)

Verbindet den USB-TTL-Adapter (CP2102) mit
  1. einer Weboberflaeche im Browser:  http://localhost:8765
  2. einem Ordner, ueber den Claude mitlesen und Tasten senden kann

Nur Python-Standardbibliothek (laeuft mit dem python3 von macOS, ab 3.8).

Start:  python3 bridge.py                (Adapter wird automatisch gesucht)
        python3 bridge.py --port /dev/cu.usbserial-0001 --baud 19200
Ende:   Strg+C im Terminal

Dateien im Ordner des Skripts:
  session.log          Protokoll:  "<" = von der Platine, ">" = gesendet,
                       "#" = Notiz/System, "!" = Fehler
  status.json          Verbindungsstatus, jede Sekunde neu geschrieben
  inbox/*.cmd          Befehle von Claude -> werden gesendet -> inbox/done/
  claude_message.txt   Anweisung von Claude, erscheint in der Weboberflaeche

Fahrmodus (Gas-Emulation, nur mit Platinen-Firmware "uartBus"):
  In der Weboberflaeche "Fahrmodus" einschalten. Gas nur, solange der Knopf
  "Gas (gedrueckt halten)" gehalten wird (Totmann). Protokoll RoboDurden
  REMOTE_UARTBUS: '/' 0 slave int16-speed uint8-state crc16, 19200 Baud.
  Antwort der Platine (0xABCD ...) mit Spannung, Strom, Drehzahl wird angezeigt.

Tasten-Schreibweise (Weboberflaeche und inbox):
  normale Zeichen werden einzeln gesendet, dazu
  {ENTER} = Enter (CR)    {ESC} = Escape    {WAIT 500} = 500 ms warten
"""

import argparse
import errno
import glob
import json
import os
import re
import select
import struct
import sys
import termios
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

try:
    import fcntl
except ImportError:  # pragma: no cover
    fcntl = None

PORT_PATTERNS = [
    "/dev/cu.usbserial-*",
    "/dev/cu.SLAB_USBtoUART*",
    "/dev/cu.wchusbserial*",
    "/dev/cu.usbmodem*",
    "/dev/ttyUSB*",
]

TOKEN_RE = re.compile(r"\{(ENTER|ESC|WAIT\s+(\d+))\}", re.IGNORECASE)
CTRL_RE = re.compile(r"[\x00-\x08\x0b-\x1f\x7f]")


def now_ts():
    t = time.time()
    return time.strftime("%H:%M:%S", time.localtime(t)) + ".%03d" % int((t % 1) * 1000)


def parse_keys(text):
    """Text mit {ENTER}/{ESC}/{WAIT n} -> Liste von ("send", bytes) / ("wait", s)."""
    text = text.replace("\r", "").replace("\n", "")
    actions = []
    pos = 0
    for m in TOKEN_RE.finditer(text):
        if m.start() > pos:
            actions.append(("send", text[pos:m.start()].encode("utf-8")))
        tok = m.group(1).upper()
        if tok == "ENTER":
            actions.append(("send", b"\r"))
        elif tok == "ESC":
            actions.append(("send", b"\x1b"))
        else:
            actions.append(("wait", min(int(m.group(2)), 60000) / 1000.0))
        pos = m.end()
    if pos < len(text):
        actions.append(("send", text[pos:].encode("utf-8")))
    return actions


def pretty_keys(text):
    text = text.replace("\r", "").replace("\n", "")
    text = re.sub(r"\{ENTER\}", "⏎", text, flags=re.IGNORECASE)
    return text


def crc16_xmodem(data):
    """CRC wie CalcCRC() der RoboDurden-Firmware (CRC-16/XMODEM)."""
    crc = 0
    for b in data:
        crc ^= (b << 8)
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def uartbus_frame(slave, speed, wstate=32):
    """SerialServer2Hover: '/' , iDataType 0, iSlave, int16 iSpeed, uint8 wState, uint16 crc (little endian)."""
    body = struct.pack("<BBBhB", 0x2F, 0, slave & 0xFF, int(speed), wstate & 0xFF)
    return body + struct.pack("<H", crc16_xmodem(body))


REPLY_FMT = "<HBhHhi"          # cStart 0xABCD, iSlave, iSpeed, iVolt, iAmp, iOdom
REPLY_LEN = struct.calcsize(REPLY_FMT) + 2


# --------------------------------------------------------------------------
# Serielle Schnittstelle (ohne pyserial, nur termios)
# --------------------------------------------------------------------------
class SerialLink:
    def __init__(self, port_arg, baud, on_data, on_event):
        self.port_arg = port_arg
        self.baud = baud
        self.on_data = on_data
        self.on_event = on_event
        self.fd = None
        self.path = None
        self.wlock = threading.Lock()
        self.stop = False
        self._last_search_msg = 0

    def find_port(self):
        if self.port_arg:
            return self.port_arg if os.path.exists(self.port_arg) else None
        for pat in PORT_PATTERNS:
            hits = sorted(glob.glob(pat))
            if hits:
                return hits[0]
        return None

    def open(self, path):
        speed = getattr(termios, "B%d" % self.baud, None)
        if speed is None:
            raise ValueError("Baudrate %d wird nicht unterstuetzt" % self.baud)
        fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            if fcntl is not None and hasattr(termios, "TIOCEXCL"):
                try:
                    fcntl.ioctl(fd, termios.TIOCEXCL)
                except OSError:
                    pass
            attrs = termios.tcgetattr(fd)
            attrs[0] = 0                                            # iflag
            attrs[1] = 0                                            # oflag
            attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL  # cflag
            attrs[3] = 0                                            # lflag
            attrs[4] = speed
            attrs[5] = speed
            attrs[6][termios.VMIN] = 0
            attrs[6][termios.VTIME] = 0
            termios.tcsetattr(fd, termios.TCSANOW, attrs)
            termios.tcflush(fd, termios.TCIOFLUSH)
        except Exception:
            os.close(fd)
            raise
        self.fd = fd
        self.path = path

    def close(self):
        with self.wlock:
            if self.fd is not None:
                try:
                    os.close(self.fd)
                except OSError:
                    pass
            self.fd = None

    def write(self, data):
        with self.wlock:
            if self.fd is None:
                raise IOError("Adapter nicht verbunden")
            view = memoryview(data)
            deadline = time.time() + 2.0
            while len(view):
                try:
                    n = os.write(self.fd, view)
                    view = view[n:]
                except BlockingIOError:
                    if time.time() > deadline:
                        raise IOError("Senden haengt (Timeout)")
                    time.sleep(0.01)

    def run(self):
        while not self.stop:
            if self.fd is None:
                path = self.find_port()
                if not path:
                    if time.time() - self._last_search_msg > 15:
                        self.on_event("!", "USB-TTL-Adapter nicht gefunden, suche weiter ...")
                        self._last_search_msg = time.time()
                    time.sleep(1.0)
                    continue
                try:
                    self.open(path)
                    self.on_event("#", "Verbunden mit %s (%d Baud)" % (path, self.baud))
                except OSError as e:
                    msg = str(e)
                    if e.errno in (errno.EBUSY, errno.EACCES):
                        msg += "  -> laeuft noch 'screen'? Bitte dort mit Strg+A, K, Y beenden."
                    self.on_event("!", "Kann %s nicht oeffnen: %s" % (path, msg))
                    time.sleep(3.0)
                    continue
            try:
                r, _, _ = select.select([self.fd], [], [], 0.2)
                if not r:
                    continue
                data = os.read(self.fd, 4096)
                if data:
                    self.on_data(data)
                elif not os.path.exists(self.path):
                    raise OSError(errno.ENXIO, "Geraet entfernt")
                else:
                    time.sleep(0.02)
            except (OSError, ValueError, TypeError) as e:
                if self.fd is None:
                    continue
                self.on_event("!", "Verbindung verloren (%s). Neuer Versuch ..." % e)
                self.close()
                time.sleep(1.0)


# --------------------------------------------------------------------------
# Bridge: Protokoll, Status, Befehle
# --------------------------------------------------------------------------
class Bridge:
    MAX_LINES = 6000

    def __init__(self, folder, port_arg, baud, char_delay):
        self.folder = folder
        self.inbox = os.path.join(folder, "inbox")
        self.done = os.path.join(self.inbox, "done")
        self.rejected = os.path.join(self.inbox, "rejected")
        for d in (self.inbox, self.done, self.rejected):
            os.makedirs(d, exist_ok=True)
        self.char_delay = char_delay
        self.lock = threading.Lock()
        self.send_lock = threading.Lock()
        self.lines = []
        self.base = 0
        self.partial = ""
        self.partial_t = 0.0
        self.claude_enabled = True
        self.rx_bytes = 0
        self.tx_bytes = 0
        self.last_rx = None
        self.boots = 0
        self.prev_rx_was_hit = False
        self.waiting_for_enter = False
        self.msg_ack_mtime = None
        self.started = time.time()
        self.logf = open(os.path.join(folder, "session.log"), "a", encoding="utf-8")
        # Fahrmodus (Gas-Emulation ueber uartBus)
        self.drive_mode = False
        self.drive_armed = False
        self.drive_target = 0
        self.drive_out = 0
        self.drive_max = 300
        self.drive_slaves = [0]
        self.drive_invert1 = False
        self.drive_hb = 0.0
        self.drive_rxbuf = b""
        self.drive_tx = 0
        self.drive_rx = 0
        self.drive_crc_err = 0
        self.telemetry = {}
        self._tele_logged = 0.0
        self.link = SerialLink(port_arg, baud, self.on_data, self.add)
        self.add("#", "===== Bridge gestartet %s =====" % time.strftime("%Y-%m-%d %H:%M:%S"))

    # ---- Protokoll ----
    def add(self, kind, text):
        line = "%s %s %s" % (now_ts(), kind, text)
        with self.lock:
            self.lines.append(line)
            if len(self.lines) > self.MAX_LINES:
                drop = len(self.lines) - self.MAX_LINES
                del self.lines[:drop]
                self.base += drop
            self.logf.write(line + "\n")
            self.logf.flush()

    def _rx_line(self, text):
        if not text.strip():
            return
        self.add("<", text)
        low = text.lower()
        is_hit = "hit enter" in low
        if is_hit and not self.prev_rx_was_hit:
            self.boots += 1
            self.add("#", "Platine (neu) gestartet, wartet auf Enter  [Start Nr. %d]" % self.boots)
        self.prev_rx_was_hit = is_hit
        self.waiting_for_enter = is_hit

    def on_data(self, data):
        self.rx_bytes += len(data)
        self.last_rx = time.time()
        if self.drive_mode:
            self._drive_rx(data)
            return
        text = data.decode("utf-8", "replace").replace("\r\n", "\n").replace("\r", "\n")
        text = CTRL_RE.sub("", text)
        with self.lock:
            buf = self.partial + text
            parts = buf.split("\n")
            self.partial = parts.pop()
            self.partial_t = time.time()
        for p in parts:
            self._rx_line(p)

    def flush_loop(self):
        while True:
            time.sleep(0.1)
            out = None
            with self.lock:
                if self.partial and time.time() - self.partial_t > 0.4:
                    out = self.partial
                    self.partial = ""
            if out is not None:
                self._rx_line(out)

    # ---- Fahrmodus ----
    def _drive_rx(self, data):
        buf = self.drive_rxbuf + data
        while True:
            i = buf.find(b"\xcd\xab")
            if i < 0:
                buf = buf[-1:]
                break
            if len(buf) - i < REPLY_LEN:
                buf = buf[i:]
                break
            frame = buf[i:i + REPLY_LEN]
            crc = struct.unpack("<H", frame[-2:])[0]
            if crc == crc16_xmodem(frame[:-2]):
                _, slave, spd, volt, amp, odom = struct.unpack(REPLY_FMT, frame[:-2])
                self.drive_rx += 1
                self.telemetry[str(slave)] = {"volt": volt / 100.0, "amp": amp / 100.0,
                                              "speed": spd / 100.0, "odom": odom, "t": time.time()}
                buf = buf[i + REPLY_LEN:]
            else:
                self.drive_crc_err += 1
                buf = buf[i + 2:]
        self.drive_rxbuf = buf[-64:]

    def set_drive_mode(self, on):
        on = bool(on)
        if on == self.drive_mode:
            return
        self.drive_armed = False
        self.drive_target = 0
        self.drive_out = 0
        self.drive_rxbuf = b""
        self.telemetry = {}
        self.drive_mode = on
        self.add("#", "Fahrmodus %s" % ("EIN (uartBus, Gas nur mit gedruecktem Knopf)" if on else "AUS (Textmodus)"))

    def drive_command(self, armed, target, vmax, slaves, invert1=None):
        self.drive_hb = time.time()
        if invert1 is not None and bool(invert1) != self.drive_invert1:
            self.drive_invert1 = bool(invert1)
            self.add("#", "Platine #1 umgekehrt: %s" % ("JA" if self.drive_invert1 else "NEIN"))
        try:
            self.drive_max = max(0, min(1000, int(vmax)))
        except (TypeError, ValueError):
            pass
        try:
            t = int(target)
        except (TypeError, ValueError):
            t = 0
        self.drive_target = max(-self.drive_max, min(self.drive_max, t))
        if isinstance(slaves, list):
            sl = [int(x) for x in slaves if str(x).isdigit() and 0 <= int(x) <= 15]
            self.drive_slaves = sl or [0]
        was = self.drive_armed
        self.drive_armed = bool(armed) and self.drive_mode
        if self.drive_armed and not was:
            self.add(">", "[web] Gas AN, Ziel %d (max %d)" % (self.drive_target, self.drive_max))
        elif was and not self.drive_armed:
            self.add(">", "[web] Gas losgelassen -> 0")

    def drive_loop(self):
        step_up = 400 * 0.05          # max. 400 Einheiten pro Sekunde hoch
        while True:
            time.sleep(0.05)
            if not self.drive_mode:
                continue
            if self.drive_armed and time.time() - self.drive_hb > 0.35:
                self.drive_armed = False
                self.add("!", "Totmann: keine Rueckmeldung der Webseite -> Gas 0")
            if self.drive_armed:
                tgt = self.drive_target
                out = self.drive_out
                if out != 0 and (tgt == 0 or (tgt > 0) != (out > 0)):
                    out = 0                              # Richtungswechsel/Loslassen: erst auf 0
                if abs(tgt) <= abs(out):
                    out = tgt                            # weniger Gas: sofort
                else:
                    out += max(-step_up, min(step_up, tgt - out))   # mehr Gas: sanft
                self.drive_out = out
            else:
                self.drive_out = 0
            if self.link.fd is None:
                continue
            try:
                for sl in self.drive_slaves:
                    v = -int(self.drive_out) if (sl == 1 and self.drive_invert1) else int(self.drive_out)
                    self.link.write(uartbus_frame(sl, v))
                    self.drive_tx += 1
            except (IOError, OSError):
                pass
            if time.time() - self._tele_logged > 1.0 and (self.drive_armed or self.drive_out):
                self._tele_logged = time.time()
                t = " | ".join("S%s %.1f V %.2f A v=%.2f" % (k, v["volt"], v["amp"], v["speed"])
                               for k, v in sorted(self.telemetry.items()))
                self.add("#", "Gas %d  %s" % (int(self.drive_out), t or "(keine Antwort der Platine)"))

    # ---- Senden ----
    def send(self, text, source):
        if self.drive_mode:
            self.add("!", "[%s] nicht gesendet, Fahrmodus ist an: %s" % (source, pretty_keys(text)))
            return False, "Fahrmodus ist an"
        actions = parse_keys(text)
        if not actions:
            return False, "nichts zu senden"
        with self.send_lock:
            if self.link.fd is None:
                self.add("!", "[%s] nicht gesendet, Adapter nicht verbunden: %s" % (source, pretty_keys(text)))
                return False, "Adapter nicht verbunden"
            self.add(">", "[%s] %s" % (source, pretty_keys(text)))
            try:
                for kind, val in actions:
                    if kind == "wait":
                        time.sleep(val)
                        continue
                    for i in range(len(val)):
                        self.link.write(val[i:i + 1])
                        self.tx_bytes += 1
                        time.sleep(self.char_delay)
            except (IOError, OSError) as e:
                self.add("!", "[%s] Senden fehlgeschlagen: %s" % (source, e))
                return False, str(e)
        return True, "gesendet"

    def inbox_loop(self):
        while True:
            time.sleep(0.25)
            try:
                names = sorted(n for n in os.listdir(self.inbox)
                               if n.endswith(".cmd") and not n.startswith("."))
            except OSError:
                continue
            for name in names:
                src = os.path.join(self.inbox, name)
                try:
                    with open(src, "r", encoding="utf-8") as f:
                        text = f.read()
                except OSError:
                    continue
                if not self.claude_enabled:
                    self._move(src, self.rejected, name)
                    self.add("!", "[claude] abgelehnt, Claude ist pausiert: %s" % pretty_keys(text))
                    continue
                self._move(src, self.done, name)
                self.send(text, "claude")

    def _move(self, src, dst_dir, name):
        try:
            os.replace(src, os.path.join(dst_dir, name))
        except OSError:
            try:
                os.remove(src)
            except OSError:
                pass

    # ---- Status ----
    def claude_message(self):
        p = os.path.join(self.folder, "claude_message.txt")
        try:
            st = os.stat(p)
            with open(p, "r", encoding="utf-8") as f:
                txt = f.read()[:3000].strip()
        except OSError:
            return None
        if not txt:
            return None
        return {"text": txt, "mtime": st.st_mtime,
                "time": time.strftime("%H:%M:%S", time.localtime(st.st_mtime)),
                "acked": self.msg_ack_mtime == st.st_mtime}

    def ack_message(self):
        m = self.claude_message()
        if m:
            self.msg_ack_mtime = m["mtime"]
            self.add("#", "[nutzer] ERLEDIGT: %s" % m["text"].replace("\n", " ")[:120])

    def status(self):
        pending = 0
        try:
            pending = len([n for n in os.listdir(self.inbox) if n.endswith(".cmd")])
        except OSError:
            pass
        return {
            "time": time.strftime("%Y-%m-%d %H:%M:%S"),
            "connected": self.link.fd is not None,
            "port": self.link.path,
            "baud": self.link.baud,
            "rx_bytes": self.rx_bytes,
            "tx_bytes": self.tx_bytes,
            "seconds_since_rx": None if self.last_rx is None else round(time.time() - self.last_rx, 1),
            "boots_seen": self.boots,
            "waiting_for_enter": self.waiting_for_enter,
            "claude_enabled": self.claude_enabled,
            "pending_commands": pending,
            "log_lines_total": self.base + len(self.lines),
            "claude_message": self.claude_message(),
            "drive": {"mode": self.drive_mode, "armed": self.drive_armed, "out": int(self.drive_out),
                      "max": self.drive_max, "slaves": self.drive_slaves, "invert1": self.drive_invert1, "tx": self.drive_tx,
                      "rx": self.drive_rx, "crc_err": self.drive_crc_err,
                      "telemetry": {k: dict(v, age=round(time.time() - v["t"], 1))
                                    for k, v in self.telemetry.items()}},
        }

    def status_loop(self):
        p = os.path.join(self.folder, "status.json")
        while True:
            try:
                tmp = p + ".tmp"
                with open(tmp, "w", encoding="utf-8") as f:
                    json.dump(self.status(), f, indent=1, ensure_ascii=False)
                os.replace(tmp, p)
            except OSError:
                pass
            time.sleep(1.0)

    def get_lines(self, start):
        with self.lock:
            start = max(start, self.base)
            i = start - self.base
            chunk = self.lines[i:i + 1500]
            return start, chunk, start + len(chunk)


# --------------------------------------------------------------------------
# Weboberflaeche
# --------------------------------------------------------------------------
PAGE = r"""<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Hoverboard-Bridge</title>
<style>
:root{--bg:#14171c;--panel:#1d2128;--line:#2c323c;--fg:#e6e9ee;--mut:#8b93a1;
--rx:#d7dde6;--tx:#7cc4ff;--note:#c9a6ff;--err:#ff7b7b;--ok:#5fd38a;--warn:#ffcf5c}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);
font:14px/1.4 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif}
header{display:flex;flex-wrap:wrap;gap:14px;align-items:center;padding:10px 16px;
background:var(--panel);border-bottom:1px solid var(--line)}
h1{font-size:16px;margin:0 8px 0 0}.pill{padding:3px 10px;border-radius:99px;background:#2a2f38;font-size:12px}
.ok{color:var(--ok)}.bad{color:var(--err)}.warn{color:var(--warn)}
main{display:grid;grid-template-columns:1fr 340px;gap:12px;padding:12px 16px;height:calc(100vh - 56px)}
@media(max-width:900px){main{grid-template-columns:1fr;height:auto}}
#logwrap{background:#0e1014;border:1px solid var(--line);border-radius:8px;overflow:auto;min-height:300px}
#log{margin:0;padding:10px;font:12.5px/1.35 ui-monospace,Menlo,monospace;white-space:pre-wrap;word-break:break-all}
.l-rx{color:var(--rx)}.l-tx{color:var(--tx);font-weight:600}.l-note{color:var(--note)}.l-err{color:var(--err)}
.ts{color:#5a6270}
aside{display:flex;flex-direction:column;gap:12px;overflow:auto}
.card{background:var(--panel);border:1px solid var(--line);border-radius:8px;padding:12px}
.card h2{font-size:13px;margin:0 0 8px;color:var(--mut);font-weight:600;text-transform:uppercase;letter-spacing:.04em}
.keys{display:grid;grid-template-columns:repeat(3,1fr);gap:6px}
button{background:#2b313b;color:var(--fg);border:1px solid #3a414d;border-radius:6px;padding:8px 6px;
font:inherit;cursor:pointer}button:hover{background:#353c48}
button.big{grid-column:1/-1;background:#2f5d8a;border-color:#3f74a8;font-weight:600;padding:12px}
button.danger{border-color:#7a3b3b}
input[type=text],textarea{width:100%;background:#0e1014;color:var(--fg);border:1px solid var(--line);
border-radius:6px;padding:8px;font:inherit}textarea{min-height:60px;resize:vertical}
.row{display:flex;gap:6px;align-items:center;margin-top:6px}
#msg{display:none;border-color:#b58a1f;background:#2b2412}#msg.show{display:block}
#msg .txt{white-space:pre-wrap;font-size:15px;margin:4px 0 10px}
#msg.acked{opacity:.55}
.safety{font-size:12px;color:var(--warn)}
label{cursor:pointer;user-select:none}
</style></head><body>
<header>
 <h1>Hoverboard-Bridge</h1>
 <span class="pill" id="conn">...</span>
 <span class="pill" id="rx">-</span>
 <span class="pill" id="boots">-</span>
 <span class="pill warn" id="wait" style="display:none">Platine wartet auf Enter</span>
 <label class="pill"><input type="checkbox" id="claude"> Claude darf Tasten senden</label>
 <span class="safety">Not-Aus = Netzteil ausschalten. Diese Seite kann den Strom nicht abschalten.</span>
</header>
<main>
 <div id="logwrap"><pre id="log"></pre></div>
 <aside>
  <div class="card" id="msg"><h2>Anweisung von Claude <span id="msgtime"></span></h2>
   <div class="txt" id="msgtxt"></div>
   <button class="big" onclick="ack()">Erledigt</button></div>
  <div class="card" id="drivecard"><h2>Fahren (Gas-Emulation)</h2>
   <div class="row"><label><input type="checkbox" id="drivemode"> Fahrmodus (Platine mit Firmware "uartBus")</label></div>
   <div id="drivebox" style="display:none">
    <div class="row">Gas: <b id="gasval" style="margin-left:6px">0</b> <span style="margin-left:auto;color:var(--mut)">gesendet: <b id="gasout">0</b></span></div>
    <input type="range" id="gas" min="-300" max="300" step="10" value="0" style="width:100%">
    <div class="row"><label>max <input type="text" id="gasmax" value="300" style="width:70px"></label></div>
    <div class="row" style="gap:10px"><b>Platine:</b>
     <label><input type="radio" name="sl" value="0" checked> #0</label>
     <label><input type="radio" name="sl" value="1"> #1</label>
     <label><input type="radio" name="sl" value="01"> beide</label></div>
    <div class="row"><label><input type="checkbox" id="inv1"> Platine #1 umkehren (Motoren spiegelverkehrt eingebaut)</label></div>
    <button class="big" id="hold" style="margin-top:8px;background:#2f7a45;border-color:#3f9a58;touch-action:none;user-select:none">Gas (gedr&uuml;ckt halten)</button>
    <div class="row"><button onclick="document.getElementById('gas').value=0;upd()">Regler auf 0</button></div>
    <div id="tele" style="margin-top:8px;font:12.5px ui-monospace,Menlo,monospace;white-space:pre"></div>
   </div>
  </div>
  <div class="card"><h2>Tasten an die Platine</h2>
   <div class="keys">
    <button class="big" onclick="send('{ENTER}')">Enter &#9166;</button>
    <button onclick="send('1')">1 VBatt</button>
    <button onclick="send('2')">2 Hold</button>
    <button onclick="send('4')">4 Led</button>
    <button onclick="send('5')">5 Hall</button>
    <button onclick="send('8')">8 Ergebnisse</button>
    <button onclick="send('q')">q Men&uuml;</button>
    <button onclick="send('s')">s n&auml;chste Stufe</button>
    <button onclick="send('l')">l Liste</button>
    <button onclick="send('f')">f Spannung</button>
    <button class="danger" onclick="risky('x','x l&ouml;scht den aktuellen Pin. Wirklich senden?')">x Pin l&ouml;schen</button>
    <button class="danger" onclick="risky('c','c setzt alle gefundenen Pins zur&uuml;ck. Wirklich senden?')">c Reset</button>
    <button class="danger" onclick="risky('0','0 = alle Stufen, steuert auch den Motor an. Motor fest und Phasen richtig? Wirklich senden?')">0 alles</button>
   </div>
   <div class="row"><input type="text" id="free" placeholder="eigener Text, z. B. 36.5"></div>
   <div class="row"><label><input type="checkbox" id="withenter" checked> mit Enter</label>
    <button style="margin-left:auto" onclick="sendFree()">Senden</button></div>
  </div>
  <div class="card"><h2>Beobachtung f&uuml;r Claude</h2>
   <textarea id="note" placeholder="z. B. LED blinkt, Motor brummt, Netzteil zeigt 0,05 A"></textarea>
   <div class="row"><button onclick="note()">Ins Protokoll schreiben</button>
    <label style="margin-left:auto"><input type="checkbox" id="follow" checked> mitscrollen</label></div>
   <div class="row"><button onclick="clearView()">Anzeige leeren</button></div>
  </div>
 </aside>
</main>
<script>
let next=0, busy=false;
const logEl=document.getElementById('log'), wrap=document.getElementById('logwrap');
function api(path,body){return fetch(path,{method:body?'POST':'GET',
 headers:{'Content-Type':'application/json','X-Bridge':'1'},body:body?JSON.stringify(body):undefined}).then(r=>r.json());}
function esc(s){return s.replace(/[&<>]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;'}[c]));}
function addLines(lines){
 const near=wrap.scrollTop+wrap.clientHeight>wrap.scrollHeight-60;
 const frag=document.createDocumentFragment();
 for(const l of lines){const k=l.charAt(13);const cls=k=='<'?'l-rx':k=='>'?'l-tx':k=='#'?'l-note':'l-err';
  const d=document.createElement('div');d.className=cls;
  d.innerHTML='<span class="ts">'+esc(l.slice(0,12))+'</span> '+esc(l.slice(13));frag.appendChild(d);}
 logEl.appendChild(frag);
 while(logEl.childNodes.length>4000)logEl.removeChild(logEl.firstChild);
 if(document.getElementById('follow').checked&&(near||lines.length))wrap.scrollTop=wrap.scrollHeight;}
function show(s){
 const c=document.getElementById('conn');
 c.textContent=s.connected?('verbunden: '+s.port+' @'+s.baud):'Adapter nicht verbunden';
 c.className='pill '+(s.connected?'ok':'bad');
 document.getElementById('rx').textContent='empfangen '+s.rx_bytes+' B'+(s.seconds_since_rx!=null?(', vor '+s.seconds_since_rx+' s'):'');
 document.getElementById('boots').textContent='Starts der Platine: '+s.boots_seen;
 document.getElementById('wait').style.display=s.waiting_for_enter?'':'none';
 const cb=document.getElementById('claude'); if(document.activeElement!==cb)cb.checked=s.claude_enabled;
 const m=document.getElementById('msg'), cm=s.claude_message;
 if(cm){m.classList.add('show');m.classList.toggle('acked',cm.acked);
  document.getElementById('msgtxt').textContent=cm.text;
  document.getElementById('msgtime').textContent='('+cm.time+(cm.acked?', erledigt':'')+')';}
 else m.classList.remove('show');}
async function poll(){if(busy)return;busy=true;
 try{const r=await api('/api/state?from='+next);addLines(r.lines);next=r.next;show(r.status);showDrive(r.status.drive);}
 catch(e){const c=document.getElementById('conn');c.textContent='Bridge-Skript läuft nicht';c.className='pill bad';}
 busy=false;}

let holding=false, hbTimer=null;
const gasEl=document.getElementById('gas');
function gasMax(){let m=parseInt(document.getElementById('gasmax').value)||300;m=Math.max(10,Math.min(1000,m));
 gasEl.min=-m;gasEl.max=m;return m;}
function slaves(){const v=(document.querySelector('input[name=sl]:checked')||{value:'0'}).value;return v=='01'?[0,1]:[parseInt(v)];}
function upd(){document.getElementById('gasval').textContent=gasEl.value;if(holding)beat();}
function beat(){api('/api/drive',{armed:holding,target:parseInt(gasEl.value),max:gasMax(),slaves:slaves(),invert1:document.getElementById('inv1').checked});}
gasEl.addEventListener('input',upd);
document.querySelectorAll('input[name=sl]').forEach(r=>r.addEventListener('change',()=>{holding=false;beat();}));
document.getElementById('inv1').addEventListener('change',()=>{holding=false;beat();});
document.getElementById('gasmax').addEventListener('change',()=>{gasMax();upd();});
function startHold(e){e.preventDefault();if(!document.getElementById('drivemode').checked)return;holding=true;
 document.getElementById('hold').textContent='GAS AKTIV - loslassen = Stopp';beat();
 if(!hbTimer)hbTimer=setInterval(()=>{if(holding)beat();},100);}
function stopHold(){if(!holding)return;holding=false;document.getElementById('hold').innerHTML='Gas (gedr&uuml;ckt halten)';beat();}
const hb=document.getElementById('hold');
hb.addEventListener('pointerdown',startHold);
['pointerup','pointerleave','pointercancel','blur'].forEach(ev=>hb.addEventListener(ev,stopHold));
window.addEventListener('blur',stopHold);document.addEventListener('visibilitychange',stopHold);
document.getElementById('drivemode').addEventListener('change',e=>{
 if(e.target.checked&&!confirm('Fahrmodus: Der Motor kann sich drehen. Rad frei, Haende weg, Hand am Netzteil?')){e.target.checked=false;return;}
 stopHold();api('/api/drivemode',{on:e.target.checked});});
function showDrive(d){if(!d)return;const dm=document.getElementById('drivemode');
 const iv=document.getElementById('inv1');if(document.activeElement!==iv)iv.checked=!!d.invert1;
 if(document.activeElement!==dm)dm.checked=d.mode;
 document.getElementById('drivebox').style.display=d.mode?'':'none';
 document.getElementById('gasout').textContent=d.out;
 let t='Frames gesendet '+d.tx+', empfangen '+d.rx+', CRC-Fehler '+d.crc_err+'\n';
 const ks=Object.keys(d.telemetry);
 if(!ks.length)t+='(noch keine Antwort der Platine)';
 for(const k of ks){const v=d.telemetry[k];t+='Platine #'+k+': '+v.volt.toFixed(1)+' V  '+v.amp.toFixed(2)+' A  v='+v.speed.toFixed(2)+'  Odo '+v.odom+(v.age>1?'  (alt: '+v.age+' s)':'')+'\n';}
 document.getElementById('tele').textContent=t;}
setInterval(poll,500);poll();
function send(k){api('/api/send',{keys:k});}
function risky(k,q){if(confirm(q))send(k);}
function sendFree(){const t=document.getElementById('free').value;
 if(!t&&!document.getElementById('withenter').checked)return;
 send(t+(document.getElementById('withenter').checked?'{ENTER}':''));document.getElementById('free').value='';}
document.getElementById('free').addEventListener('keydown',e=>{if(e.key==='Enter')sendFree();});
function note(){const t=document.getElementById('note').value.trim();if(!t)return;
 api('/api/note',{text:t});document.getElementById('note').value='';}
function ack(){api('/api/ack',{});}
function clearView(){logEl.innerHTML='';}
document.getElementById('claude').addEventListener('change',e=>api('/api/claude',{enabled:e.target.checked}));
</script></body></html>
"""


def make_handler(bridge):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def _json(self, obj, code=200):
            body = json.dumps(obj, ensure_ascii=False).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            u = urlparse(self.path)
            if u.path in ("/", "/index.html"):
                body = PAGE.encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)
            elif u.path == "/api/state":
                q = parse_qs(u.query)
                try:
                    frm = int(q.get("from", ["0"])[0])
                except ValueError:
                    frm = 0
                start, lines, nxt = bridge.get_lines(frm)
                self._json({"status": bridge.status(), "lines": lines, "next": nxt, "start": start})
            else:
                self._json({"error": "nicht gefunden"}, 404)

        def do_POST(self):
            # eigener Header verhindert, dass fremde Webseiten hier etwas senden
            if self.headers.get("X-Bridge") != "1":
                return self._json({"error": "verboten"}, 403)
            try:
                n = int(self.headers.get("Content-Length", "0"))
                data = json.loads(self.rfile.read(n).decode("utf-8") or "{}")
            except (ValueError, UnicodeDecodeError):
                return self._json({"error": "ungueltig"}, 400)
            p = urlparse(self.path).path
            if p == "/api/send":
                ok, msg = bridge.send(str(data.get("keys", "")), "web")
                return self._json({"ok": ok, "msg": msg})
            if p == "/api/note":
                txt = str(data.get("text", "")).strip().replace("\n", " ")
                if txt:
                    bridge.add("#", "[nutzer] " + txt[:500])
                return self._json({"ok": True})
            if p == "/api/ack":
                bridge.ack_message()
                return self._json({"ok": True})
            if p == "/api/drivemode":
                bridge.set_drive_mode(data.get("on"))
                return self._json({"ok": True})
            if p == "/api/drive":
                bridge.drive_command(data.get("armed"), data.get("target", 0),
                                     data.get("max", 300), data.get("slaves"), data.get("invert1"))
                return self._json({"ok": True})
            if p == "/api/claude":
                bridge.claude_enabled = bool(data.get("enabled"))
                bridge.add("#", "Claude darf senden: %s" % ("JA" if bridge.claude_enabled else "NEIN (pausiert)"))
                return self._json({"ok": True})
            return self._json({"error": "nicht gefunden"}, 404)

    return Handler


def main():
    ap = argparse.ArgumentParser(description="Hoverboard-Bridge: USB-TTL <-> Browser + Claude")
    ap.add_argument("--port", help="z. B. /dev/cu.usbserial-0001 (Standard: automatisch suchen)")
    ap.add_argument("--baud", type=int, default=19200)
    ap.add_argument("--http-port", type=int, default=8765)
    ap.add_argument("--dir", default=os.path.dirname(os.path.abspath(__file__)))
    ap.add_argument("--char-delay", type=float, default=40, help="Pause zwischen Zeichen in ms")
    ap.add_argument("--no-browser", action="store_true")
    a = ap.parse_args()

    bridge = Bridge(a.dir, a.port, a.baud, a.char_delay / 1000.0)
    for target in (bridge.link.run, bridge.flush_loop, bridge.inbox_loop, bridge.status_loop,
                   bridge.drive_loop):
        threading.Thread(target=target, daemon=True).start()

    try:
        httpd = ThreadingHTTPServer(("127.0.0.1", a.http_port), make_handler(bridge))
    except OSError as e:
        print("Webserver-Port %d belegt (%s). Laeuft die Bridge schon in einem anderen Fenster?" % (a.http_port, e))
        sys.exit(1)
    url = "http://localhost:%d" % a.http_port
    print("")
    print("  Hoverboard-Bridge laeuft.")
    print("  Weboberflaeche:  %s" % url)
    print("  Ordner:          %s" % a.dir)
    print("  Beenden:         Strg+C")
    print("")
    if not a.no_browser:
        try:
            webbrowser.open(url)
        except Exception:
            pass
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        bridge.link.stop = True
        bridge.add("#", "===== Bridge beendet =====")
        bridge.link.close()
        print("\nBridge beendet.")


if __name__ == "__main__":
    main()
