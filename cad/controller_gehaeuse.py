"""Parametrisches Gehaeuse fuer die Motor-Controller-Platine iB-2018-REV1.0.

Koordinaten: Platinenmitte = (0,0). X = Laengsrichtung (130 mm), Y = Querrichtung (54 mm).
Y- = Vorderseite (Steckerreihe CN4/CN5/UART/Hall), Y+ = Rueckseite (Motor- und Akkukabel).
Platine haengt mit dem Kuehlkoerper nach unten auf vier Abstandshaltern.
Alle Schrauben: M3 Imbus, direkt in den Kunststoff (Kernloch 2,6 mm).
Aufruf: python3 controller_gehaeuse.py <Ausgabeordner>
"""
import sys, os
import cadquery as cq

# ---------- Messwerte Platine (mm) ----------
BOARD_L, BOARD_W = 130.0, 54.0
HOLE_DX, HOLE_DY = 124.0, 45.0       # Lochmitte zu Lochmitte
HOLE_OFF_X, HOLE_OFF_Y = 0.0, 0.0    # Versatz der Lochmitte zur Platinenmitte (ANNAHME: mittig)
PCB_T = 1.6
H_CAPS = 15.0                        # hoechstes Bauteil oben
H_SINK = 20.0                        # Kuehlkoerper unten

# ---------- Gehaeuse ----------
WALL, FLOOR, LID_T = 2.2, 2.4, 4.0
CLEAR_XY = 3.0                       # Luft Platine zu Innenwand je Seite
AIR_BELOW = 2.5                      # Luft Kuehlkoerper zu Boden
AIR_ABOVE = 3.5                      # Luft Kondensatoren zu Deckel
PILOT, THRU, CBORE_D, CBORE_H = 2.6, 3.4, 6.2, 2.6   # M3 in Kunststoff

IN_L, IN_W = BOARD_L + 2 * CLEAR_XY, BOARD_W + 2 * CLEAR_XY
OUT_L, OUT_W = IN_L + 2 * WALL, IN_W + 2 * WALL
Z_BOARD_BOT = FLOOR + H_SINK + AIR_BELOW
Z_BOARD_TOP = Z_BOARD_BOT + PCB_T
Z_TOP = Z_BOARD_TOP + H_CAPS + AIR_ABOVE   # Oberkante Wand
POST_D = 7.0
BOSS_D = 6.0
R_VERT, R_EDGE, R_SMALL = 1.5, 0.8, 0.5   # Rundungen: senkrechte Aussenecken, Ober-/Unterkanten, Oeffnungen
RIB_T = 3.0                          # Rippen Posten -> Wand
FLARE_D, FLARE_H = 11.0, 7.0         # Fuss-Verrundung der Posten (Kegel)

def box(l, w, h, cx=0, cy=0, z0=0):
    return cq.Workplane("XY").box(l, w, h, centered=(True, True, False)).translate((cx, cy, z0))

def cyl(d, h, x, y, z0=0):
    return cq.Workplane("XY").workplane(offset=z0).center(x, y).circle(d / 2).extrude(h)

def board_holes():
    return [(sx * HOLE_DX / 2 + HOLE_OFF_X, sy * HOLE_DY / 2 + HOLE_OFF_Y) for sx in (-1, 1) for sy in (-1, 1)]

def lid_screw_pos():
    return [(sx * IN_L / 2, sy * IN_W / 2) for sx in (-1, 1) for sy in (-1, 1)]

def vent_slots(z0, h, region_l=70, region_w=30, pitch=7.0, w=3.0):
    s = None
    n = int(region_l // pitch) + 1
    x0 = -(n - 1) * pitch / 2
    for i in range(n):
        slot = box(w, region_w, h, x0 + i * pitch, 0, z0)
        s = slot if s is None else s.union(slot)
    return s

def window(x0, x1, z0, h, c=4.0):
    """Fenster in der Vorderwand mit 45-Grad-Fasen oben (ohne Bruecke druckbar)."""
    w = x1 - x0
    pts = [(0, 0), (w, 0), (w, h - c), (w - c, h), (c, h), (0, h - c)]
    wp = cq.Workplane("XZ").polyline(pts).close().extrude(WALL * 3)   # XZ-Ebene extrudiert nach -Y
    return wp.translate((x0, -IN_W / 2 + WALL * 0.5, z0))

def make_base():
    outer = box(OUT_L, OUT_W, Z_TOP).edges("|Z").fillet(R_VERT).faces(">Z or <Z").edges().fillet(R_EDGE)
    cavity = box(IN_L, IN_W, Z_TOP, 0, 0, FLOOR)
    body = outer.cut(cavity)
    # Eckdome fuer die Deckelschrauben (Mitte = Innenecke), spaeter auf Aussenform beschnitten
    for (x, y) in lid_screw_pos():
        body = body.union(cyl(BOSS_D, Z_TOP, x, y))
    body = body.intersect(outer)
    # Abstandshalter fuer die Platine
    for (x, y) in board_holes():
        body = body.union(cyl(POST_D, Z_BOARD_BOT, x, y))
        cone = (cq.Workplane("XY").workplane(offset=FLOOR - 0.1).center(x, y).circle(FLARE_D / 2)
                .workplane(offset=FLARE_H + 0.1).circle(POST_D / 2).loft(combine=True))
        body = body.union(cone)
        sx, sy = (1 if x > 0 else -1), (1 if y > 0 else -1)
        z_rib = Z_BOARD_BOT - 1.0 - (FLOOR - 0.1)
        # Rippe in X-Richtung zur Schmalwand, Rippe in Y-Richtung zur Langwand
        lx = IN_L / 2 - abs(x) + 0.6
        body = body.union(box(lx, RIB_T, z_rib, x + sx * lx / 2, y, FLOOR - 0.1))
        ly = IN_W / 2 - abs(y) + 0.6
        body = body.union(box(RIB_T, ly, z_rib, x, y + sy * ly / 2, FLOOR - 0.1))
    # Kernloecher M3
    for (x, y) in board_holes():
        body = body.cut(cyl(PILOT, 12.0, x, y, Z_BOARD_BOT - 12.0))  # von Postenoberkante 12 mm tief
    for (x, y) in lid_screw_pos():
        body = body.cut(cyl(PILOT, 16.0, x, y, Z_TOP - 16.0))
    # Luftschlitze im Boden (unter dem Kuehlkoerper)
    body = body.cut(vent_slots(-0.1, FLOOR + 0.2))
    # Vorderwand: zwei Fenster fuer die Steckerreihe (Platinen-x 14..43 und 46..76)
    bx = -BOARD_L / 2
    zb = Z_BOARD_TOP - 1.0
    body = body.cut(window(bx + 14, bx + 43, zb, 14.0))
    body = body.cut(window(bx + 46, bx + 76, zb, 14.0))
    # Rueckwand: Kerben oben fuer 3 Motorkabel + Akkukabel (von oben offen, Deckel schliesst)
    notch_h = 9.0
    for xc, wd in ((bx + 22, 10.0), (bx + 51, 10.0), (bx + 78, 10.0), (bx + 117, 16.0)):
        body = body.cut(box(wd, WALL * 3, notch_h + 1, xc, IN_W / 2 + WALL * 0.5, Z_TOP - notch_h))
    body = round_openings(body)
    return body

def round_openings(body):
    """Kanten der Fenster/Kerben leicht runden (wenn die CAD-Engine es zulaesst)."""
    bx = -BOARD_L / 2
    zones = [((bx + 14 - 1, -OUT_W / 2 - 1, Z_BOARD_TOP - 2), (bx + 43 + 1, -IN_W / 2 + 1, Z_BOARD_TOP + 14.5)),
             ((bx + 46 - 1, -OUT_W / 2 - 1, Z_BOARD_TOP - 2), (bx + 76 + 1, -IN_W / 2 + 1, Z_BOARD_TOP + 14.5))]
    for xc, wd in ((bx + 22, 10.0), (bx + 51, 10.0), (bx + 78, 10.0), (bx + 117, 16.0)):
        zones.append(((xc - wd / 2 - 0.5, IN_W / 2 - 1, Z_TOP - 9.5), (xc + wd / 2 + 0.5, OUT_W / 2 + 1, Z_TOP - 0.5)))
    for p0, p1 in zones:
        for r in (R_SMALL, 0.35, 0.2):
            try:
                body = body.edges(cq.selectors.BoxSelector(p0, p1)).fillet(r)
                break
            except Exception:
                if r == 0.2:
                    print("Hinweis: Rundung einer Oeffnung uebersprungen", p0)
    return body

def make_lid():
    lid = box(OUT_L, OUT_W, LID_T).edges("|Z").fillet(R_VERT).faces(">Z or <Z").edges().fillet(R_EDGE)
    for (x, y) in lid_screw_pos():
        lid = lid.cut(cyl(THRU, LID_T + 1, x, y, -0.5))
        lid = lid.cut(cyl(CBORE_D, CBORE_H + 0.5, x, y, LID_T - CBORE_H))
    lid = lid.cut(vent_slots(-0.1, LID_T + 0.2, region_l=80, region_w=34))
    return lid

def make_template():
    """Kurze Pruefschablone: Platte + 4 niedrige Posten + Platinenumriss als 0,8 mm Kante."""
    t = box(IN_L, IN_W, 2.0)
    outline = box(BOARD_L, BOARD_W, 1.0, 0, 0, 2.0).cut(box(BOARD_L - 2.4, BOARD_W - 2.4, 1.2, 0, 0, 2.0))
    t = t.union(outline)
    for (x, y) in board_holes():
        t = t.union(cyl(POST_D, 7.0, x, y, 2.0))
        t = t.cut(cyl(PILOT, 6.0, x, y, 3.0))
    return t

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out, exist_ok=True)
    parts = {"Controller-Gehaeuse-Boden": make_base(),
             "Controller-Gehaeuse-Deckel": make_lid(),
             "Controller-Pruefschablone": make_template()}
    for name, p in parts.items():
        cq.exporters.export(p, os.path.join(out, name + ".stl"), tolerance=0.05, angularTolerance=0.1)
        cq.exporters.export(p, os.path.join(out, name + ".step"))
        bb = p.val().BoundingBox()
        print(f"{name}: {bb.xlen:.1f} x {bb.ylen:.1f} x {bb.zlen:.1f} mm, Volumen {p.val().Volume()/1000:.1f} cm3, gueltig={p.val().isValid()}")
    print(f"Innen: {IN_L} x {IN_W}, Wandhoehe {Z_TOP:.1f}, Platinenunterkante z={Z_BOARD_BOT:.1f}")
