"""Gehaeuse fuer ESP32-DevKit (52 x 29 mm) + Buck-Wandler-Modul (43,5 x 21 mm).

Koordinaten (mm): ESP32-Platine: Ecke vorne links = (0,0); ESP32 liegt um 180 Grad gedreht
gegenueber dem Foto: USB-C zeigt zur linken Wand, Antenne nach rechts, die Pinreihe mit D34..VIN/GND
liegt zur Reglerseite (hinten). Regler dahinter, in Fotoausrichtung (IN links, OUT rechts).
Alle Schrauben M3 Imbus direkt in den Kunststoff. Aufruf: python3 esp32_gehaeuse.py <Ausgabeordner>
"""
import sys, os
import cadquery as cq

# ---------- Messwerte ----------
ESP_L, ESP_W, ESP_H = 52.0, 29.0, 11.0     # Platine, Gesamthoehe mit Stiften (Nutzerangabe)
ESP_HOLE = 2.0                             # Lochmitte vom Rand
USB_OVER = 1.0                             # USB-C steht 1 mm ueber
BUCK_L, BUCK_W, BUCK_H = 43.5, 21.0, 13.0
BUCK_HOLE_X, BUCK_HOLE_Y = 7.0, 2.0        # diagonal gegenueberliegende Loecher
PCB_T = 1.6

# ---------- Anordnung ----------
GAP = 9.0                                  # Luft zwischen ESP32 und Regler (Kabel)
BUCK_X0, BUCK_Y0 = -1.5, ESP_W + GAP       # Regler links bei -1,5 (Antenne bleibt frei)
X0, X1, Y0, Y1 = -9.0, 92.0, -4.0, ESP_W + GAP + BUCK_W + 4.0   # Innenraum (links Kabel, rechts Verteiler-Bucht)

# ---------- Gehaeuse ----------
WALL, FLOOR, LID_T = 2.2, 3.0, 4.0
POST_H, POST_D = 6.0, 7.0
FLARE_D, FLARE_H = 10.0, 3.0
AIR_ABOVE = 4.0
PILOT, THRU, CBORE_D, CBORE_H = 2.6, 3.4, 6.2, 2.6
BOSS_D = 6.0
R_VERT, R_EDGE, R_SMALL = 1.5, 0.8, 0.5

# ---------- Verteiler (Masse und 5 V): Ringoesen uebereinander, M3 direkt in den Kunststoff ----------
TERM_D = 9.0                      # Sockel-Durchmesser (Ringoese ca. 7 mm)
TERM_TOP = FLOOR + 9.0            # Oberkante Sockel (z)
TERM_PILOT_DEPTH = 8.5            # Schraube greift 8 mm ins Material
GND_POS = (70.0, 14.0)            # Massepunkt (M3 x 20, bis ca. 10 Ringoesen)
V5_POS = (70.0, 50.0)             # 5-V-Punkt (M3 x 15, bis ca. 5 Ringoesen), 36 mm neben der Masse
SLOT_Y0, SLOT_Y1, SLOT_DEPTH, SLOT_R = ESP_W + 4.0, Y1 - 5.0, 14.0, 3.0   # Kabel-U-Schlitz in der linken Wand


IN_L, IN_W = X1 - X0, Y1 - Y0
CX, CY = (X0 + X1) / 2, (Y0 + Y1) / 2
OUT_L, OUT_W = IN_L + 2 * WALL, IN_W + 2 * WALL
Z_BOT = FLOOR + POST_H
Z_TOP = Z_BOT + max(ESP_H, BUCK_H) + AIR_ABOVE

def box(l, w, h, cx=0, cy=0, z0=0):
    return cq.Workplane("XY").box(l, w, h, centered=(True, True, False)).translate((cx, cy, z0))

def cyl(d, h, x, y, z0=0):
    return cq.Workplane("XY").workplane(offset=z0).center(x, y).circle(d / 2).extrude(h)

def esp_holes():
    return [(ESP_HOLE, ESP_HOLE), (ESP_L - ESP_HOLE, ESP_HOLE), (ESP_HOLE, ESP_W - ESP_HOLE), (ESP_L - ESP_HOLE, ESP_W - ESP_HOLE)]

def buck_holes():
    return [(BUCK_X0 + BUCK_HOLE_X, BUCK_Y0 + BUCK_W - BUCK_HOLE_Y), (BUCK_X0 + BUCK_L - BUCK_HOLE_X, BUCK_Y0 + BUCK_HOLE_Y)]

def lid_screw_pos():
    return [(x, y) for x in (X0, X1) for y in (Y0, Y1)] + [(58.0, Y0), (58.0, Y1)]

def left_window(y0, y1, z0, z1, c=3.0):
    """Fenster in der linken Wand (45-Grad-Fasen oben)."""
    pts = [(y0, z0), (y1, z0), (y1, z1 - c), (y1 - c, z1), (y0 + c, z1), (y0, z1 - c)]
    return cq.Workplane("YZ").polyline(pts).close().extrude(WALL + 3.0).translate((X0 - WALL - 1.0, 0, 0))

def make_base():
    outer = box(OUT_L, OUT_W, Z_TOP, CX, CY).edges("|Z").fillet(R_VERT).faces(">Z or <Z").edges().fillet(R_EDGE)
    body = outer.cut(box(IN_L, IN_W, Z_TOP, CX, CY, FLOOR))
    for (x, y) in lid_screw_pos():
        body = body.union(cyl(BOSS_D, Z_TOP, x, y))
    body = body.intersect(outer)
    for (x, y) in esp_holes() + buck_holes():
        body = body.union(cyl(POST_D, Z_BOT, x, y))
        cone = (cq.Workplane("XY").workplane(offset=FLOOR - 0.1).center(x, y).circle(FLARE_D / 2)
                .workplane(offset=FLARE_H + 0.1).circle(POST_D / 2).loft(combine=True))
        body = body.union(cone)
    for (x, y) in esp_holes() + buck_holes():
        body = body.cut(cyl(PILOT, 8.2, x, y, Z_BOT - 8.2))          # Skin unten 0,8 mm
    for (x, y) in lid_screw_pos():
        body = body.cut(cyl(PILOT, 14.0, x, y, Z_TOP - 14.0))
    # Verteiler-Sockel mit Ausrundung zum Boden
    for (x, y) in (GND_POS, V5_POS):
        body = body.union(cyl(TERM_D, TERM_TOP, x, y))
        cone = (cq.Workplane("XY").workplane(offset=FLOOR - 0.1).center(x, y).circle(TERM_D / 2 + 3.0)
                .workplane(offset=4.1).circle(TERM_D / 2).loft(combine=True))
        body = body.union(cone)
        body = body.cut(cyl(PILOT, TERM_PILOT_DEPTH, x, y, TERM_TOP - TERM_PILOT_DEPTH))
    # linke Wand: USB-C-Fenster + Kabel-U-Schlitz (nach oben offen, Deckel schliesst von oben)
    usb_y = ESP_W / 2
    zc = Z_BOT + PCB_T + 1.65
    body = body.cut(left_window(usb_y - 8.0, usb_y + 8.0, zc - 5.25, zc + 5.25))
    ny0, ny1 = SLOT_Y0, SLOT_Y1
    zb = Z_TOP - SLOT_DEPTH
    slot = (cq.Workplane("YZ").moveTo(ny0, Z_TOP + 1.0).lineTo(ny0, zb + SLOT_R).radiusArc((ny0 + SLOT_R, zb), SLOT_R)
            .lineTo(ny1 - SLOT_R, zb).radiusArc((ny1, zb + SLOT_R), SLOT_R).lineTo(ny1, Z_TOP + 1.0).close()
            .extrude(WALL + 3.0).translate((X0 - WALL - 1.0, 0, 0)))
    body = body.cut(slot)
    # Oeffnungskanten leicht runden (best effort)
    zones = [((X0 - WALL - 1.5, usb_y - 9.0, zc - 6.0), (X0 + 0.5, usb_y + 9.0, zc + 6.0)),
             ((X0 - WALL - 1.5, ny0 - 0.5, zb - 0.5), (X0 + 0.5, ny1 + 0.5, Z_TOP - 0.5))]
    for p0, p1 in zones:
        for r in (R_SMALL, 0.35, 0.2):
            try:
                body = body.edges(cq.selectors.BoxSelector(p0, p1)).fillet(r); break
            except Exception:
                if r == 0.2: print("Hinweis: Rundung einer Oeffnung uebersprungen", p0)
    return body

def make_lid():
    lid = box(OUT_L, OUT_W, LID_T, CX, CY).edges("|Z").fillet(R_VERT).faces(">Z or <Z").edges().fillet(R_EDGE)
    for (x, y) in lid_screw_pos():
        lid = lid.cut(cyl(THRU, LID_T + 1, x, y, -0.5))
        lid = lid.cut(cyl(CBORE_D, CBORE_H + 0.5, x, y, LID_T - CBORE_H))
    for yy in (BUCK_Y0 + 4.0, BUCK_Y0 + BUCK_W / 2, BUCK_Y0 + BUCK_W - 4.0):   # Luftschlitze ueber dem Regler
        lid = lid.cut(box(28.0, 3.0, LID_T + 0.2, BUCK_X0 + BUCK_L / 2 + 2.0, yy, -0.1))
    return lid

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out, exist_ok=True)
    parts = {"ESP32-Gehaeuse-Boden": make_base(), "ESP32-Gehaeuse-Deckel": make_lid()}
    for name, p in parts.items():
        cq.exporters.export(p, os.path.join(out, name + ".stl"), tolerance=0.05, angularTolerance=0.1)
        cq.exporters.export(p, os.path.join(out, name + ".step"))
        bb = p.val().BoundingBox()
        print(f"{name}: {bb.xlen:.1f} x {bb.ylen:.1f} x {bb.zlen:.1f} mm, {p.val().Volume()/1000:.1f} cm3, gueltig={p.val().isValid()}")
    print(f"Innen {IN_L} x {IN_W} x {Z_TOP-FLOOR:.1f}, Platinenunterkante z={Z_BOT}, Wandoberkante {Z_TOP}")
