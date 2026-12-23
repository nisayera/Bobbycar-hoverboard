#!/usr/bin/env python3
"""Passt RoboDurdens "hoverboard 2.1.4 single uartBus" (GPL-3.0) fuer eine
dauerhaft gebrueckte J1-Stiftleiste (Ein/Aus-Taster) an. Stand: 23.12.2026.

Aufruf aus dem Repo-Ordner: python3 tools/patch-j1.py
"""
import hashlib
import pathlib

ORDNER = pathlib.Path(__file__).resolve().parent.parent / "docs" / "flash" / "boards"
# (Adresse, alt, neu, Wirkung)
AENDERUNGEN = [
    (0x08000260, "03d1", "03e0", "Start: nicht auf Loslassen des Tasters warten"),
    (0x0800074E, "0bd1", "0be0", "Betrieb: Taster ignorieren"),
    (0x080007B6, "28bf00f042f8", "00bf00bf00bf", "kein Abschalten nach 8 min Inaktivitaet"),
]

for n in (0, 1):
    daten = bytearray((ORDNER / f"uartBus-{n}.bin").read_bytes())
    for adresse, alt, neu, _ in AENDERUNGEN:
        i = adresse - 0x08000000
        alt_b = bytes.fromhex(alt)
        if daten[i:i + len(alt_b)] != alt_b:
            raise SystemExit(f"#{n}: unerwartete Bytes bei {adresse:#x}, Abbruch")
        daten[i:i + len(alt_b)] = bytes.fromhex(neu)
    ziel = ORDNER / f"uartBus-{n}-j1.bin"
    ziel.write_bytes(daten)
    print(ziel.name, hashlib.md5(daten).hexdigest())
