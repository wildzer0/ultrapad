# -*- coding: utf-8 -*-
"""
TestPlate - Fusion 360 script (Macropad, phase 6a).

Builds a small, fast-to-print plate to check printing tolerances before the
full case:
  * one MX switch hole (Glorious Mako, plate mount, 1.5 mm plate)
  * one encoder hole (EC11, M7 thread)
  * the GC9A01 display seat: glass window, PCB pocket, slot for the PCB tab

Conventions
  * All user parameters are in mm. Fusion's API works internally in cm, so
    every number read back from a parameter (.value) is in cm.
  * Edit the PARAMS table below, then run the script again. Every run creates
    a NEW document, so the current one is never touched.
  * Rule used for every printed hole/pocket: size = nominal + tol.
  * Plate top face is z = plate_thickness; the underside is z = 0. The display
    seat adds a boss BELOW the plate so the glass ends up `display_recess`
    below the top face while the PCB rests on the boss.
  * Sketches are placed on the XY plane. If your Fusion is "Y up" the plate
    will look standing up: the geometry is still correct.
"""

import traceback

import adsk.core
import adsk.fusion

# ---------------------------------------------------------------------------
# Parameters: (name, expression, comment). Order matters: an expression can
# only use parameters defined above it.
# ---------------------------------------------------------------------------
PARAMS = [
    # --- general
    ("tol", "0.15 mm",
     "Extra clearance added to every printed hole/pocket (total, on diameter or width)"),
    ("plate_thickness", "1.5 mm", "Plate thickness in the switch/encoder zone"),
    ("key_pitch", "19.05 mm", "Distance between key centers"),

    # --- switch (Glorious Mako, MX compatible)
    ("switch_cutout", "14 mm", "Nominal square hole for an MX switch"),
    ("switch_hole", "switch_cutout + tol", "Printed switch hole side"),

    # --- display GC9A01 (measured)
    ("display_pcb_d", "37.8 mm", "Display PCB diameter (measured)"),
    ("display_glass_d", "35.5 mm", "Display glass diameter (measured)"),
    ("display_total_h", "3.5 mm", "PCB + glass total thickness (measured)"),
    ("display_pcb_t", "1.5 mm", "PCB thickness (measured)"),
    ("display_glass_h", "display_total_h - display_pcb_t", "Glass stack height above the PCB"),
    ("display_recess", "0.2 mm", "How far the glass sits below the plate top face"),
    ("display_seat_t", "display_glass_h + display_recess - plate_thickness",
     "Boss thickness under the plate (seat plane depth below plate underside)"),
    ("display_wall", "1.2 mm", "Wall around the PCB pocket"),
    ("display_wall_h", "display_pcb_t", "Height of the lateral wall holding the PCB"),
    ("display_pocket_d", "display_pcb_d + tol", "PCB pocket diameter"),
    ("display_window_d", "display_glass_d + tol", "Glass window diameter"),
    ("display_boss_d", "display_pocket_d + 2 * display_wall", "Outer diameter of the boss"),
    ("display_tab_w", "22.8 mm", "PCB tab width (measured)"),
    ("display_tab_h", "10.5 mm", "PCB tab height beyond the circle chord (measured, info only)"),
    ("display_total_l", "45.6 mm", "PCB length, top of the arc -> end of the tab (measured)"),
    ("display_tab_reach", "display_total_l - display_pcb_d / 2",
     "Distance display center -> end of the tab (derived: 26.7 mm)"),
    ("display_hole_d", "2 mm", "Diameter of the two PCB mounting holes (measured)"),
    ("display_hole_dx", "17.7 mm", "Distance between the two PCB hole centers (measured)"),
    ("display_hole_y", "23 mm",
     "Distance display center -> hole centers, along the tab (measured, approximate)"),
    ("display_peg_d", "display_hole_d - tol", "Printed peg going through a PCB hole"),
    ("display_peg_extra", "0.8 mm", "Peg length protruding below the PCB (for heat staking/glue)"),
    ("display_tab_slot_w", "display_tab_w + tol", "Tab slot width"),
    ("display_tab_slot_l", "display_tab_reach + tol", "Tab slot length from display center"),
    ("display_tab_boss_w", "display_tab_slot_w + 2 * display_wall", "Tab boss width"),
    ("display_tab_boss_l", "display_tab_slot_l + display_wall", "Tab boss length from display center"),

    # --- encoder EC11 (measured)
    ("encoder_thread_d", "7 mm", "Thread diameter (M7)"),
    ("encoder_clearance", "0.2 mm", "Extra clearance for the thread (on top of tol)"),
    ("encoder_hole_d", "encoder_thread_d + encoder_clearance + tol", "Printed encoder hole"),
    ("encoder_thread_len", "5.5 mm", "Threaded length above the body top (measured)"),
    ("encoder_shaft_len", "19.5 mm", "Shaft length above the body top (measured)"),
    ("encoder_body_h", "6.2 mm", "Metal body height, module PCB top -> body top (measured)"),
    ("encoder_pcb_t", "1.5 mm", "KY-040 module PCB thickness (measured)"),
    ("encoder_pcb_l", "26 mm", "KY-040 module PCB length (measured)"),
    ("encoder_pcb_w", "19 mm", "KY-040 module PCB width (measured)"),
    ("encoder_header_out", "4.6 mm", "Header protrusion (measured)"),
    ("encoder_mhole_d", "2.7 mm", "KY-040 PCB mounting hole diameter (measured)"),
    ("encoder_mhole_dx", "15.5 mm", "Distance between the two KY-040 hole centers (measured)"),
    ("encoder_mhole_off", "7.75 mm",
     "Shaft axis -> line through the hole centers (measured 7.5-8 mm)"),
    ("knob_d", "14.4 mm", "Knob diameter (measured)"),
    ("knob_h", "16.8 mm", "Knob height (measured)"),

    # --- test plate layout
    ("test_margin", "2 mm", "Plate margin around the display boss"),
]

MM = 0.1  # 1 mm in Fusion internal units (cm)

_step = ["init"]   # name of the step in progress, shown in the error box
WARNINGS = []      # non-fatal problems (e.g. a dimension that could not be added)


# ---------------------------------------------------------------------------
# Small helpers
# ---------------------------------------------------------------------------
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
    """Value of a user parameter in cm (internal units)."""
    p = design.userParameters.itemByName(name)
    if p is None:
        raise RuntimeError("Missing user parameter: " + name)
    return p.value


def add_params(design):
    """Create (or update) all user parameters from the PARAMS table."""
    step("user parameters")
    ups = design.userParameters
    for name, expr, comment in PARAMS:
        existing = ups.itemByName(name)
        if existing is not None:
            existing.expression = expr
            existing.comment = comment
        else:
            ups.add(name, vi(expr), "mm", comment)


def add_computed_param(design, name, value_cm, comment):
    """Add a parameter whose value was computed in Python (layout results)."""
    expr = "{:.3f} mm".format(value_cm / MM)
    ups = design.userParameters
    existing = ups.itemByName(name)
    if existing is not None:
        existing.expression = expr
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


def add_circle(sk, cx, cy, d_cm, d_expr, at_origin=False):
    """Circle driven by a diameter dimension linked to a user parameter."""
    circle = sk.sketchCurves.sketchCircles.addByCenterRadius(pt(cx, cy), d_cm / 2.0)
    if at_origin:
        try:
            sk.geometricConstraints.addCoincident(circle.centerSketchPoint, sk.originPoint)
        except Exception:
            WARNINGS.append(sk.name + ": could not pin circle center to origin")
    try:
        dim = sk.sketchDimensions.addDiameterDimension(
            circle, pt(cx + d_cm * 0.8, cy + d_cm * 0.8))
        dim.parameter.expression = d_expr
    except Exception:
        WARNINGS.append(sk.name + ": diameter not linked to " + d_expr)
    return circle


def add_center_rect(sk, cx, cy, w_cm, h_cm, w_expr, h_expr):
    """Centered rectangle with width/height dimensions linked to parameters."""
    lines = sk.sketchCurves.sketchLines.addCenterPointRectangle(
        pt(cx, cy), pt(cx + w_cm / 2.0, cy + h_cm / 2.0))
    horiz = None
    vert = None
    for i in range(lines.count):
        ln = lines.item(i)
        a = ln.startSketchPoint.geometry
        b = ln.endSketchPoint.geometry
        if abs(a.y - b.y) < 1e-6 and horiz is None:
            horiz = ln
        elif abs(a.x - b.x) < 1e-6 and vert is None:
            vert = ln
    aligned = adsk.fusion.DimensionOrientations.AlignedDimensionOrientation
    try:
        d = sk.sketchDimensions.addDistanceDimension(
            horiz.startSketchPoint, horiz.endSketchPoint, aligned,
            pt(cx, cy - h_cm / 2.0 - 0.5))
        d.parameter.expression = w_expr
        d = sk.sketchDimensions.addDistanceDimension(
            vert.startSketchPoint, vert.endSketchPoint, aligned,
            pt(cx + w_cm / 2.0 + 0.5, cy))
        d.parameter.expression = h_expr
    except Exception:
        WARNINGS.append(sk.name + ": rectangle size not linked to parameters")
    return lines


def all_profiles(sk):
    """Every closed profile of a sketch, as an ObjectCollection."""
    col = adsk.core.ObjectCollection.create()
    for i in range(sk.profiles.count):
        col.add(sk.profiles.item(i))
    if col.count == 0:
        raise RuntimeError("Sketch '{}' has no closed profile".format(sk.name))
    return col


def first_profile(sk):
    """The only closed profile of a sketch (every sketch here has exactly one)."""
    if sk.profiles.count != 1:
        raise RuntimeError("Sketch '{}' has {} profiles, expected 1".format(
            sk.name, sk.profiles.count))
    return sk.profiles.item(0)


def extrude_new_body(comp, sk, dist_expr, name):
    """Extrude the sketch profile as a new body."""
    feat = comp.features.extrudeFeatures.addSimple(
        first_profile(sk), vi(dist_expr),
        adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
    feat.name = name
    return feat


def extrude_join(comp, sk, dist_expr, name):
    """Extrude the sketch profile (positive direction) and join it to the body."""
    inp = comp.features.extrudeFeatures.createInput(
        first_profile(sk), adsk.fusion.FeatureOperations.JoinFeatureOperation)
    inp.setDistanceExtent(False, vi(dist_expr))
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


def extrude_join_all(comp, sk, dist_expr, name):
    """Like extrude_join, but uses every profile of the sketch."""
    inp = comp.features.extrudeFeatures.createInput(
        all_profiles(sk), adsk.fusion.FeatureOperations.JoinFeatureOperation)
    inp.setDistanceExtent(False, vi(dist_expr))
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


def cut_distance(comp, sk, dist_expr, name):
    """Cut the sketch profile (positive direction) by a given distance."""
    inp = comp.features.extrudeFeatures.createInput(
        first_profile(sk), adsk.fusion.FeatureOperations.CutFeatureOperation)
    inp.setDistanceExtent(False, vi(dist_expr))
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


def cut_through(comp, sk, name):
    """Cut the sketch profile through everything in the positive direction."""
    inp = comp.features.extrudeFeatures.createInput(
        first_profile(sk), adsk.fusion.FeatureOperations.CutFeatureOperation)
    inp.setAllExtent(adsk.fusion.ExtentDirections.PositiveExtentDirection)
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


# ---------------------------------------------------------------------------
# Layout (cm). Display at the origin, PCB tab pointing towards -Y (pins at the
# bottom, like in the final case). Switch and encoder in a column on the left.
# ---------------------------------------------------------------------------
def compute_layout(design):
    p = lambda n: prm(design, n)
    boss_r = p("display_boss_d") / 2.0
    half_x = max(boss_r, p("display_tab_boss_w") / 2.0)
    margin = p("test_margin")
    col_w = p("key_pitch") + 4 * MM          # 4 mm slack around a key cell

    x_disp_min = -(half_x + margin)
    x_min = x_disp_min - col_w
    x_max = half_x + margin
    y_max = boss_r + margin
    y_min = -p("display_tab_boss_l") - margin

    col_x = x_disp_min - col_w / 2.0
    return {
        "x_min": x_min, "x_max": x_max, "y_min": y_min, "y_max": y_max,
        "switch": (col_x, y_max - col_w / 2.0),
        "encoder": (col_x, y_min + col_w / 2.0),
    }


# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
def build_plate(design, comp, lay):
    """Plate body, switch hole, encoder hole."""
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane

    step("plate outline sketch")
    width = lay["x_max"] - lay["x_min"]
    depth = lay["y_max"] - lay["y_min"]
    add_computed_param(design, "test_plate_w", width, "Test plate width (computed by script)")
    add_computed_param(design, "test_plate_d", depth, "Test plate depth (computed by script)")
    sk = new_sketch(comp, xy, "Sketch_PlateOutline")
    add_center_rect(sk, (lay["x_min"] + lay["x_max"]) / 2.0,
                    (lay["y_min"] + lay["y_max"]) / 2.0,
                    width, depth, "test_plate_w", "test_plate_d")
    step("plate extrusion")
    extrude_new_body(comp, sk, "plate_thickness", "Extrude_Plate")

    step("switch hole")
    sx, sy = lay["switch"]
    sk = new_sketch(comp, xy, "Sketch_SwitchHole")
    add_center_rect(sk, sx, sy, p("switch_hole"), p("switch_hole"),
                    "switch_hole", "switch_hole")
    cut_through(comp, sk, "Cut_SwitchHole")

    step("encoder hole")
    ex, ey = lay["encoder"]
    sk = new_sketch(comp, xy, "Sketch_EncoderHole")
    add_circle(sk, ex, ey, p("encoder_hole_d"), "encoder_hole_d")
    cut_through(comp, sk, "Cut_EncoderHole")


def build_display_seat(design, comp):
    """Boss under the plate, PCB pocket, tab slot, glass window (display at origin)."""
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane
    if p("display_seat_t") <= 0.01:
        raise RuntimeError("display_seat_t <= 0.1 mm: plate is already thick enough, "
                           "the display seat logic needs a boss. Check parameters.")

    step("display planes")
    # All three planes are BELOW the plate underside (negative offsets).
    plane_boss = offset_plane(
        comp, xy, "-(display_seat_t + display_wall_h)", "Plane_BossBottom")
    plane_cut = offset_plane(
        comp, xy, "-(display_seat_t + display_wall_h + 0.5 mm)", "Plane_PocketStart")
    plane_seat = offset_plane(comp, xy, "-display_seat_t", "Plane_DisplaySeat")

    # Boss extrusions overlap 0.5 mm into the plate so the join is robust.
    boss_len = "display_seat_t + display_wall_h + 0.5 mm"

    step("display boss (round)")
    sk = new_sketch(comp, plane_boss, "Sketch_DisplayBoss")
    add_circle(sk, 0, 0, p("display_boss_d"), "display_boss_d", at_origin=True)
    extrude_join(comp, sk, boss_len, "Extrude_DisplayBoss")

    step("display boss (tab)")
    sk = new_sketch(comp, plane_boss, "Sketch_DisplayTabBoss")
    add_center_rect(sk, 0, -p("display_tab_boss_l") / 2.0,
                    p("display_tab_boss_w"), p("display_tab_boss_l"),
                    "display_tab_boss_w", "display_tab_boss_l")
    extrude_join(comp, sk, boss_len, "Extrude_DisplayTabBoss")

    step("PCB pocket")
    sk = new_sketch(comp, plane_cut, "Sketch_PcbPocket")
    add_circle(sk, 0, 0, p("display_pocket_d"), "display_pocket_d", at_origin=True)
    cut_distance(comp, sk, "display_wall_h + 0.5 mm", "Cut_PcbPocket")

    step("PCB tab slot")
    sk = new_sketch(comp, plane_cut, "Sketch_PcbTabSlot")
    add_center_rect(sk, 0, -p("display_tab_slot_l") / 2.0,
                    p("display_tab_slot_w"), p("display_tab_slot_l"),
                    "display_tab_slot_w", "display_tab_slot_l")
    cut_distance(comp, sk, "display_wall_h + 0.5 mm", "Cut_PcbTabSlot")

    step("PCB pegs")
    peg_drop = "display_seat_t + display_pcb_t + display_peg_extra"
    plane_peg = offset_plane(comp, xy, "-(" + peg_drop + ")", "Plane_PegTip")
    sk = new_sketch(comp, plane_peg, "Sketch_PcbPegs")
    half_dx = p("display_hole_dx") / 2.0
    for sign in (-1, 1):
        add_circle(sk, sign * half_dx, -p("display_hole_y"),
                   p("display_peg_d"), "display_peg_d")
    # 0.3 mm overlap into the solid above the seat plane keeps the join robust.
    extrude_join_all(comp, sk, "display_pcb_t + display_peg_extra + 0.3 mm", "Extrude_PcbPegs")

    step("glass window")
    sk = new_sketch(comp, plane_seat, "Sketch_GlassWindow")
    add_circle(sk, 0, 0, p("display_window_d"), "display_window_d", at_origin=True)
    cut_through(comp, sk, "Cut_GlassWindow")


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
            pass  # already parametric, or the timeline is already on

        add_params(design)

        step("component")
        occ = design.rootComponent.occurrences.addNewComponent(adsk.core.Matrix3D.create())
        comp = occ.component
        comp.name = "TestPlate"

        lay = compute_layout(design)
        build_plate(design, comp, lay)
        build_display_seat(design, comp)

        step("finish")
        body = comp.bRepBodies.item(0)
        body.name = "TestPlate"
        grams = body.volume * 1.24  # cm^3 * PLA density g/cm^3
        try:
            app.activeViewport.fit()
        except Exception:
            pass

        msg = ("TestPlate created.\n"
               "Size: {:.1f} x {:.1f} x {:.1f} mm\n"
               "Volume: {:.1f} cm3 (about {:.0f} g in PLA, solid)\n"
               "Print with the TOP face on the bed.".format(
                   (lay["x_max"] - lay["x_min"]) / MM,
                   (lay["y_max"] - lay["y_min"]) / MM,
                   (prm(design, "plate_thickness") + prm(design, "display_seat_t")
                    + prm(design, "display_wall_h")) / MM,
                   body.volume, grams))
        if WARNINGS:
            msg += "\n\nWarnings (geometry is fine, only parametric links missing):\n- " \
                   + "\n- ".join(WARNINGS)
        ui.messageBox(msg)

    except Exception:
        if ui:
            ui.messageBox("TestPlate failed at step: {}\n\n{}".format(
                _step[0], traceback.format_exc()))
