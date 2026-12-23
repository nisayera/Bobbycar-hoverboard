"""Lenkeradapter fuer das Bobbycar: Huelse auf die 10-mm-Lenkstange, davor ein Vierschrauben-Klemmstueck fuer den Lenker.

Koordinaten (mm), Weltachsen: x = nach vorne (Fahrtrichtung), y = nach links, z = nach oben.
Ursprung E = Stelle, wo die Lenkstange aus dem Bobbycar kommt. Die Stange ist um ALPHA nach hinten geneigt.
Messwerte (Nutzer): Stange Ø10, 40 mm sichtbar, Querloch Ø5 mit Mitte 22 mm ueber E,
Lenkermitte (Klemmung) Ø29. Lenkermitte soll 80 mm hoeher und 60 mm weiter vorne liegen als die Stangenspitze;
der Klemmblock ist um ALPHA gedreht (Schraubenrichtung vorne-oben, parallel zur Stangenneigung).
Querloch (Arretierung) liegt quer (links-rechts, Richtung y), also wie die Lenkerachse. Per Parameter aenderbar.
Aufruf: python3 lenkeradapter.py <Ausgabeordner> [Neigung_in_Grad]
Ausgabe: Adapter (STEP in Konstruktionslage, STL liegend), Frontplatte, Pruefhuelse.
"""
import sys, os, math
import cadquery as cq

ALPHA = float(sys.argv[2]) if len(sys.argv) > 2 else 15.0   # Neigung der Stange nach hinten (geschaetzt, bitte messen!)
D_SHAFT, SHAFT_LEN = 10.0, 40.0
HOLE_Z, HOLE_D = 22.0, 5.0
BAR_D = 29.0
UP, FWD = 80.0, 60.0              # Lenker hoeher / weiter vorne als die Stangenspitze

# Huelse (Achsenkoordinate s entlang der Stange)
S0 = 0.0                          # Huelsenunterkante GERADE (senkrecht zur Stange, dreht sich beim Lenken in sich), beginnt bei E; tiefster Punkt ca. 3,6 mm UNTER E
S_CYL = 32.0                      # gerade Huelse bis hier, dann geht sie als gebogenes Rohr (gleicher Ø) zum Klemmblock
TUBE_L1, TUBE_L2 = 34.0, 26.0     # Kruemmung des Rohrs: Tangentenlaengen am Anfang / am Klemmblock
JOINT_R = 6.0                     # Abrundung am Uebergang Rohr -> Klemmblock
S_BORE_END = SHAFT_LEN + 2.5
R_SLV = 14.0                      # Huelsenradius (Ø28)
BORE = D_SHAFT + 0.3
RELIEF_D, RELIEF_TO = 18.0, 9.0   # Freiraum unten fuer eine evtl. Manschette am Stangenfuss
X_HOLE_D = HOLE_D + 0.4           # Bolzen M5
CB_D, CB_BOTTOM = 9.4, -8.8       # Senkung fuer Schraubenkopf (-y-Seite)
NUT5_AF, NUT5_BOTTOM = 8.3, 9.0   # Sechskanttasche fuer M5-Mutter (+y-Seite)

# Klemmung
BAR_BORE = BAR_D + 0.2
SPLIT = 0.3                       # Halber Spalt zwischen Koerper und Frontplatte
BOLT_Y, BOLT_Z = 21.0, 22.0       # Schraubenabstand: y = +-21, z = +-22 von der Lenkermitte
M6_HOLE, M6_CB_D, M6_CB_DEPTH = 6.5, 10.8, 6.2
M6_NUT_AF, M6_NUT_DEPTH = 10.3, 5.4
BLK_W, BLK_H = 2 * (BOLT_Y + 8.5), 2 * (BOLT_Z + 8.0)
REAR_T, FRONT_T = 21.2, 19.6      # Dicke hinten (Mutterseite) / vorne (Frontplatte), ab Spalt
ARM_HALF = 14.6                   # halbe Breite des Halses (y), Loft beult bis ca. 15,2 aus; Mutterntaschen beginnen bei y = 15,85
R_BLK, R_EDGE = 9.0, 4.0          # Rundungen: Ecken des Klemmblocks (|X), uebrige Kanten
R_BORE_EDGE = 1.5                 # Rundung der Lenkerbohrung


def rot_axis(shape):
    """Von Achsenkoordinaten (z entlang der Stange) in Weltkoordinaten: Stange nach hinten geneigt."""
    return shape.rotate((0, 0, 0), (0, 1, 0), -ALPHA)


def rot_blk(shape, sign=1):
    """Klemmblock um die Lenkerachse (y durch die Lenkermitte) drehen: Schraubenrichtung zeigt um ALPHA nach oben,
    die Klemmung steht also parallel zur Neigung der Stange. sign=-1 dreht zurueck (fuer den Druck)."""
    return shape.rotate((BX, 0, BZ), (BX, 1, BZ), -ALPHA * sign)


sa, ca = math.sin(math.radians(ALPHA)), math.cos(math.radians(ALPHA))
def axpt(s, off=0.0):             # Punkt (x,z) auf der Stangenachse bei s, off = Versatz nach vorne senkrecht zur Achse
    return (-s * sa + off * ca, s * ca + off * sa)

# Lage der Lenkermitte
tip = axpt(SHAFT_LEN)
BX, BZ = tip[0] + FWD, tip[1] + UP


def hull(pts):
    pts = sorted(set(pts))
    def cross(o, a, b): return (a[0]-o[0])*(b[1]-o[1]) - (a[1]-o[1])*(b[0]-o[0])
    lo, up = [], []
    for p in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 0: lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(up) >= 2 and cross(up[-2], up[-1], p) <= 0: up.pop()
        up.append(p)
    return lo[:-1] + up[:-1]


def sleeve_solid(top_s, s0=0.0):
    """Huelse (rund) von s0 bis top_s, in Achsenkoordinaten."""
    return cq.Workplane("XY").workplane(offset=s0).circle(R_SLV).extrude(top_s - s0)


def sleeve_cuts():
    """Bohrung, Freiraum, Querloch, Senkung, Mutterntasche (Achsenkoordinaten)."""
    bore = cq.Workplane("XY").workplane(offset=RELIEF_TO).circle(BORE / 2).extrude(S_BORE_END - RELIEF_TO)
    relief = cq.Workplane("XY").workplane(offset=S0 - 1.0).circle(RELIEF_D / 2).extrude(RELIEF_TO - S0 + 1.0)
    cross = cq.Workplane("XZ", origin=(0, 0, HOLE_Z)).circle(X_HOLE_D / 2).extrude(20, both=True)
    # Senkung (Kopf) auf der -y-Seite; XZ-Normale zeigt nach -y: workplane(offset=-CB_BOTTOM)
    cbore = cq.Workplane("XZ", origin=(0, 0, HOLE_Z)).workplane(offset=-CB_BOTTOM).circle(CB_D / 2).extrude(10)
    nut = (cq.Workplane("XZ", origin=(0, 0, HOLE_Z)).workplane(offset=-NUT5_BOTTOM)
           .polygon(6, NUT5_AF / math.cos(math.radians(30))).extrude(-10))
    return [bore, relief, cross, cbore, nut]


def tube_path(xr):
    """Mittellinie des Rohrs (x, z): Bezier von der Huelsenachse (s = S_CYL) zur Rueckseite des Klemmblocks."""
    p0 = axpt(S_CYL)
    d = SPLIT + REAR_T - 6.0                       # Rohr endet 6 mm hinter der Rueckseite im Block
    p3 = (BX - d * ca, BZ - d * sa)                 # Block ist um ALPHA gedreht: Rohr kommt in Richtung "vorne-oben" an
    p1 = (p0[0] - sa * TUBE_L1, p0[1] + ca * TUBE_L1)
    p2 = (p3[0] - ca * TUBE_L2, p3[1] - sa * TUBE_L2)
    pts = []
    for i in range(0, 41):
        t = i / 40.0
        a_, b_, c_, d_ = (1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3
        pts.append((a_ * p0[0] + b_ * p1[0] + c_ * p2[0] + d_ * p3[0], a_ * p0[1] + b_ * p1[1] + c_ * p2[1] + d_ * p3[1]))
    return pts


def tube(xr):
    """Gebogenes Rohr (Ø wie die Huelse) von der Huelse bis in den Klemmblock."""
    pts = tube_path(xr)
    edge = cq.Edge.makeSpline([cq.Vector(x, 0, z) for x, z in pts],
                              tangents=[cq.Vector(-sa, 0, ca), cq.Vector(ca, 0, sa)])
    plane = cq.Plane(origin=(pts[0][0], 0, pts[0][1]), xDir=(0, 1, 0), normal=(-sa, 0, ca))
    return cq.Workplane(plane).circle(R_SLV).sweep(cq.Workplane("XY").add(cq.Wire.assembleEdges([edge])), transition="round")


def rounded_block(x0, t):
    """Klemmblock-Rohling: Ecken (|X) gross, alle uebrigen Kanten rund."""
    b = (cq.Workplane("XY").box(t, BLK_W, BLK_H, centered=(False, True, True)).translate((x0, 0, BZ))
         .edges("|X").fillet(R_BLK))
    return b.edges().fillet(R_EDGE)


def round_bore_edges(shape):
    """Kanten der Lenkerbohrung leicht verrunden."""
    try:
        sel = cq.selectors.BoxSelector((BX - 20, -40, BZ - 20), (BX + 20, 40, BZ + 20))
        r = shape.edges(sel).edges("%CIRCLE").fillet(R_BORE_EDGE)
        return r if r.val().isValid() else shape
    except Exception as e:
        print("Bohrungskanten nicht verrundet:", str(e)[:60])
        return shape


def build_adapter():
    sleeve = rot_axis(sleeve_solid(S_CYL, S0))
    # Uebergang: weicher, massiver Hals (Loft ueber drei Querschnitte): Huelsenkreis -> breites Langloch -> Klemmblock
    xr = BX - SPLIT - REAR_T
    arm = tube(xr)
    block = rot_blk(rounded_block(xr, REAR_T))
    body = sleeve.union(arm).union(block)
    try:   # Uebergang Rohr -> Klemmblock: grosse Rundung
        rc = (BX - (SPLIT + REAR_T) * ca, BZ - (SPLIT + REAR_T) * sa)       # Mitte der Rueckseite
        sel = cq.selectors.BoxSelector((rc[0] - 18, -18, rc[1] - 18), (rc[0] + 18, 18, rc[1] + 18))
        j = body.edges(sel).fillet(JOINT_R)
        if j.val().isValid():
            body = j
        else:
            print("Rundung am Uebergang ungueltig")
    except Exception as e:
        print("Uebergangsrundung nicht moeglich:", str(e)[:60])
    # Lenkerklemme
    bar = cq.Workplane("XZ", origin=(BX, 0, BZ)).circle(BAR_BORE / 2).extrude(BLK_W, both=True)
    body = round_bore_edges(body.cut(bar))
    for c in sleeve_cuts():
        body = body.cut(rot_axis(c))
    # Schrauben M6: Loch + Sechskanttasche hinten
    for sy in (-BOLT_Y, BOLT_Y):
        for sz in (-BOLT_Z, BOLT_Z):
            hole = cq.Workplane("YZ", origin=(xr - 1, sy, BZ + sz)).circle(M6_HOLE / 2).extrude(REAR_T + 2)
            nut = (cq.Workplane("YZ", origin=(xr - 1, sy, BZ + sz)).transformed(rotate=(0, 0, 30))
                   .polygon(6, M6_NUT_AF / math.cos(math.radians(30))).extrude(M6_NUT_DEPTH + 1))
            body = body.cut(rot_blk(hole)).cut(rot_blk(nut))
    return body


def build_faceplate():
    x0 = BX + SPLIT
    fp = rounded_block(x0, FRONT_T)   # in der ungedrehten Lage (Schrauben waagerecht), am Ende gedreht
    bar = cq.Workplane("XZ", origin=(BX, 0, BZ)).circle(BAR_BORE / 2).extrude(BLK_W, both=True)
    fp = round_bore_edges(fp.cut(bar))
    for sy in (-BOLT_Y, BOLT_Y):
        for sz in (-BOLT_Z, BOLT_Z):
            hole = cq.Workplane("YZ", origin=(x0 - 1, sy, BZ + sz)).circle(M6_HOLE / 2).extrude(FRONT_T + 2)
            cb = cq.Workplane("YZ", origin=(x0 + FRONT_T - M6_CB_DEPTH, sy, BZ + sz)).circle(M6_CB_D / 2).extrude(M6_CB_DEPTH + 1)
            fp = fp.cut(hole).cut(cb)
    return rot_blk(fp)


def build_test_sleeve():
    s = sleeve_solid(S_BORE_END + 4.0, S0)
    for c in sleeve_cuts():
        s = s.cut(c)
    return s


def export(shape, name, out, lay_flat=None):
    cq.exporters.export(shape, os.path.join(out, name + ".step"))
    s = shape
    if lay_flat == "y":     # +y nach oben, auf die Seite gelegt, Boden z = 0
        s = s.rotate((0, 0, 0), (1, 0, 0), 90)
    elif lay_flat == "x":   # Frontplatte: erst zurueck in die ungedrehte Lage, dann Vorderseite auf das Druckbett (+x nach unten)
        s = rot_blk(s, -1).rotate((0, 0, 0), (0, 1, 0), 90)
    elif lay_flat == "z":   # Pruefhuelse: stehend, Stangenachse senkrecht
        pass
    bb = s.val().BoundingBox()
    s = s.translate((-bb.xmin, -bb.ymin, -bb.zmin))
    cq.exporters.export(s, os.path.join(out, name + ".stl"), tolerance=0.02, angularTolerance=0.1)


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out, exist_ok=True)
    adapter, plate, test = build_adapter(), build_faceplate(), build_test_sleeve()
    print(f"Neigung {ALPHA} Grad, Stangenspitze ({tip[0]:.1f}, {tip[1]:.1f}), Lenkermitte ({BX:.1f}, {BZ:.1f}) -> +{BX-tip[0]:.0f} vor, +{BZ-tip[1]:.0f} hoch")
    for n, s in (("Adapter", adapter), ("Frontplatte", plate), ("Pruefhuelse", test)):
        v = s.val()
        print(n, "Solids:", s.solids().size(), "gueltig:", v.isValid(), f"Volumen {v.Volume()/1000:.1f} cm3")
    export(adapter, "Lenkeradapter-Koerper", out, "y")
    export(plate, "Lenkeradapter-Frontplatte", out, "x")
    export(test, "Lenkeradapter-Pruefhuelse", out, "z")
