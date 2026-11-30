# -*- coding: utf-8 -*-
"""
Macropad - Fusion 360 script: the complete case (phase 6b).

Creates four components, each with a readable timeline:
  TopPlate   1.5 mm plate, tilted by `tilt_angle`: 9 switch holes, encoder hole, display
             seat (the one validated with TestPlate), 4 screw holes.
  Base       tray with vertical walls, wedge-shaped top, screw bosses, Pico posts, USB
             opening, feet recesses and magnet pockets.
  Lid        shell that covers the pad (magnets in the side walls). Its outer top is tilted
             by `stand_tilt`: turned into a stand, the pad sits on it (extra tilt, magnets
             in the base bottom and the lid top). The top slab holds the cable bay.
  CableDoor  plate closing the cable bay at the back, held by two magnets.

How the script is organized
  * Everything is in mm in the PARAMS table; Fusion works in cm internally, so values read
    back from a parameter (.value) are cm. Edit PARAMS and run again: each run creates a
    NEW document and never touches the current one.
  * User parameters are created with clear names and comments (Modify > Change Parameters).
    Layout positions are computed by the script, so after changing a value, run the script
    again instead of editing the parameter in Fusion.
  * World frame: X across the pad (centered), Y front -> back, Z up, table at z = 0.
  * TopPlate is built flat in its own local frame (u across, v along the plate from the
    front edge, z = plate normal) and the component is placed tilted.
  * Base, Lid and CableDoor are built in the world frame. Points are given in world
    coordinates and converted with Sketch.modelToSketchSpace, so the sketch axis
    conventions of Fusion do not matter.
  * Extrusion directions are chosen by comparing the sketch normal with the wanted
    direction, so a flipped plane does not flip the result.
"""

import math
import traceback

import adsk.core
import adsk.fusion

MM = 0.1  # 1 mm in Fusion internal units (cm)

# Mirror the pad (encoder column on the left). Only positions are mirrored.
MIRROR = False

# The lid wraps the whole pad: hide Lid and CableDoor at the end so that TopPlate and Base
# are visible. Turn them back on with the light bulb in the browser tree.
HIDE_LID_AT_END = True
OCCURRENCES = {}

# (name, expression, unit, comment). An expression can only use parameters above it.
PARAMS = [
    # --- general geometry
    ("tilt_angle", "12 deg", "deg", "Wedge angle of the plate (was 8)"),
    ("stand_tilt", "7 deg", "deg", "Extra angle given by the lid used as a stand (12 + 7 = 19)"),
    ("front_h", "16 mm", "mm", "Height of the plate underside at the front edge"),
    ("case_wall", "3 mm", "mm", "Base wall thickness (3 mm leaves 0.8 mm over the magnet pockets)"),
    ("floor_t", "3 mm", "mm", "Base floor thickness"),
    ("plate_thickness", "1.5 mm", "mm", "TopPlate thickness"),
    ("lid_wall", "3 mm", "mm", "Lid wall thickness"),
    ("lid_clearance", "0.3 mm", "mm", "Gap between the lid and the base, per side"),
    ("corner_r", "6 mm", "mm", "Radius of the vertical outer corners (plate, base; the lid follows)"),
    ("base_edge_r", "2 mm", "mm", "Radius of the base bottom edge"),
    ("lid_top_r", "3 mm", "mm", "Radius of the lid top edge"),
    ("door_r", "1.5 mm", "mm", "Radius of the door corners"),
    ("logo_dot_d", "3.4 mm", "mm", "Logo: dot diameter"),
    ("logo_pitch", "4.4 mm", "mm", "Logo: distance between dot centers"),
    ("logo_deep", "0.8 mm", "mm", "Logo: depth of the dots forming the U"),
    ("logo_shallow", "0.3 mm", "mm", "Logo: depth of the two faint dots"),
    ("tol", "0.15 mm", "mm", "Clearance for switch/encoder holes (verified)"),
    ("display_tol", "0.4 mm", "mm", "Clearance for the glass pocket and the FPC/pin reliefs"),
    ("display_pcb_tol", "0.5 mm", "mm", "Clearance for the display PCB pocket"),

    # --- layout
    ("key_pitch", "19.05 mm", "mm", "Distance between key centers"),
    ("m_side", "3 mm", "mm", "Inner margin on the grid side (keeps the left screw bosses clear of the keys)"),
    ("col_gap", "3 mm", "mm", "Gap between the key grid and the display/encoder column"),
    ("screw_strip", "8 mm", "mm", "Strip beside the column that holds the right screws"),
    ("enc_front", "11.5 mm", "mm", "Inner front wall -> encoder axis"),
    ("enc_body_half", "6 mm", "mm", "Half of the encoder body (12 x 12 mm)"),
    ("enc_gap", "1.5 mm", "mm", "Gap between the encoder body and the display boss"),
    ("back_gap", "1 mm", "mm", "Gap between the display boss and the inner back wall"),

    # --- switch / encoder (verified with the test plates)
    ("switch_cutout", "14 mm", "mm", "Nominal square hole for an MX switch"),
    ("switch_hole", "switch_cutout + tol", "mm", "Printed switch hole side"),
    ("encoder_thread_d", "7 mm", "mm", "Encoder thread diameter (M7)"),
    ("encoder_clearance", "0.2 mm", "mm", "Extra clearance for the thread (on top of tol)"),
    ("encoder_hole_d", "encoder_thread_d + encoder_clearance + tol", "mm", "Printed encoder hole"),
    ("key_h", "14 mm", "mm", "Switch + keycap height above the plate"),
    ("knob_top", "18 mm", "mm", "Knob top above the plate (shaft 19.5 mm - plate 1.5 mm)"),
    ("lid_headroom", "1.5 mm", "mm", "Gap between the highest part of the pad and the lid ceiling"),

    # --- screws (M3 straight into the plastic) and magnets (4 x 2 mm)
    ("screw_clear_d", "3.4 mm", "mm", "Clearance hole for an M3 screw in the plate"),
    ("screw_pilot_d", "2.7 mm", "mm", "Pilot hole for an M3 screw in the base bosses"),
    ("screw_boss_d", "8 mm", "mm", "Screw boss diameter"),
    ("screw_depth", "12 mm", "mm", "Pilot hole depth below the plate underside"),
    ("magnet_d", "4 mm", "mm", "Magnet diameter"),
    ("magnet_h", "2 mm", "mm", "Magnet height"),
    ("magnet_pocket_d", "magnet_d + 0.2 mm", "mm", "Magnet pocket diameter (tune with a test print)"),
    ("magnet_pocket_depth", "magnet_h + 0.2 mm", "mm", "Magnet pocket depth"),

    # --- display module (validated with TestPlate)
    ("display_pcb_d", "37.8 mm", "mm", "PCB diameter"),
    ("display_pcb_t", "1.5 mm", "mm", "PCB thickness"),
    ("display_glass_d", "35.6 mm", "mm", "Panel diameter"),
    ("display_total_h", "3.5 mm", "mm", "PCB + glass thickness"),
    ("display_glass_h", "display_total_h - display_pcb_t", "mm", "Glass stack height above the PCB"),
    ("display_active_d", "32.4 mm", "mm", "Active area diameter"),
    ("display_tab_w", "22.8 mm", "mm", "PCB tab width"),
    ("display_total_l", "45.6 mm", "mm", "PCB length, top of the arc -> end of the tab"),
    ("display_tab_reach", "display_total_l - display_pcb_d / 2", "mm", "Display center -> end of the tab"),
    ("display_fpc_w", "17 mm", "mm", "FPC width (kept for reference)"),
    ("display_fpc_out", "3.5 mm", "mm", "FPC extent beyond the glass circle"),
    ("display_fpc_h", "1.9 mm", "mm", "FPC height above the PCB"),
    ("display_pin_h", "1.5 mm", "mm", "Pin solder tips height above the PCB front face"),
    ("display_pin_edge", "1.5 mm", "mm", "Tab end edge -> pin row center"),
    ("display_hole_d", "2 mm", "mm", "PCB mounting hole diameter"),
    ("display_hole_left", "1.7 mm", "mm", "Left tab edge -> left hole center"),
    ("display_hole_pitch", "19.2 mm", "mm", "Distance between hole centers"),
    ("display_hole_edge", "6 mm", "mm", "Tab end edge -> hole centers"),
    ("display_hole_x1", "-display_tab_w / 2 + display_hole_left", "mm", "Left hole x"),
    ("display_hole_x2", "display_hole_x1 + display_hole_pitch", "mm", "Right hole x"),
    ("display_hole_y", "display_tab_reach - display_hole_edge", "mm", "Holes: distance from the center"),
    ("display_peg_d", "1.5 mm", "mm", "Round peg"),
    ("display_peg2_w", "1 mm", "mm", "Blade peg width"),
    ("display_peg2_l", "1.7 mm", "mm", "Blade peg length"),
    ("display_peg_extra", "0.8 mm", "mm", "Pegs protrusion below the PCB"),
    ("display_recess", "0.8 mm", "mm", "Glass top -> plate top face"),
    ("display_seat_t", "display_glass_h + display_recess - plate_thickness", "mm", "PCB seat depth"),
    ("display_wall", "1.2 mm", "mm", "Wall around the PCB pocket"),
    ("display_wall_h", "display_pcb_t", "mm", "Pocket wall height"),
    ("display_pocket_w", "display_pcb_d + display_pcb_tol", "mm", "PCB pocket width"),
    ("display_pocket_top", "display_pcb_d / 2 + display_pcb_tol / 2", "mm", "Pocket edge above the center"),
    ("display_pocket_bottom", "display_tab_reach + display_pcb_tol", "mm", "Pocket edge below the center"),
    ("display_pocket_l", "display_pocket_top + display_pocket_bottom", "mm", "PCB pocket length"),
    ("display_pocket_cy", "(display_pocket_top - display_pocket_bottom) / 2", "mm", "Pocket center y"),
    ("display_boss_w", "display_pocket_w + 2 * display_wall", "mm", "Boss width"),
    ("display_boss_l", "display_pocket_l + 2 * display_wall", "mm", "Boss length"),
    ("display_window_d", "display_active_d + 1 mm", "mm", "Visible window diameter"),
    ("display_glass_pocket_d", "display_glass_d + display_tol", "mm", "Glass pocket diameter"),
    ("display_glass_pocket_h", "display_glass_h + 0.2 mm", "mm", "Glass pocket height"),
    ("display_fpc_pocket_w", "display_fpc_w + display_tol", "mm", "FPC relief width"),
    ("display_fpc_pocket_l", "display_glass_d / 2 + display_fpc_out + display_tol", "mm", "FPC relief length"),
    ("display_fpc_pocket_h", "display_fpc_h + 0.2 mm", "mm", "FPC relief height"),
    ("display_ear_w", "display_glass_pocket_d", "mm", "Straight-sided relief width"),
    ("display_ear_l", "display_glass_d / 2 + 1 mm", "mm", "Straight-sided relief length"),
    ("display_pin_pocket_w", "21 mm", "mm", "Pin relief width"),
    ("display_pin_pocket_l", "4 mm", "mm", "Pin relief length"),
    ("display_pin_pocket_h", "display_pin_h + 0.3 mm", "mm", "Pin relief height"),

    # --- Raspberry Pi Pico: components up, under the key grid, held by M2 screws into the posts.
    # BOOTSEL is reached by opening the case: the plate with the display comes off.
    ("pico_l", "51 mm", "mm", "Pico length"),
    ("pico_hole_dx", "11.4 mm", "mm", "Pico mounting holes, across"),
    ("pico_hole_dy", "47 mm", "mm", "Pico mounting holes, along"),
    ("pico_post_d", "5.5 mm", "mm", "Pico post diameter"),
    ("pico_post_h", "3.5 mm", "mm", "Pico post height above the floor"),
    ("pico_pcb_t", "1 mm", "mm", "Pico PCB thickness"),
    ("pico_screw_pilot_d", "1.7 mm", "mm", "Pilot hole for an M2 self-tapping screw in the post (Pico holes are 2.1 mm)"),
    ("pico_screw_depth", "5 mm", "mm", "Pilot hole depth below the post top (M2 x 6 screw: 1 mm PCB + 5 mm thread)"),
    ("pico_gap", "0.8 mm", "mm", "Gap between the Pico end and the inner back wall"),
    ("pico_top_h", "2.6 mm", "mm", "Tallest part on the Pico top face (micro-USB connector)"),
    ("switch_under", "6.5 mm", "mm", "How far switch pins reach below the plate underside (conservative)"),
    ("usb_plug_w", "10.5 mm", "mm", "Micro-USB cable plug overmold, width (measured)"),
    ("usb_plug_h", "7.5 mm", "mm", "Micro-USB cable plug overmold, height (measured)"),
    ("usb_clear", "1 mm", "mm", "Total clearance around the plug in the USB opening"),
    ("usb_axis_z", "floor_t + pico_post_h + pico_pcb_t + 1.3 mm", "mm",
     "Height of the micro-USB connector axis (Pico components up: connector 2.6 mm tall on the PCB)"),
    ("usb_open_w", "usb_plug_w + usb_clear", "mm", "USB opening width"),
    ("usb_open_h", "usb_plug_h + usb_clear", "mm", "USB opening height, centered on the connector axis"),
    ("feet_d", "9 mm", "mm", "Rubber feet recess diameter"),
    ("feet_depth", "1 mm", "mm", "Rubber feet recess depth"),

    # --- cable bay and door
    ("bay_h", "8 mm", "mm", "Cable bay height"),
    ("bay_w", "80 mm", "mm", "Cable bay width"),
    ("bay_floor", "2.4 mm", "mm", "Material under the bay"),
    ("bay_roof", "2.4 mm", "mm", "Material over the bay"),
    ("bay_y0", "17 mm", "mm", "Bay start, from the base front edge"),
    ("door_w", "100 mm", "mm", "Door width"),
    ("door_h", "14 mm", "mm", "Door height"),
    ("door_t", "3.2 mm", "mm", "Door thickness"),
    ("door_magnet_x", "46 mm", "mm", "Door magnets: distance from the center"),
]

_step = ["init"]
WARNINGS = []


# ---------------------------------------------------------------------------
# Generic helpers
# ---------------------------------------------------------------------------
def step(name):
    """Remember which step is running, to give a useful error message."""
    _step[0] = name


def vi(x):
    """ValueInput from an expression string or from a number in cm."""
    if isinstance(x, str):
        return adsk.core.ValueInput.createByString(x)
    return adsk.core.ValueInput.createByReal(x)


def prm(design, name):
    """Value of a user parameter in internal units (cm, or radians for angles)."""
    p = design.userParameters.itemByName(name)
    if p is None:
        raise RuntimeError("Missing user parameter: " + name)
    return p.value


def add_params(design):
    """Create (or update) all user parameters from the PARAMS table."""
    step("user parameters")
    ups = design.userParameters
    for name, expr, unit, comment in PARAMS:
        existing = ups.itemByName(name)
        if existing is not None:
            existing.expression = expr
            existing.comment = comment
        else:
            ups.add(name, vi(expr), unit, comment)


def add_computed(design, name, value_cm, comment):
    """Add a read-only-by-convention parameter computed by the script."""
    expr = "{:.3f} mm".format(value_cm / MM)
    existing = design.userParameters.itemByName(name)
    if existing is not None:
        existing.expression = expr
    else:
        design.userParameters.add(name, vi(expr), "mm", comment)


def vec(x, y, z):
    return adsk.core.Vector3D.create(x, y, z)


def p3(x, y, z=0.0):
    return adsk.core.Point3D.create(x, y, z)


def plane_dist(plane, point):
    """Signed distance of a model-space point from a construction plane."""
    g = plane.geometry
    n, o = g.normal, g.origin
    return n.x * (point.x - o.x) + n.y * (point.y - o.y) + n.z * (point.z - o.z)


def plane_through(comp, base_plane, point, name):
    """Plane parallel to `base_plane`, passing through a model-space point."""
    d = plane_dist(base_plane, point)
    if abs(d) < 1e-9:
        return base_plane
    for sign in (1, -1):
        inp = comp.constructionPlanes.createInput()
        inp.setByOffset(base_plane, vi(sign * d))
        pl = comp.constructionPlanes.add(inp)
        if abs(plane_dist(pl, point)) < 1e-4:
            pl.name = name
            return pl
        pl.deleteMe()
    raise RuntimeError("Could not build plane " + name)


def tilted_plane(comp, angle, point, name):
    """Plane through `point`, containing a line parallel to X, rising towards +Y.

    Its normal is (0, -sin, cos) up to sign. Both rotation signs and both offset
    signs are tried, and the result is verified, so Fusion's conventions do not matter.
    """
    want = vec(0, -math.sin(angle), math.cos(angle))
    for sign in (1, -1):
        inp = comp.constructionPlanes.createInput()
        inp.setByAngle(comp.xConstructionAxis, vi(sign * angle), comp.xYConstructionPlane)
        base = comp.constructionPlanes.add(inp)
        n = base.geometry.normal
        if abs(abs(n.dotProduct(want)) - 1.0) < 1e-6:
            return plane_through(comp, base, point, name)
        base.deleteMe()
    raise RuntimeError("Could not build the tilted plane " + name)


def new_sketch(comp, plane, name):
    sk = comp.sketches.add(plane)
    sk.name = name
    return sk


def sk_normal(sk):
    return sk.xDirection.crossProduct(sk.yDirection)


def sk_pt(sk, p):
    """Model-space point -> sketch-space point (z forced to 0)."""
    q = sk.modelToSketchSpace(p)
    return adsk.core.Point3D.create(q.x, q.y, 0.0)


def m_poly(sk, pts):
    """Closed polygon from model-space (x, y, z) points."""
    sp = [sk_pt(sk, p3(*q)) for q in pts]
    lines = sk.sketchCurves.sketchLines
    first = lines.addByTwoPoints(sp[0], sp[1])
    prev = first
    for q in sp[2:]:
        prev = lines.addByTwoPoints(prev.endSketchPoint, q)
    lines.addByTwoPoints(prev.endSketchPoint, first.startSketchPoint)


def m_circle(sk, c, d):
    """Circle, center in model space (x, y, z), diameter d (cm)."""
    sk.sketchCurves.sketchCircles.addByCenterRadius(sk_pt(sk, p3(*c)), d / 2.0)


def m_rect(sk, c1, c2):
    """Axis-aligned rectangle from two opposite model-space corners."""
    sk.sketchCurves.sketchLines.addTwoPointRectangle(sk_pt(sk, p3(*c1)), sk_pt(sk, p3(*c2)))


def profiles(sk):
    col = adsk.core.ObjectCollection.create()
    for i in range(sk.profiles.count):
        col.add(sk.profiles.item(i))
    if col.count == 0:
        raise RuntimeError("Sketch '{}' has no closed profile".format(sk.name))
    return col


def set_participants(comp, inp, operation):
    """Restrict a cut/join to the bodies of the SAME component.

    By default Fusion lets a cut act on the bodies of every component: the lid cavity
    would then empty the base and the plate. Only the component's own bodies take part.
    """
    if operation == "new":
        return
    bodies = [comp.bRepBodies.item(i) for i in range(comp.bRepBodies.count)]
    if not bodies:
        raise RuntimeError("No body in component '{}' to cut or join".format(comp.name))
    inp.participantBodies = bodies


def edge_ends(edge):
    """Start and end points of an edge, in the component's coordinates (cm)."""
    return edge.startVertex.geometry, edge.endVertex.geometry


def is_line(edge):
    return edge.geometry.curveType == adsk.core.Curve3DTypes.Line3DCurveType


def find_edges(body, predicate):
    """Edges of a body for which predicate(edge, p1, p2) is true."""
    found = []
    for i in range(body.edges.count):
        e = body.edges.item(i)
        try:
            a, b = edge_ends(e)
            if predicate(e, a, b):
                found.append(e)
        except Exception:
            continue
    return found


def fillet_edges(comp, edges, radius, name, chain=True):
    """Constant-radius fillet. A failure only adds a warning: the model is still complete."""
    try:
        if not edges:
            raise RuntimeError("no edge found")
        col = adsk.core.ObjectCollection.create()
        for e in edges:
            col.add(e)
        inp = comp.features.filletFeatures.createInput()
        inp.addConstantRadiusEdgeSet(col, vi(radius), chain)
        comp.features.filletFeatures.add(inp).name = name
    except Exception:
        WARNINGS.append("{}: not applied ({})".format(name, traceback.format_exc(limit=0).strip()))


def round_outer_corners(comp, body, half_w, y_values, z_axis_len_min, radius, name):
    """Fillet the four vertical outer corner edges (parallel to Z, at x = +-half_w)."""
    tol = 1e-3

    def pred(e, a, b):
        return (is_line(e) and abs(a.x - b.x) < tol and abs(a.y - b.y) < tol
                and abs(a.z - b.z) > z_axis_len_min
                and abs(abs(a.x) - half_w) < tol
                and any(abs(a.y - y) < tol for y in y_values))
    fillet_edges(comp, find_edges(body, pred), radius, name, chain=False)


def bottom_outer_edges(body, tol=1e-3):
    """Edges of the outer loop of the flat bottom face (the face at z = 0 facing down)."""
    best = None
    for f in body.faces:
        if f.geometry.surfaceType != adsk.core.SurfaceTypes.PlaneSurfaceType:
            continue
        n = f.geometry.normal
        if n.z < -0.999 and abs(f.pointOnFace.z) < tol and (best is None or f.area > best.area):
            best = f
    if best is None:
        return []
    for loop in best.loops:
        if loop.isOuter:
            return [e for e in loop.edges]
    return []


def extrude(comp, sk, operation, dist, wanted=None, symmetric=False, name=None):
    """Extrude every profile of a sketch.

    dist: number in cm or expression string. wanted: model-space direction the extrusion
    should go (checked against the sketch normal). symmetric: dist is the full length.
    """
    op = {"new": adsk.fusion.FeatureOperations.NewBodyFeatureOperation,
          "join": adsk.fusion.FeatureOperations.JoinFeatureOperation,
          "cut": adsk.fusion.FeatureOperations.CutFeatureOperation}[operation]
    inp = comp.features.extrudeFeatures.createInput(profiles(sk), op)
    set_participants(comp, inp, operation)
    if symmetric:
        inp.setSymmetricExtent(vi(dist), True)
    else:
        direction = adsk.fusion.ExtentDirections.PositiveExtentDirection
        if wanted is not None and sk_normal(sk).dotProduct(wanted) < 0:
            direction = adsk.fusion.ExtentDirections.NegativeExtentDirection
        inp.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(vi(dist)), direction)
    feat = comp.features.extrudeFeatures.add(inp)
    if name:
        feat.name = name
    return feat


UP = vec(0, 0, 1)
DOWN = vec(0, 0, -1)
FWD = vec(0, 1, 0)
BACK_ = vec(0, -1, 0)


# ---------------------------------------------------------------------------
# Layout (cm)
# ---------------------------------------------------------------------------
def compute_layout(design):
    """All positions of the pad, in the plate-local frame (u across, v along the plate)."""
    p = lambda n: prm(design, n)
    wall, pitch = p("case_wall"), p("key_pitch")
    theta = p("tilt_angle")
    boss_w = p("display_boss_w")
    col_w = boss_w + 0.6 * MM

    inner_w = p("m_side") + 3 * pitch + p("col_gap") + col_w + p("screw_strip")
    W = inner_w + 2 * wall

    v_e = wall + p("enc_front")
    v_d = v_e + p("display_pocket_bottom") + p("display_wall") + p("enc_body_half") + p("enc_gap")
    Dp = v_d + p("display_pocket_top") + p("display_wall") + p("back_gap") + wall
    sgn = -1.0 if MIRROR else 1.0

    u_g = sgn * (-inner_w / 2 + p("m_side") + 1.5 * pitch)
    u_c = sgn * (-inner_w / 2 + p("m_side") + 3 * pitch + p("col_gap") + col_w / 2)
    v_g = Dp / 2.0

    keys = []
    for r in range(3):
        for c in range(3):
            keys.append((u_g + (c - 1) * pitch, v_g + (1 - r) * pitch))

    sx = inner_w / 2 - 4 * MM
    screws = [(-sx, wall + 4 * MM), (sx, wall + 4 * MM),
              (-sx, Dp - wall - 4 * MM), (sx, Dp - wall - 4 * MM)]

    # Logo: in the free area between the key grid and the encoder.
    side = 1.0 if MIRROR else -1.0
    logo_u = u_c + side * 14 * MM
    logo_v = v_e - 1 * MM

    return {
        "logo_u": logo_u, "logo_v": logo_v,
        "inner_w": inner_w, "W": W, "Dp": Dp, "D_b": Dp * math.cos(theta),
        "u_g": u_g, "u_c": u_c, "v_e": v_e, "v_d": v_d, "keys": keys, "screws": screws,
        "pico_u": u_g,  # the Pico sits under the key grid (middle column)
    }


# ---------------------------------------------------------------------------
# TopPlate (built flat in its own local frame, component placed tilted)
# ---------------------------------------------------------------------------
def d_circle(sk, cx, cy, d):
    sk.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(cx, cy, 0), d / 2.0)


def d_rect(sk, cx, cy, w, h):
    sk.sketchCurves.sketchLines.addCenterPointRectangle(
        adsk.core.Point3D.create(cx, cy, 0),
        adsk.core.Point3D.create(cx + w / 2.0, cy + h / 2.0, 0))


def d_extrude(comp, sk, operation, dist, all_through=False, name=None):
    """Local-frame extrusion in the +z (plate normal) direction.

    all_through: Fusion's "Through All" fails inside the tilted component (no body is
    found), so a fixed 10 mm distance is used instead (every body here is thinner than
    that). If the positive direction finds nothing, the negative one is tried.
    """
    op = {"new": adsk.fusion.FeatureOperations.NewBodyFeatureOperation,
          "join": adsk.fusion.FeatureOperations.JoinFeatureOperation,
          "cut": adsk.fusion.FeatureOperations.CutFeatureOperation}[operation]

    def attempt(negative):
        inp = comp.features.extrudeFeatures.createInput(profiles(sk), op)
        set_participants(comp, inp, operation)
        if all_through:
            direction = (adsk.fusion.ExtentDirections.NegativeExtentDirection if negative
                         else adsk.fusion.ExtentDirections.PositiveExtentDirection)
            inp.setOneSideExtent(
                adsk.fusion.DistanceExtentDefinition.create(vi("10 mm")), direction)
        else:
            inp.setDistanceExtent(False, vi(dist))
        return comp.features.extrudeFeatures.add(inp)

    try:
        feat = attempt(False)
    except RuntimeError:
        if not all_through:
            raise
        feat = attempt(True)
        WARNINGS.append("{}: cut went in the negative direction".format(name or sk.name))
    if name:
        feat.name = name
    return feat


def local_plane(comp, expr, name):
    inp = comp.constructionPlanes.createInput()
    inp.setByOffset(comp.xYConstructionPlane, vi(expr))
    pl = comp.constructionPlanes.add(inp)
    pl.name = name
    return pl


def build_display_seat(design, comp, cx, cy):
    """Boss, oversized PCB pocket, glass pocket, reliefs, window and pegs.

    Same design as TestPlate, centered on (cx, cy) in the plate-local frame (cm).
    """
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane
    seat = p("display_seat_t")
    if seat <= 0.01:
        raise RuntimeError("display_seat_t <= 0.1 mm: check display_recess / plate_thickness")
    for h, what in (("display_glass_pocket_h", "glass pocket"),
                    ("display_fpc_pocket_h", "FPC relief"),
                    ("display_pin_pocket_h", "pin relief")):
        skin = p("plate_thickness") + seat - p(h)
        if skin < 0.5 * MM:
            raise RuntimeError("Skin over the {} is {:.2f} mm (< 0.5): increase "
                               "display_recess".format(what, skin / MM))

    step("display planes")
    plane_boss = local_plane(comp, "-(display_seat_t + display_wall_h)", "Plane_BossBottom")
    plane_cut = local_plane(comp, "-(display_seat_t + display_wall_h + 0.5 mm)", "Plane_PocketStart")
    plane_seat = local_plane(comp, "-display_seat_t", "Plane_DisplaySeat")
    plane_peg = local_plane(
        comp, "-(display_seat_t + display_pcb_t + display_peg_extra)", "Plane_PegTip")

    step("display boss")
    sk = comp.sketches.add(plane_boss)
    sk.name = "Sketch_DisplayBoss"
    d_rect(sk, cx, cy + p("display_pocket_cy"), p("display_boss_w"), p("display_boss_l"))
    d_extrude(comp, sk, "join", "display_seat_t + display_wall_h + 0.5 mm", name="Extrude_DisplayBoss")

    step("display PCB pocket")
    sk = comp.sketches.add(plane_cut)
    sk.name = "Sketch_PcbPocket"
    d_rect(sk, cx, cy + p("display_pocket_cy"), p("display_pocket_w"), p("display_pocket_l"))
    d_extrude(comp, sk, "cut", "display_wall_h + 0.5 mm", name="Cut_PcbPocket")

    step("display glass pocket")
    sk = comp.sketches.add(plane_seat)
    sk.name = "Sketch_GlassPocket"
    d_circle(sk, cx, cy, p("display_glass_pocket_d"))
    d_extrude(comp, sk, "cut", "display_glass_pocket_h", name="Cut_GlassPocket")

    step("display FPC relief")
    sk = comp.sketches.add(plane_seat)
    sk.name = "Sketch_FpcRelief"
    d_rect(sk, cx, cy - p("display_fpc_pocket_l") / 2.0,
           p("display_fpc_pocket_w"), p("display_fpc_pocket_l"))
    d_extrude(comp, sk, "cut", "display_fpc_pocket_h", name="Cut_FpcRelief")

    step("display straight-sided relief")
    sk = comp.sketches.add(plane_seat)
    sk.name = "Sketch_StraightRelief"
    d_rect(sk, cx, cy - p("display_ear_l") / 2.0, p("display_ear_w"), p("display_ear_l"))
    d_extrude(comp, sk, "cut", "display_glass_pocket_h", name="Cut_StraightRelief")

    step("display pin relief")
    pin_y = p("display_tab_reach") - p("display_pin_edge")
    sk = comp.sketches.add(plane_seat)
    sk.name = "Sketch_PinRelief"
    d_rect(sk, cx, cy - pin_y, p("display_pin_pocket_w"), p("display_pin_pocket_l"))
    d_extrude(comp, sk, "cut", "display_pin_pocket_h", name="Cut_PinRelief")

    step("display window")
    sk = comp.sketches.add(plane_seat)
    sk.name = "Sketch_Window"
    d_circle(sk, cx, cy, p("display_window_d"))
    d_extrude(comp, sk, "cut", None, all_through=True, name="Cut_Window")

    step("display pegs")
    sk = comp.sketches.add(plane_peg)
    sk.name = "Sketch_Pegs"
    hy = cy - p("display_hole_y")
    d_circle(sk, cx + p("display_hole_x1"), hy, p("display_peg_d"))
    d_rect(sk, cx + p("display_hole_x2"), hy, p("display_peg2_w"), p("display_peg2_l"))
    d_extrude(comp, sk, "join",
              "display_seat_t + display_pcb_t + display_peg_extra + plate_thickness - 0.5 mm",
              name="Extrude_Pegs")


def build_top_plate(design, comp, L):
    """Plate outline, switch holes, encoder hole, screw holes and display seat."""
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane

    step("TopPlate outline")
    sk = comp.sketches.add(xy)
    sk.name = "Sketch_PlateOutline"
    d_rect(sk, 0, L["Dp"] / 2.0, L["W"], L["Dp"])
    d_extrude(comp, sk, "new", "plate_thickness", name="Extrude_Plate")

    step("TopPlate switch holes")
    sk = comp.sketches.add(xy)
    sk.name = "Sketch_SwitchHoles"
    for (u, v) in L["keys"]:
        d_rect(sk, u, v, p("switch_hole"), p("switch_hole"))
    d_extrude(comp, sk, "cut", None, all_through=True, name="Cut_SwitchHoles")

    step("TopPlate encoder hole")
    sk = comp.sketches.add(xy)
    sk.name = "Sketch_EncoderHole"
    d_circle(sk, L["u_c"], L["v_e"], p("encoder_hole_d"))
    d_extrude(comp, sk, "cut", None, all_through=True, name="Cut_EncoderHole")

    step("TopPlate screw holes")
    sk = comp.sketches.add(xy)
    sk.name = "Sketch_ScrewHoles"
    for (u, v) in L["screws"]:
        d_circle(sk, u, v, p("screw_clear_d"))
    d_extrude(comp, sk, "cut", None, all_through=True, name="Cut_ScrewHoles")

    build_display_seat(design, comp, L["u_c"], L["v_d"])

    step("TopPlate logo")
    d, pitch = p("logo_dot_d"), p("logo_pitch")
    # 3 x 3 dots like a tiny key grid; the dots forming a "U" are engraved deeper.
    u_cells = {(0, 0), (0, 1), (0, 2), (2, 0), (2, 1), (2, 2), (1, 2)}
    faint_cells = {(1, 0), (1, 1)}
    for cells, depth, label in ((u_cells, "logo_deep", "U"), (faint_cells, "logo_shallow", "Faint")):
        plane = local_plane(comp, "plate_thickness - " + depth, "Plane_Logo" + label)
        sk = comp.sketches.add(plane)
        sk.name = "Sketch_Logo" + label
        for (c, r) in sorted(cells):
            d_circle(sk, L["logo_u"] + (c - 1) * pitch, L["logo_v"] + (1 - r) * pitch, d)
        d_extrude(comp, sk, "cut", depth + " + 1 mm", name="Cut_Logo" + label)

    body = comp.bRepBodies.item(0)
    body.name = "TopPlate"
    step("TopPlate rounded corners")
    round_outer_corners(comp, body, L["W"] / 2, (0.0, L["Dp"]), 0.5 * MM,
                        p("corner_r"), "Fillet_PlateCorners")


# ---------------------------------------------------------------------------
# Base
# ---------------------------------------------------------------------------
def build_base(design, comp, L):
    """Tray with a wedge-shaped top, screw bosses, Pico posts, openings and pockets."""
    p = lambda n: prm(design, n)
    theta = p("tilt_angle")
    t, s, c = math.tan(theta), math.sin(theta), math.cos(theta)
    W, Db = L["W"], L["D_b"]
    wall, floor_t, z0 = p("case_wall"), p("floor_t"), p("front_h")
    ztop = lambda y: z0 + y * t
    xy, yz, xz = comp.xYConstructionPlane, comp.yZConstructionPlane, comp.xZConstructionPlane
    n_up = vec(0, -s, c)  # normal of the seat plane (pointing up)

    step("Base outer body")
    sk = new_sketch(comp, yz, "Sketch_BaseSide")
    m_poly(sk, [(0, 0, 0), (0, Db, 0), (0, Db, ztop(Db)), (0, 0, z0)])
    extrude(comp, sk, "new", W, symmetric=True, name="Extrude_BaseBody")

    step("Base cavity")
    sk = new_sketch(comp, yz, "Sketch_BaseCavity")
    m_poly(sk, [(0, wall, floor_t), (0, Db - wall, floor_t),
                (0, Db - wall, ztop(Db) + 0.5), (0, wall, ztop(wall) + 0.5)])
    extrude(comp, sk, "cut", W - 2 * wall, symmetric=True, name="Cut_BaseCavity")

    step("Base screw bosses")
    plane_floor = plane_through(comp, xy, p3(0, 0, floor_t - 0.3 * MM), "Plane_BossStart")
    sk = new_sketch(comp, plane_floor, "Sketch_ScrewBosses")
    boss_pts = []
    for (u, v) in L["screws"]:
        # the screw is perpendicular to the plate: at mid depth it is shifted by depth*sin
        y = v * c + 6 * MM * s
        boss_pts.append((u, y))
        m_circle(sk, (u, y, floor_t - 0.3 * MM), p("screw_boss_d"))
    extrude(comp, sk, "join", ztop(Db) + 2.0, wanted=UP, name="Extrude_ScrewBosses")

    step("Base seat trim")
    seat = tilted_plane(comp, theta, p3(0, 0, z0), "Plane_PlateSeat")
    sk = new_sketch(comp, seat, "Sketch_SeatTrim")
    big = 2.0 * W
    k = z0
    m_rect(sk, (-big, -2.0, k - 2.0 * t), (big, Db + 2.0, k + (Db + 2.0) * t))
    extrude(comp, sk, "cut", 30.0, wanted=n_up, name="Cut_AbovePlateSeat")

    step("Base pilot holes")
    sk = new_sketch(comp, seat, "Sketch_PilotHoles")
    for (u, v) in L["screws"]:
        m_circle(sk, (u, v * c, z0 + v * s), p("screw_pilot_d"))
    extrude(comp, sk, "cut", "screw_depth", wanted=vec(-n_up.x, -n_up.y, -n_up.z), name="Cut_PilotHoles")

    step("Base Pico posts")
    pu = L["pico_u"]
    y_end = Db - wall - p("pico_gap")
    post_pts = []
    for dy in (2 * MM, 2 * MM + p("pico_hole_dy")):
        for dx in (-p("pico_hole_dx") / 2, p("pico_hole_dx") / 2):
            post_pts.append((pu + dx, y_end - dy))
    sk = new_sketch(comp, plane_floor, "Sketch_PicoPosts")
    for (x, y) in post_pts:
        m_circle(sk, (x, y, floor_t - 0.3 * MM), p("pico_post_d"))
    extrude(comp, sk, "join", p("pico_post_h") + 0.3 * MM, wanted=UP, name="Extrude_PicoPosts")
    # M2 self-tapping screws go through the Pico holes straight into the posts.
    plane_post = plane_through(comp, xy, p3(0, 0, floor_t + p("pico_post_h")), "Plane_PostTop")
    sk = new_sketch(comp, plane_post, "Sketch_PicoScrewHoles")
    for (x, y) in post_pts:
        m_circle(sk, (x, y, floor_t + p("pico_post_h")), p("pico_screw_pilot_d"))
    extrude(comp, sk, "cut", "pico_screw_depth", wanted=DOWN, name="Cut_PicoScrewHoles")

    # Clearance check: Pico front end (lowest part of the slope above it) vs the switch pins.
    y_front = y_end - p("pico_l")
    pico_top = floor_t + p("pico_post_h") + p("pico_pcb_t") + p("pico_top_h")
    pins_low = ztop(y_front) - p("switch_under")
    if pico_top > pins_low - 1.0 * MM:
        WARNINGS.append("Pico/switch clearance only {:.1f} mm at the front end of the Pico "
                        "(raise front_h)".format((pins_low - pico_top) / MM))

    step("Base USB opening")
    plane_back = plane_through(comp, xz, p3(0, Db - wall - 0.5 * MM, 0), "Plane_BackInner")
    sk = new_sketch(comp, plane_back, "Sketch_UsbOpening")
    z_c = p("usb_axis_z")
    m_rect(sk, (pu - p("usb_open_w") / 2, Db - wall - 0.5 * MM, z_c - p("usb_open_h") / 2),
           (pu + p("usb_open_w") / 2, Db - wall - 0.5 * MM, z_c + p("usb_open_h") / 2))
    extrude(comp, sk, "cut", wall + 1.0 * MM, wanted=FWD, name="Cut_UsbOpening")

    step("Base feet and stand magnets")
    # Feet: clear of the stand magnets in the corners.
    fx = W / 2 - 15 * MM
    sk = new_sketch(comp, xy, "Sketch_FeetRecesses")
    for x in (-fx, fx):
        for y in (18 * MM, Db - 18 * MM):
            m_circle(sk, (x, y, 0), p("feet_d"))
    extrude(comp, sk, "cut", p("feet_depth"), wanted=UP, name="Cut_FeetRecesses")

    sk = new_sketch(comp, xy, "Sketch_StandMagnets")
    for (x, y) in L["stand_magnets_base"]:
        m_circle(sk, (x, y, 0), p("magnet_pocket_d"))
    extrude(comp, sk, "cut", p("magnet_pocket_depth"), wanted=UP, name="Cut_StandMagnets")

    step("Base lid magnets")
    for sign, side in ((1, "R"), (-1, "L")):
        plane_x = plane_through(comp, yz, p3(sign * W / 2, 0, 0), "Plane_BaseSide" + side)
        sk = new_sketch(comp, plane_x, "Sketch_LidMagnets" + side)
        for (y, z) in L["wall_magnets"]:
            m_circle(sk, (sign * W / 2, y, z), p("magnet_pocket_d"))
        extrude(comp, sk, "cut", p("magnet_pocket_depth"), wanted=vec(-sign, 0, 0),
                name="Cut_LidMagnets" + side)

    body = comp.bRepBodies.item(0)
    body.name = "Base"
    step("Base rounded edges")
    round_outer_corners(comp, body, W / 2, (0.0, Db), 2.0, p("corner_r"), "Fillet_BaseCorners")
    # The bottom edge is rounded all the way around (front, sides, back and the corner arcs),
    # so that it follows the rounded outline of the top plate.
    fillet_edges(comp, bottom_outer_edges(body), p("base_edge_r"), "Fillet_BaseBottom", chain=True)


# ---------------------------------------------------------------------------
# Lid
# ---------------------------------------------------------------------------
def build_lid(design, comp, L):
    """Shell with a sloped top (stand), magnets and the cable bay."""
    p = lambda n: prm(design, n)
    theta, stand = p("tilt_angle"), p("stand_tilt")
    t, s, c = math.tan(theta), math.sin(theta), math.cos(theta)
    t7, s7 = math.tan(stand), math.sin(stand)
    W, Db = L["W"], L["D_b"]
    clr, lw = p("lid_clearance"), p("lid_wall")
    yz, xz, xy = comp.yZConstructionPlane, comp.xZConstructionPlane, comp.xYConstructionPlane
    y_f, y_b = -(clr + lw), Db + clr + lw
    y_fi, y_bi = -clr, Db + clr
    W_l = W + 2 * (clr + lw)
    k_c = L["k_ceiling"]
    k_o = L["k_outer"]
    zc = lambda y: k_c + y * t
    zo = lambda y: k_o + y * t7

    step("Lid outer body")
    sk = new_sketch(comp, yz, "Sketch_LidSide")
    m_poly(sk, [(0, y_f, 0), (0, y_b, 0), (0, y_b, zo(y_b)), (0, y_f, zo(y_f))])
    extrude(comp, sk, "new", W_l, symmetric=True, name="Extrude_LidBody")

    step("Lid cavity")
    sk = new_sketch(comp, yz, "Sketch_LidCavity")
    m_poly(sk, [(0, y_fi, -0.1), (0, y_bi, -0.1), (0, y_bi, zc(y_bi)), (0, y_fi, zc(y_fi))])
    extrude(comp, sk, "cut", W + 2 * clr, symmetric=True, name="Cut_LidCavity")

    step("Lid magnets (walls)")
    for sign, side in ((1, "R"), (-1, "L")):
        x_in = sign * (W / 2 + clr)
        plane_x = plane_through(comp, yz, p3(x_in, 0, 0), "Plane_LidInner" + side)
        sk = new_sketch(comp, plane_x, "Sketch_WallMagnets" + side)
        for (y, z) in L["wall_magnets"]:
            m_circle(sk, (x_in, y, z), p("magnet_pocket_d"))
        extrude(comp, sk, "cut", p("magnet_pocket_depth"), wanted=vec(sign, 0, 0),
                name="Cut_WallMagnets" + side)

    step("Lid cable bay")
    k_bay = k_c + p("bay_floor") / c
    bay_plane = tilted_plane(comp, theta, p3(0, 0, k_bay), "Plane_CableBay")
    y0 = p("bay_y0")
    y1 = y_b + 0.5 * MM
    sk = new_sketch(comp, bay_plane, "Sketch_CableBay")
    hw = p("bay_w") / 2
    m_rect(sk, (-hw, y0, k_bay + y0 * t), (hw, y1, k_bay + y1 * t))
    extrude(comp, sk, "cut", p("bay_h"), wanted=vec(0, -s, c), name="Cut_CableBay")

    step("Lid door magnets")
    z_mid = L["door_z_mid"]
    plane_door = plane_through(comp, xz, p3(0, y_b, 0), "Plane_LidBack")
    sk = new_sketch(comp, plane_door, "Sketch_DoorMagnets")
    for x in (-p("door_magnet_x"), p("door_magnet_x")):
        m_circle(sk, (x, y_b, z_mid), p("magnet_pocket_d"))
    extrude(comp, sk, "cut", p("magnet_pocket_depth"), wanted=BACK_, name="Cut_DoorMagnets")

    step("Lid stand magnets")
    p_top = p3(0, y_f, zo(y_f))
    top_plane = tilted_plane(comp, stand, p_top, "Plane_LidTop")
    sk = new_sketch(comp, top_plane, "Sketch_StandMagnets")
    for (x, y, z) in L["stand_magnets_lid"]:
        m_circle(sk, (x, y, z), p("magnet_pocket_d"))
    extrude(comp, sk, "cut", p("magnet_pocket_depth"), wanted=vec(0, s7, -math.cos(stand)),
            name="Cut_StandMagnets")

    body = comp.bRepBodies.item(0)
    body.name = "Lid"
    step("Lid rounded edges")
    r_lid = p("corner_r") + clr + lw
    round_outer_corners(comp, body, W_l / 2, (y_f, y_b), 2.0, r_lid, "Fillet_LidCorners")
    tol = 1e-3
    top_front = find_edges(
        body, lambda e, a, b: (is_line(e) and abs(a.y - y_f) < tol and abs(b.y - y_f) < tol
                               and abs(a.z - zo(y_f)) < tol and abs(b.z - zo(y_f)) < tol
                               and abs(a.x - b.x) > W_l / 2))
    fillet_edges(comp, top_front, p("lid_top_r"), "Fillet_LidTop", chain=True)


# ---------------------------------------------------------------------------
# CableDoor
# ---------------------------------------------------------------------------
def build_door(design, comp, L):
    """Plate that closes the cable bay at the back of the lid."""
    p = lambda n: prm(design, n)
    Db = L["D_b"]
    y_b = Db + p("lid_clearance") + p("lid_wall")
    z_mid = L["door_z_mid"]
    xz = comp.xZConstructionPlane

    step("CableDoor body")
    plane = plane_through(comp, xz, p3(0, y_b, 0), "Plane_DoorFace")
    sk = new_sketch(comp, plane, "Sketch_Door")
    hw, hh = p("door_w") / 2, p("door_h") / 2
    m_rect(sk, (-hw, y_b, z_mid - hh), (hw, y_b, z_mid + hh))
    extrude(comp, sk, "new", "door_t", wanted=FWD, name="Extrude_Door")

    step("CableDoor magnets")
    sk = new_sketch(comp, plane, "Sketch_DoorMagnets")
    for x in (-p("door_magnet_x"), p("door_magnet_x")):
        m_circle(sk, (x, y_b, z_mid), p("magnet_pocket_d"))
    extrude(comp, sk, "cut", p("magnet_pocket_depth"), wanted=FWD, name="Cut_DoorMagnets")
    body = comp.bRepBodies.item(0)
    body.name = "CableDoor"
    step("CableDoor rounded corners")
    tol = 1e-3
    along_y = find_edges(
        body, lambda e, a, b: (is_line(e) and abs(a.x - b.x) < tol and abs(a.z - b.z) < tol
                               and abs(abs(a.y - b.y) - p("door_t")) < tol
                               and abs(abs(a.x) - p("door_w") / 2) < tol))
    fillet_edges(comp, along_y, p("door_r"), "Fillet_DoorCorners", chain=False)


# ---------------------------------------------------------------------------
# Derived positions shared by several parts
# ---------------------------------------------------------------------------
def add_derived(design, L):
    """Heights, magnet positions and the door position (cm), added to the layout dict."""
    p = lambda n: prm(design, n)
    theta, stand = p("tilt_angle"), p("stand_tilt")
    t, c = math.tan(theta), math.cos(theta)
    t7, s7, c7 = math.tan(stand), math.sin(stand), math.cos(stand)
    W, Db = L["W"], L["D_b"]
    z0 = p("front_h")
    clr, lw = p("lid_clearance"), p("lid_wall")

    # plane z = k + y*tan(angle): plate top, lid ceiling, lid outer top
    k_top = z0 + p("plate_thickness") / c
    lid_clear_h = max(p("key_h"), p("knob_top")) + p("lid_headroom")
    k_c = k_top + lid_clear_h / c
    slab = (p("bay_floor") + p("bay_h") + p("bay_roof")) / c + 0.8 * MM
    y_bi = Db + clr
    k_o = k_c + slab - y_bi * (t7 - t)
    L["k_ceiling"], L["k_outer"] = k_c, k_o

    # radial magnets between the base and lid walls (two per side, near the ends)
    wall_mag = []
    for y in (18 * MM, Db - 18 * MM):
        wall_mag.append((y, z0 + y * t - 7.5 * MM))
    L["wall_magnets"] = wall_mag

    # stand magnets: base bottom (flat) and lid top (sloped), same plan on the base
    mx, my = W / 2 - 8 * MM, 8 * MM
    base_pts = [(-mx, my), (mx, my), (-mx, Db - my), (mx, Db - my)]
    L["stand_magnets_base"] = base_pts
    y_f, y_b = -(clr + lw), Db + clr + lw
    slope_len = (y_b - y_f) / c7
    t0 = (slope_len - Db) / 2.0
    lid_pts = []
    for (x, yl) in base_pts:
        along = t0 + yl
        lid_pts.append((x, y_f + along * c7, k_o + y_f * t7 + along * s7))
    L["stand_magnets_lid"] = lid_pts

    # door: centered on the bay at the lid back face
    k_bay = k_c + p("bay_floor") / c
    L["door_z_mid"] = k_bay + y_b * t + (p("bay_h") / 2) / c


def add_summary_params(design, L):
    add_computed(design, "case_width", L["W"], "Outer width of the base (computed)")
    add_computed(design, "plate_depth", L["Dp"], "Plate depth along the slope (computed)")
    add_computed(design, "base_depth", L["D_b"], "Base depth on the table (computed)")


# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------
def new_component(design, name, transform=None):
    occ = design.rootComponent.occurrences.addNewComponent(
        transform or adsk.core.Matrix3D.create())
    occ.component.name = name
    OCCURRENCES[name] = occ
    return occ.component


def plate_transform(design):
    """Rotation of the plate about X by tilt_angle, then translation to the front edge."""
    theta, z0 = prm(design, "tilt_angle"), prm(design, "front_h")
    m = adsk.core.Matrix3D.create()
    m.setToRotation(theta, vec(1, 0, 0), p3(0, 0, 0))
    probe = p3(0, 1, 0)
    probe.transformBy(m)
    if probe.z < 0:  # rotation sign convention: make the plate rise towards the back
        m.setToRotation(-theta, vec(1, 0, 0), p3(0, 0, 0))
    m.translation = vec(0, 0, z0)
    return m


def report_bodies(design):
    """One line per body: volume and bounding box in mm, in world coordinates.

    Useful to see at once whether a body is empty, tiny, huge or in the wrong place.
    """
    lines = []
    occs = design.rootComponent.occurrences
    for i in range(occs.count):
        occ = occs.item(i)
        bodies = occ.bRepBodies
        if bodies.count == 0:
            lines.append("{}: NO BODIES".format(occ.component.name))
            continue
        for j in range(bodies.count):
            b = bodies.item(j)
            bb = b.boundingBox
            lines.append(
                "{}: {:.1f} cm3, x[{:.0f}..{:.0f}] y[{:.0f}..{:.0f}] z[{:.0f}..{:.0f}] mm".format(
                    occ.component.name, b.volume,
                    bb.minPoint.x / MM, bb.maxPoint.x / MM,
                    bb.minPoint.y / MM, bb.maxPoint.y / MM,
                    bb.minPoint.z / MM, bb.maxPoint.z / MM))
    return lines


def run(context):
    ui = None
    try:
        app = adsk.core.Application.get()
        ui = app.userInterface

        step("new document")
        app.documents.add(adsk.core.DocumentTypes.FusionDesignDocumentType)
        design = adsk.fusion.Design.cast(app.activeProduct)
        if design is None:
            raise RuntimeError("No active Fusion design")
        try:
            design.designType = adsk.fusion.DesignTypes.ParametricDesignType
        except Exception:
            pass

        add_params(design)
        L = compute_layout(design)
        add_derived(design, L)
        add_summary_params(design, L)

        step("TopPlate component")
        top = new_component(design, "TopPlate", plate_transform(design))
        build_top_plate(design, top, L)

        step("Base component")
        base = new_component(design, "Base")
        build_base(design, base, L)

        step("Lid component")
        lid = new_component(design, "Lid")
        build_lid(design, lid, L)

        step("CableDoor component")
        door = new_component(design, "CableDoor")
        build_door(design, door, L)

        step("finish")
        if HIDE_LID_AT_END:
            for name in ("Lid", "CableDoor"):
                try:
                    OCCURRENCES[name].isLightBulbOn = False
                except Exception:
                    WARNINGS.append("could not hide " + name)
        try:
            design.activateRootComponent()
        except Exception:
            pass
        try:
            adsk.doEvents()
            app.activeViewport.fit()
        except Exception:
            pass
        p = lambda n: prm(design, n)
        y_b = L["D_b"] + p("lid_clearance") + p("lid_wall")
        lid_back_h = L["k_outer"] + y_b * math.tan(p("stand_tilt"))
        msg = ("Macropad created: TopPlate, Base, Lid, CableDoor.\n"
               "Lid and CableDoor are hidden (light bulb in the browser) so that you see "
               "the pad inside.\n"
               "Base: {:.1f} x {:.1f} mm, front {:.1f} mm.\n"
               "Lid height: front {:.1f} mm, back {:.1f} mm.".format(
                   L["W"] / MM, L["D_b"] / MM, p("front_h") / MM,
                   (L["k_outer"] - (p("lid_wall") + p("lid_clearance")) * math.tan(p("stand_tilt"))) / MM,
                   lid_back_h / MM))
        try:
            msg += "\n\nBodies:\n" + "\n".join(report_bodies(design))
        except Exception:
            msg += "\n\n(body report failed: {})".format(traceback.format_exc(limit=1))
        if WARNINGS:
            msg += "\n\nWarnings:\n- " + "\n- ".join(WARNINGS)
        ui.messageBox(msg)

    except Exception:
        if ui:
            ui.messageBox("Macropad failed at step: {}\n\n{}".format(
                _step[0], traceback.format_exc()))
