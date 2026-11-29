# -*- coding: utf-8 -*-
"""
Plug - Fusion 360 script (Macropad): a two-colour cap for the display window.

A white cap with a black inlaid design, pressed in FROM OUTSIDE (from the top of the plate)
and standing slightly proud of the surface. Made for a multi-colour printer: the script
creates one WHITE body and several BLACK bodies that fill recesses in it exactly.

        black inlay (flush with the top)
          ┌─────────────────────────┐   <- cap, stands `plug_raise` above the plate
 ─────────┘                         └─────────  top face of the plate
           │  stem (in the window) │
           └───────────┬───────────┘             <- the stem passes through the thin frame

Design
  * Round cap, soft rounded top edge, a thin black ring near the rim and in the middle a
    3x3 grid of rounded keys (the macropad itself) whose centre key is a round dot (the knob),
    with the name under it. The text is LOGO_TEXT.
  * A small notch under the rim lets you lift the cap with a fingernail or a pick.

How it holds
  * The stem fills the window; 6 tiny crush ribs on the stem touch the window wall
    (`plug_rib_over` of interference) and hold it by friction. The window wall is only about
    0.6 mm thick, so the friction is modest: for a permanent fit put a ring of thin
    double-sided tape (or a drop of glue) under the rim. Nothing snaps: a snap hook needs a
    long flexible finger, and there is no room for one in this window.

Printing (multi-colour)
  * Save as mesh (3MF, all bodies selected): the white body and the black bodies stay
    separate objects; assign the white and the black filament to them in the slicer.
  * Print with the LOGO FACE DOWN on the plate (in the slicer: "place on face" on the face
    with the design): smooth, crisp top, no supports, the stem points up.

Conventions
  * User parameters are in mm. Fusion's API works in cm internally, so values read back
    from a parameter (.value) are in cm.
  * z = 0 is the top face of the case plate: the cap goes from 0 up to `plug_raise`, the
    stem from 0 down to -`plug_stem_h`.
  * Edit PARAMS (or Modify > Change Parameters) and run again: every run creates a NEW
    document. Defaults come from case/Macropad/Macropad.py (display_* parameters); if you
    changed the case by hand in Fusion, measure the window and the frame and update
    plug_window_d and plug_frame_t.
"""

import math
import traceback

import adsk.core
import adsk.fusion

LOGO_TEXT = "ULTRAPAD"   # engraved under the key grid; "" for no text

# (name, expression, comment)
PARAMS = [
    # --- measured on the case (same values as Macropad.py)
    ("plug_window_d", "33.4 mm", "Visible window diameter in the plate (display_window_d)"),
    ("plug_frame_t", "0.6 mm", "Plate skin around the window (the stem goes through it)"),

    # --- shape
    ("plug_rim", "1.8 mm", "Cap overhang beyond the window on each side"),
    ("plug_cap_d", "plug_window_d + 2 * plug_rim", "Cap diameter"),
    ("plug_raise", "1.2 mm", "How much the cap stands above the plate"),
    ("plug_fillet", "0.6 mm", "Rounding of the top edge"),

    # --- fit (stem in the window)
    ("plug_tol", "0.15 mm", "Clearance per side (0.1 snug, 0.2 loose; depends on the printer)"),
    ("plug_stem_d", "plug_window_d - 2 * plug_tol", "Stem diameter"),
    ("plug_stem_h", "plug_frame_t + 0.5 mm", "Stem length below the plate top face"),
    ("plug_rib_d", "1.0 mm", "Crush rib diameter"),
    ("plug_rib_over", "0.12 mm", "Rib interference with the window wall"),

    # --- fingernail notch under the rim
    ("plug_notch_d", "3 mm", "Notch diameter (centered on the rim edge)"),
    ("plug_notch_h", "0.5 mm", "Notch height under the rim"),

    # --- black inlay
    ("plug_inlay", "0.6 mm", "Inlay depth (the white keeps plug_raise - plug_inlay)"),
    ("plug_ring_gap", "1.0 mm", "Rim edge -> accent ring"),
    ("plug_ring_w", "0.8 mm", "Accent ring width"),
    ("plug_key", "2.6 mm", "Key size of the 3x3 grid"),
    ("plug_key_gap", "0.9 mm", "Gap between keys"),
    ("plug_key_r", "0.5 mm", "Key corner radius"),
    ("plug_grid_y", "3.4 mm", "Grid center above the cap center"),
    ("plug_text_h", "3 mm", "Text height"),
    ("plug_text_y", "-6 mm", "Text center (negative = below the center)"),
]

MM = 0.1  # 1 mm in Fusion internal units (cm)
_step = ["init"]
WARNINGS = []


def step(name):
    """Remember which step is running, to give a useful error message."""
    _step[0] = name


def vi(expr):
    """ValueInput from an expression string (may reference user parameters)."""
    return adsk.core.ValueInput.createByString(expr)


def pt(x, y, z=0.0):
    """Point3D in cm."""
    return adsk.core.Point3D.create(x, y, z)


def prm(design, name):
    """Value of a user parameter in cm."""
    p = design.userParameters.itemByName(name)
    if p is None:
        raise RuntimeError("Missing user parameter: " + name)
    return p.value


def add_params(design):
    """Create (or update) all user parameters."""
    step("user parameters")
    ups = design.userParameters
    for name, expr, comment in PARAMS:
        existing = ups.itemByName(name)
        if existing is not None:
            existing.expression = expr
            existing.comment = comment
        else:
            ups.add(name, vi(expr), "mm", comment)


def offset_plane(comp, base_plane, expr, name):
    """Construction plane parallel to base_plane, offset by an expression."""
    inp = comp.constructionPlanes.createInput()
    inp.setByOffset(base_plane, vi(expr))
    plane = comp.constructionPlanes.add(inp)
    plane.name = name
    return plane


def new_sketch(comp, plane, name):
    """Sketch on a plane, with a readable name."""
    sk = comp.sketches.add(plane)
    sk.name = name
    return sk


def add_circle(sk, cx, cy, d_param, design):
    """Circle whose diameter dimension is linked to a user parameter."""
    d_cm = prm(design, d_param)
    circle = sk.sketchCurves.sketchCircles.addByCenterRadius(pt(cx, cy), d_cm / 2.0)
    try:
        dim = sk.sketchDimensions.addDiameterDimension(
            circle, pt(cx + d_cm * 0.9, cy + d_cm * 0.9))
        dim.parameter.expression = d_param
    except Exception:
        WARNINGS.append("{}: diameter not linked to {}".format(sk.name, d_param))
    return circle


def add_polygon(sk, corners):
    """Closed polygon from a list of (x, y) points in cm (chained lines)."""
    lines = sk.sketchCurves.sketchLines
    prev = lines.addByTwoPoints(pt(*corners[0]), pt(*corners[1]))
    first = prev
    for c in corners[2:]:
        prev = lines.addByTwoPoints(prev.endSketchPoint, pt(*c))
    lines.addByTwoPoints(prev.endSketchPoint, first.startSketchPoint)


def rounded_square(cx, cy, size, radius, steps=5):
    """Corners (cm) of a square with rounded corners, as a polyline."""
    h = size / 2.0
    pts = []
    # corner centers, counter-clockwise from the top-right, with the start angle of each arc
    for (sx, sy, a0) in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        ccx, ccy = cx + sx * (h - radius), cy + sy * (h - radius)
        for i in range(steps + 1):
            a = math.radians(a0 + 90.0 * i / steps)
            pts.append((ccx + radius * math.cos(a), ccy + radius * math.sin(a)))
    return pts


def all_profiles(sk):
    """Every closed profile of a sketch, as an ObjectCollection."""
    col = adsk.core.ObjectCollection.create()
    for i in range(sk.profiles.count):
        col.add(sk.profiles.item(i))
    if col.count == 0:
        raise RuntimeError("Sketch '{}' has no closed profile".format(sk.name))
    return col


def extrude(comp, profiles, op, dist_expr, name):
    """Extrude profiles upwards (+Z) by an expression. op: 'new', 'join' or 'cut'."""
    ops = {"new": adsk.fusion.FeatureOperations.NewBodyFeatureOperation,
           "join": adsk.fusion.FeatureOperations.JoinFeatureOperation,
           "cut": adsk.fusion.FeatureOperations.CutFeatureOperation}
    inp = comp.features.extrudeFeatures.createInput(profiles, ops[op])
    inp.setDistanceExtent(False, vi(dist_expr))
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


def build_white(design, comp):
    """Cap, stem with crush ribs, fingernail notch and the rounded top edge."""
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane

    step("cap")
    sk = new_sketch(comp, xy, "Sketch_Cap")
    add_circle(sk, 0.0, 0.0, "plug_cap_d", design)
    extrude(comp, sk.profiles.item(0), "new", "plug_raise", "Extrude_Cap")
    white = comp.bRepBodies.item(0)
    white.name = "Plug_White"

    step("stem and ribs")
    plane = offset_plane(comp, xy, "-plug_stem_h", "Plane_StemBottom")
    sk = new_sketch(comp, plane, "Sketch_Stem")
    add_circle(sk, 0.0, 0.0, "plug_stem_d", design)
    rib_r = p("plug_rib_d") / 2.0
    center_r = p("plug_window_d") / 2.0 + p("plug_rib_over") - rib_r
    for i in range(6):
        a = math.radians(60.0 * i + 30.0)
        add_circle(sk, center_r * math.cos(a), center_r * math.sin(a), "plug_rib_d", design)
    # stem + ribs overlap: every sub-profile is extruded, the union is one solid
    extrude(comp, all_profiles(sk), "join", "plug_stem_h", "Extrude_Stem")

    step("fingernail notch")
    sk = new_sketch(comp, xy, "Sketch_Notch")
    add_circle(sk, 0.0, -p("plug_cap_d") / 2.0, "plug_notch_d", design)
    # only the circle is in this sketch; the cut removes just the part inside the cap
    notch = sk.profiles.item(0)
    extrude(comp, notch, "cut", "plug_notch_h", "Cut_Notch")

    step("top edge fillet")
    try:
        cap_r = p("plug_cap_d") / 2.0
        top_z = p("plug_raise")
        edges = adsk.core.ObjectCollection.create()
        for e in white.edges:
            c = adsk.core.Circle3D.cast(e.geometry)
            if c is not None and abs(c.radius - cap_r) < 1e-4 and abs(c.center.z - top_z) < 1e-4:
                edges.add(e)
        if edges.count == 0:
            raise RuntimeError("top edge not found")
        fin = comp.features.filletFeatures.createInput()
        fin.addConstantRadiusEdgeSet(edges, vi("plug_fillet"), True)
        comp.features.filletFeatures.add(fin).name = "Fillet_TopEdge"
    except Exception:
        WARNINGS.append("top edge not rounded ({})".format(
            traceback.format_exc().strip().splitlines()[-1]))
    return white


def inlay_bodies(comp, sk, profiles, name):
    """Black bodies: the given profiles extruded from the recess floor up to the top face."""
    inp = comp.features.extrudeFeatures.createInput(
        profiles, adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
    inp.setDistanceExtent(False, vi("plug_inlay"))
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return [feat.bodies.item(i) for i in range(feat.bodies.count)]


def build_inlay(design, comp, white):
    """Black bodies (ring, key grid, text) and the matching recesses in the white body."""
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane
    plane = offset_plane(comp, xy, "plug_raise - plug_inlay", "Plane_InlayFloor")
    black = []

    step("inlay: accent ring")
    try:
        sk = new_sketch(comp, plane, "Sketch_InlayRing")
        r_out = p("plug_cap_d") / 2.0 - p("plug_ring_gap")
        r_in = r_out - p("plug_ring_w")
        sk.sketchCurves.sketchCircles.addByCenterRadius(pt(0, 0), r_out)
        sk.sketchCurves.sketchCircles.addByCenterRadius(pt(0, 0), r_in)
        ring = None
        for i in range(sk.profiles.count):  # the annulus is the profile with two loops
            if sk.profiles.item(i).profileLoops.count == 2:
                ring = sk.profiles.item(i)
        if ring is None:
            raise RuntimeError("annulus profile not found")
        black += inlay_bodies(comp, sk, ring, "Extrude_InlayRing")
    except Exception:
        WARNINGS.append("accent ring skipped ({})".format(
            traceback.format_exc().strip().splitlines()[-1]))

    step("inlay: key grid")
    try:
        sk = new_sketch(comp, plane, "Sketch_InlayGrid")
        key, gap = p("plug_key"), p("plug_key_gap")
        pitch = key + gap
        gy = p("plug_grid_y")
        for row in (-1, 0, 1):
            for col in (-1, 0, 1):
                cx, cy = col * pitch, gy + row * pitch
                if row == 0 and col == 0:  # the knob: a round dot
                    sk.sketchCurves.sketchCircles.addByCenterRadius(pt(cx, cy), key / 2.0)
                else:
                    add_polygon(sk, rounded_square(cx, cy, key, p("plug_key_r")))
        black += inlay_bodies(comp, sk, all_profiles(sk), "Extrude_InlayGrid")
    except Exception:
        WARNINGS.append("key grid skipped ({})".format(
            traceback.format_exc().strip().splitlines()[-1]))

    if LOGO_TEXT:
        step("inlay: text")
        try:
            sk = new_sketch(comp, plane, "Sketch_InlayText")
            h = p("plug_text_h")
            w = p("plug_cap_d") * 0.6
            ty = p("plug_text_y")
            tin = sk.sketchTexts.createInput2(LOGO_TEXT, h)
            tin.setAsMultiLine(
                pt(-w / 2.0, ty + h / 2.0), pt(w / 2.0, ty - h / 2.0),
                adsk.core.HorizontalAlignments.CenterHorizontalAlignment,
                adsk.core.VerticalAlignments.MiddleVerticalAlignment, 0)
            txt = sk.sketchTexts.add(tin)
            try:
                # a SketchText can be extruded directly: it keeps the counters of A, O, P...
                black += inlay_bodies(comp, sk, txt, "Extrude_InlayText")
            except Exception:
                black += inlay_bodies(comp, sk, all_profiles(sk), "Extrude_InlayText")
        except Exception:
            WARNINGS.append("text skipped ({}). Add it in Fusion if you want it.".format(
                traceback.format_exc().strip().splitlines()[-1]))

    step("inlay: recesses in the white body")
    if not black:
        WARNINGS.append("no black bodies were created: the cap is plain white")
        return []
    tools = adsk.core.ObjectCollection.create()
    for b in black:
        tools.add(b)
    cin = comp.features.combineFeatures.createInput(white, tools)
    cin.operation = adsk.fusion.FeatureOperations.CutFeatureOperation
    cin.isKeepToolBodies = True
    comp.features.combineFeatures.add(cin).name = "Combine_InlayRecesses"
    for i, b in enumerate(black):
        b.name = "Plug_Black_{}".format(i + 1)
    return black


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

        step("component")
        occ = design.rootComponent.occurrences.addNewComponent(adsk.core.Matrix3D.create())
        comp = occ.component
        comp.name = "DisplayPlug"

        white = build_white(design, comp)
        black = build_inlay(design, comp, white)

        step("finish")
        try:
            app.activeViewport.fit()
        except Exception:
            pass
        msg = ("DisplayPlug created: 1 white body + {} black bodies.\n"
               "Cap {:.1f} mm, stands {:.1f} mm above the plate; stem {:.1f} mm.\n\n"
               "Export: select all bodies > Save as mesh > 3MF, then give the white and the\n"
               "black filament to them in the slicer. Print with the logo face down.\n"
               "For a firm hold put a ring of thin double-sided tape under the rim.".format(
                   len(black), prm(design, "plug_cap_d") * 10, prm(design, "plug_raise") * 10,
                   prm(design, "plug_stem_d") * 10))
        if WARNINGS:
            msg += "\n\nWarnings:\n- " + "\n- ".join(WARNINGS)
        ui.messageBox(msg)

    except Exception:
        if ui:
            ui.messageBox("Plug failed at step: {}\n\n{}".format(
                _step[0], traceback.format_exc()))
