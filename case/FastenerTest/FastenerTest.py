# -*- coding: utf-8 -*-
"""
FastenerTest - Fusion 360 script (Macropad, phase 6a).

Tiny plate (about 44 x 33 x 5 mm) to find the right hole sizes for the case:

  row 1 (back):   M3 screw pilot holes, 4 sizes (screw cuts its own thread in the plastic)
  row 2 (middle): 2 hexagonal M3 nut traps (from below) + 2 M3 clearance holes
  row 3 (front):  4 magnet pockets for 4 x 2 mm magnets, 4 diameters

Every row grows from LEFT to RIGHT. The corner cut at the back-left tells you which side
is which when you look at the plate from the top.

Conventions
  * User parameters are in mm. Fusion's API works in cm internally, so values read back
    from a parameter (.value) are in cm.
  * Edit PARAMS and run again: every run creates a NEW document.
  * Plate underside is z = 0, top face is z = mini_t.
  * Sketches are on the XY plane. If your Fusion is "Y up" the plate looks standing up:
    the geometry is still correct.
"""

import math
import traceback

import adsk.core
import adsk.fusion

# (name, expression, comment)
PARAMS = [
    ("mini_t", "5 mm", "Plate thickness"),
    ("mini_pitch", "11 mm", "Distance between hole centers (both directions)"),
    ("mini_margin", "5.5 mm", "Margin around the outer holes"),
    ("mini_corner", "6 mm", "Size of the orientation corner cut (back-left)"),

    # screw pilot holes for M3 screws going straight into the plastic
    ("screw_d", "3 mm", "M3 screw nominal diameter"),
    ("pilot_d1", "2.5 mm", "Pilot hole 1"),
    ("pilot_d2", "2.6 mm", "Pilot hole 2"),
    ("pilot_d3", "2.7 mm", "Pilot hole 3"),
    ("pilot_d4", "2.8 mm", "Pilot hole 4"),

    # clearance holes (the screw passes freely through the top plate)
    ("clear_d1", "3.2 mm", "Clearance hole 1"),
    ("clear_d2", "3.4 mm", "Clearance hole 2"),

    # M3 nut traps
    ("nut_af", "5.5 mm", "M3 nut across flats"),
    ("nut_h", "2.4 mm", "M3 nut thickness"),
    ("nut_trap_af1", "nut_af + 0.2 mm", "Nut trap 1 across flats"),
    ("nut_trap_af2", "nut_af + 0.4 mm", "Nut trap 2 across flats"),
    ("nut_trap_depth", "nut_h + 0.2 mm", "Nut trap depth (from below)"),
    ("nut_through_d", "3.4 mm", "Hole through the nut trap"),

    # magnets 4 x 2 mm
    ("magnet_d", "4 mm", "Magnet diameter"),
    ("magnet_h", "2 mm", "Magnet height"),
    ("magnet_d1", "magnet_d + 0.1 mm", "Magnet pocket 1"),
    ("magnet_d2", "magnet_d + 0.2 mm", "Magnet pocket 2"),
    ("magnet_d3", "magnet_d + 0.3 mm", "Magnet pocket 3"),
    ("magnet_d4", "magnet_d + 0.4 mm", "Magnet pocket 4"),
    ("magnet_depth", "magnet_h + 0.2 mm", "Magnet pocket depth (from the top)"),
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


def all_profiles(sk):
    """Every closed profile of a sketch, as an ObjectCollection."""
    col = adsk.core.ObjectCollection.create()
    for i in range(sk.profiles.count):
        col.add(sk.profiles.item(i))
    if col.count == 0:
        raise RuntimeError("Sketch '{}' has no closed profile".format(sk.name))
    return col


def cut_through_all(comp, sk, name):
    """Cut every profile of the sketch through everything, positive direction."""
    inp = comp.features.extrudeFeatures.createInput(
        all_profiles(sk), adsk.fusion.FeatureOperations.CutFeatureOperation)
    inp.setAllExtent(adsk.fusion.ExtentDirections.PositiveExtentDirection)
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


def cut_distance_all(comp, sk, dist_expr, name):
    """Cut every profile of the sketch by a distance, positive direction."""
    inp = comp.features.extrudeFeatures.createInput(
        all_profiles(sk), adsk.fusion.FeatureOperations.CutFeatureOperation)
    inp.setDistanceExtent(False, vi(dist_expr))
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


def hexagon(cx, cy, across_flats_cm):
    """Corners of a regular hexagon with a flat side at the top and bottom."""
    r = across_flats_cm / math.sqrt(3.0)  # circumradius
    return [(cx + r * math.cos(math.radians(60 * i)),
             cy + r * math.sin(math.radians(60 * i))) for i in range(6)]


def build(design, comp):
    """Plate, then the three rows of test features."""
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane
    pitch = p("mini_pitch")
    margin = p("mini_margin")
    corner = p("mini_corner")
    xs = [(i - 1.5) * pitch for i in range(4)]          # four columns, left to right
    y_back, y_mid, y_front = pitch, 0.0, -pitch          # three rows
    x_min, x_max = xs[0] - margin, xs[3] + margin
    y_min, y_max = y_front - margin, y_back + margin

    step("plate outline")
    sk = new_sketch(comp, xy, "Sketch_PlateOutline")
    # Rectangle with the back-left corner cut: tells you which way is up.
    add_polygon(sk, [(x_min, y_min), (x_max, y_min), (x_max, y_max),
                     (x_min + corner, y_max), (x_min, y_max - corner)])
    feat = comp.features.extrudeFeatures.addSimple(
        sk.profiles.item(0), vi("mini_t"),
        adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
    feat.name = "Extrude_Plate"

    step("screw pilot holes")
    sk = new_sketch(comp, xy, "Sketch_PilotHoles")
    for x, name in zip(xs, ["pilot_d1", "pilot_d2", "pilot_d3", "pilot_d4"]):
        add_circle(sk, x, y_back, name, design)
    cut_through_all(comp, sk, "Cut_PilotHoles")

    step("clearance and nut-trap through holes")
    sk = new_sketch(comp, xy, "Sketch_MiddleRowHoles")
    add_circle(sk, xs[0], y_mid, "nut_through_d", design)
    add_circle(sk, xs[1], y_mid, "nut_through_d", design)
    add_circle(sk, xs[2], y_mid, "clear_d1", design)
    add_circle(sk, xs[3], y_mid, "clear_d2", design)
    cut_through_all(comp, sk, "Cut_MiddleRowHoles")

    step("nut traps")
    sk = new_sketch(comp, xy, "Sketch_NutTraps")
    add_polygon(sk, hexagon(xs[0], y_mid, p("nut_trap_af1")))
    add_polygon(sk, hexagon(xs[1], y_mid, p("nut_trap_af2")))
    # The hexagons are drawn from the numbers above: re-run the script after changing
    # nut_trap_af1/2 (they are not dimension-linked).
    cut_distance_all(comp, sk, "nut_trap_depth", "Cut_NutTraps")

    step("magnet pockets")
    plane_top = offset_plane(comp, xy, "mini_t - magnet_depth", "Plane_MagnetFloor")
    sk = new_sketch(comp, plane_top, "Sketch_MagnetPockets")
    for x, name in zip(xs, ["magnet_d1", "magnet_d2", "magnet_d3", "magnet_d4"]):
        add_circle(sk, x, y_front, name, design)
    cut_through_all(comp, sk, "Cut_MagnetPockets")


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
        comp.name = "FastenerTest"

        build(design, comp)

        step("finish")
        body = comp.bRepBodies.item(0)
        body.name = "FastenerTest"
        try:
            app.activeViewport.fit()
        except Exception:
            pass
        msg = ("FastenerTest created.\n"
               "Volume: {:.1f} cm3 (about {:.0f} g in PLA).\n"
               "Print flat, top face up, no supports.".format(body.volume, body.volume * 1.24))
        if WARNINGS:
            msg += "\n\nWarnings (geometry is fine, only parametric links missing):\n- " \
                   + "\n- ".join(WARNINGS)
        ui.messageBox(msg)

    except Exception:
        if ui:
            ui.messageBox("FastenerTest failed at step: {}\n\n{}".format(
                _step[0], traceback.format_exc()))
