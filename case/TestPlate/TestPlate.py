# -*- coding: utf-8 -*-
"""
TestPlate - Fusion 360 script (Macropad, phase 6a).

Small, fast-to-print plate to tune the GC9A01 display seat (and, optionally, the
MX switch hole and the encoder hole, which are already verified).

Display seat, simple version
  * The PCB sits in a plain RECTANGULAR pocket, deliberately oversized: it does not
    follow the PCB outline. The PCB is located by two printed pegs that go through its
    two mounting holes (one round peg, one narrow "blade" peg that absorbs the error on
    the hole spacing). A drop of glue or tape holds it.
  * The display is inserted from BELOW, screen facing the plate. The glass goes into a
    pocket, covered by a thin bezel with a smaller visible window.
  * Simple rectangular reliefs above the PCB seat for the FPC connector and for the
    solder tips of the pin header.

Conventions
  * User parameters are in mm. Fusion's API works in cm internally, so values read
    back from a parameter (.value) are in cm.
  * Edit PARAMS and run again: every run creates a NEW document.
  * Plate underside is z = 0, top face is z = plate_thickness.
  * Looking at the plate from above (top face), the display is seen from its screen
    side with the PCB tab pointing DOWN (-Y). X to the right.
  * Sketches are on the XY plane. If your Fusion is "Y up" the plate looks standing
    up: the geometry is still correct.
"""

import traceback

import adsk.core
import adsk.fusion

# ---------------------------------------------------------------------------
# Parameters: (name, expression, comment). An expression can only use
# parameters defined above it.
# ---------------------------------------------------------------------------
PARAMS = [
    # --- general
    ("tol", "0.15 mm", "Clearance for switch/encoder holes (verified)"),
    ("display_tol", "0.4 mm", "Clearance for the glass pocket and the FPC/pin reliefs"),
    ("display_pcb_tol", "0.5 mm",
     "Clearance for the PCB pocket. Printed holes come out ~0.15 mm small"),
    ("plate_thickness", "1.5 mm", "Plate thickness"),
    ("key_pitch", "19.05 mm", "Distance between key centers"),

    # --- switch / encoder (verified, only built if INCLUDE_SWITCH_AND_ENCODER)
    ("switch_cutout", "14 mm", "Nominal square hole for an MX switch"),
    ("switch_hole", "switch_cutout + tol", "Printed switch hole side"),
    ("encoder_thread_d", "7 mm", "Thread diameter (M7)"),
    ("encoder_clearance", "0.2 mm", "Extra clearance for the thread (on top of tol)"),
    ("encoder_hole_d", "encoder_thread_d + encoder_clearance + tol", "Printed encoder hole"),
    ("encoder_thread_len", "5.5 mm", "Threaded length above the body top (measured)"),
    ("encoder_shaft_len", "19.5 mm", "Shaft length above the body top (measured)"),
    ("encoder_body_h", "6.2 mm", "Metal body height above the module PCB (measured)"),
    ("encoder_pcb_t", "1.5 mm", "KY-040 module PCB thickness (measured)"),
    ("encoder_pcb_l", "26 mm", "KY-040 module PCB length (measured)"),
    ("encoder_pcb_w", "19 mm", "KY-040 module PCB width (measured)"),
    ("encoder_header_out", "4.6 mm", "Header protrusion (measured)"),
    ("encoder_mhole_d", "2.7 mm", "KY-040 PCB mounting hole diameter (measured)"),
    ("encoder_mhole_dx", "15.5 mm", "Distance between the two KY-040 hole centers (measured)"),
    ("encoder_mhole_off", "7.75 mm", "Shaft axis -> line through the hole centers (7.5-8 mm)"),
    ("knob_d", "14.4 mm", "Knob diameter (measured)"),
    ("knob_h", "16.8 mm", "Knob height (measured)"),

    # --- display module (measured)
    ("display_pcb_d", "37.8 mm", "PCB diameter"),
    ("display_pcb_t", "1.5 mm", "PCB thickness"),
    ("display_glass_d", "35.6 mm", "Panel diameter (larger near the FPC connector)"),
    ("display_total_h", "3.5 mm", "PCB + glass total thickness"),
    ("display_glass_h", "display_total_h - display_pcb_t", "Glass stack height above the PCB"),
    ("display_active_d", "32.4 mm", "Active (lit) area diameter (generic datasheet)"),
    ("display_tab_w", "22.8 mm", "PCB tab width"),
    ("display_total_l", "45.6 mm", "PCB length, top of the arc -> end of the tab"),
    ("display_tab_reach", "display_total_l - display_pcb_d / 2",
     "Display center -> end of the tab (26.7 mm)"),
    ("display_fpc_w", "17 mm", "FPC connector width where it enters under the glass"),
    ("display_fpc_out", "3.5 mm", "FPC connector extent beyond the glass circle"),
    ("display_fpc_h", "1.9 mm", "FPC connector height above the PCB"),
    ("display_pin_h", "1.5 mm", "Pin solder tips protrusion above the PCB front face"),
    ("display_pin_edge", "1.5 mm", "Tab end edge -> pin row center"),

    # --- display mounting holes (screen side view, tab pointing down)
    ("display_hole_d", "2 mm", "PCB mounting hole diameter"),
    ("display_hole_left", "1.7 mm",
     "Left tab edge -> LEFT hole center (0.7 mm to the hole edge + 1.0 mm radius)"),
    ("display_hole_pitch", "19.2 mm",
     "Distance between hole centers (17.2 mm measured between hole EDGES + 2.0 mm)"),
    ("display_hole_edge", "6 mm", "Tab end edge -> hole centers (5 mm to the hole edge + 1.0 mm)"),
    ("display_hole_x1", "-display_tab_w / 2 + display_hole_left", "Left hole x (tab centered on x = 0)"),
    ("display_hole_x2", "display_hole_x1 + display_hole_pitch", "Right hole x"),
    ("display_hole_y", "display_tab_reach - display_hole_edge",
     "Hole centers: distance from the display center, towards the tab"),
    ("display_peg_d", "1.5 mm", "Round peg (left hole), hole is 2.0 mm"),
    ("display_peg2_w", "1 mm", "Blade peg width along the hole line (absorbs spacing errors)"),
    ("display_peg2_l", "1.7 mm", "Blade peg length across the hole line"),
    ("display_peg_extra", "0.8 mm", "Pegs protrusion below the PCB (glue / heat staking)"),

    # --- display seat design
    ("display_recess", "0.8 mm",
     "Glass top -> plate top face (leaves a ~0.6 mm bezel over the glass and the FPC)"),
    ("display_seat_t", "display_glass_h + display_recess - plate_thickness",
     "Boss thickness under the plate = depth of the PCB seat plane below the underside"),
    ("display_wall", "1.2 mm", "Wall around the PCB pocket"),
    ("display_wall_h", "display_pcb_t", "Height of the pocket walls"),
    ("display_pocket_w", "display_pcb_d + display_pcb_tol", "PCB pocket width"),
    ("display_pocket_top", "display_pcb_d / 2 + display_pcb_tol / 2",
     "Pocket edge above the display center"),
    ("display_pocket_bottom", "display_tab_reach + display_pcb_tol",
     "Pocket edge below the display center (towards the tab)"),
    ("display_pocket_l", "display_pocket_top + display_pocket_bottom", "PCB pocket length"),
    ("display_pocket_cy", "(display_pocket_top - display_pocket_bottom) / 2",
     "Pocket center y"),
    ("display_boss_w", "display_pocket_w + 2 * display_wall", "Boss width"),
    ("display_boss_l", "display_pocket_l + 2 * display_wall", "Boss length"),
    ("display_window_d", "display_active_d + 1 mm", "Visible window diameter"),
    ("display_glass_pocket_d", "display_glass_d + display_tol", "Glass pocket diameter"),
    ("display_glass_pocket_h", "display_glass_h + 0.2 mm", "Glass pocket height above the seat"),
    ("display_fpc_pocket_w", "display_fpc_w + display_tol", "FPC relief width (simple rectangle)"),
    ("display_fpc_pocket_l", "display_glass_d / 2 + display_fpc_out + display_tol",
     "FPC relief length from the display center"),
    ("display_fpc_pocket_h", "display_fpc_h + 0.2 mm", "FPC relief height above the seat"),
    ("display_ear_w", "display_glass_pocket_d",
     "Straight-sided relief: as wide as the glass pocket, so its walls are the tangents of "
     "the circle running straight down (no corner for the glass strip to hit)"),
    ("display_ear_l", "display_glass_d / 2 + 1 mm",
     "Straight-sided relief length from the display center (stops short of the pegs)"),
    ("display_pin_pocket_w", "21 mm", "Pin relief width: generous, covers the 7 pins (15.2 mm) and their solder cones"),
    ("display_pin_pocket_l", "4 mm", "Pin relief length along the tab: runs from 3.5 mm before the pins to the pocket end"),
    ("display_pin_pocket_h", "display_pin_h + 0.3 mm", "Pin relief height above the seat"),

    # --- layout
    ("test_margin", "2 mm", "Plate margin around the boss"),
]

MM = 0.1  # 1 mm in Fusion internal units (cm)

# Switch and encoder holes are verified (tol = 0.15 mm), so the plate is reduced to
# the display seat. Set to True to add them back.
INCLUDE_SWITCH_AND_ENCODER = False

_step = ["init"]   # step in progress, shown in the error box
WARNINGS = []      # non-fatal problems (a dimension that could not be linked)


# ---------------------------------------------------------------------------
# Helpers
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
    """The only closed profile of a sketch."""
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


def _extrude(comp, profiles, operation, dist_expr, name):
    inp = comp.features.extrudeFeatures.createInput(profiles, operation)
    inp.setDistanceExtent(False, vi(dist_expr))
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


def extrude_join(comp, sk, dist_expr, name):
    """Extrude the sketch profile (positive direction) and join it to the body."""
    return _extrude(comp, first_profile(sk),
                    adsk.fusion.FeatureOperations.JoinFeatureOperation, dist_expr, name)


def extrude_join_all(comp, sk, dist_expr, name):
    """Like extrude_join, but uses every profile of the sketch."""
    return _extrude(comp, all_profiles(sk),
                    adsk.fusion.FeatureOperations.JoinFeatureOperation, dist_expr, name)


def cut_distance(comp, sk, dist_expr, name):
    """Cut the sketch profile (positive direction) by a given distance."""
    return _extrude(comp, first_profile(sk),
                    adsk.fusion.FeatureOperations.CutFeatureOperation, dist_expr, name)


def cut_through(comp, sk, name):
    """Cut the sketch profile through everything in the positive direction."""
    inp = comp.features.extrudeFeatures.createInput(
        first_profile(sk), adsk.fusion.FeatureOperations.CutFeatureOperation)
    inp.setAllExtent(adsk.fusion.ExtentDirections.PositiveExtentDirection)
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


def check_skin(design, pocket_h_param, what):
    """Refuse a relief that would leave less than 0.5 mm of plate on top of it."""
    skin = (prm(design, "plate_thickness") + prm(design, "display_seat_t")
            - prm(design, pocket_h_param))
    if skin < 0.5 * MM:
        raise RuntimeError("Skin over the {} is {:.2f} mm (< 0.5): increase "
                           "display_recess.".format(what, skin / MM))


# ---------------------------------------------------------------------------
# Layout (cm). Display center at the origin.
# ---------------------------------------------------------------------------
def compute_layout(design):
    p = lambda n: prm(design, n)
    half_x = p("display_boss_w") / 2.0
    margin = p("test_margin")
    col_w = (p("key_pitch") + 4 * MM) if INCLUDE_SWITCH_AND_ENCODER else 0.0

    x_disp_min = -(half_x + margin)
    y_max = p("display_pocket_top") + p("display_wall") + margin
    y_min = -(p("display_pocket_bottom") + p("display_wall")) - margin
    col_x = x_disp_min - col_w / 2.0
    return {
        "x_min": x_disp_min - col_w, "x_max": half_x + margin,
        "y_min": y_min, "y_max": y_max,
        "switch": (col_x, y_max - col_w / 2.0),
        "encoder": (col_x, y_min + col_w / 2.0),
    }


# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
def build_plate(design, comp, lay):
    """Plate body and, optionally, the switch and encoder holes."""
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

    if not INCLUDE_SWITCH_AND_ENCODER:
        return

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
    """Boss, oversized PCB pocket, glass pocket, reliefs, window and pegs."""
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane
    if p("display_seat_t") <= 0.01:
        raise RuntimeError("display_seat_t <= 0.1 mm: check display_recess / plate_thickness.")
    check_skin(design, "display_glass_pocket_h", "glass pocket")
    check_skin(design, "display_fpc_pocket_h", "FPC relief")
    check_skin(design, "display_pin_pocket_h", "pin relief")

    step("display planes")
    # All planes are BELOW the plate underside (negative offsets).
    plane_boss = offset_plane(
        comp, xy, "-(display_seat_t + display_wall_h)", "Plane_BossBottom")
    plane_cut = offset_plane(
        comp, xy, "-(display_seat_t + display_wall_h + 0.5 mm)", "Plane_PocketStart")
    plane_seat = offset_plane(comp, xy, "-display_seat_t", "Plane_DisplaySeat")

    step("boss")
    # Overlaps 0.5 mm into the plate so the join is robust.
    sk = new_sketch(comp, plane_boss, "Sketch_Boss")
    add_center_rect(sk, 0, p("display_pocket_cy"), p("display_boss_w"), p("display_boss_l"),
                    "display_boss_w", "display_boss_l")
    extrude_join(comp, sk, "display_seat_t + display_wall_h + 0.5 mm", "Extrude_Boss")

    step("PCB pocket")
    sk = new_sketch(comp, plane_cut, "Sketch_PcbPocket")
    add_center_rect(sk, 0, p("display_pocket_cy"), p("display_pocket_w"), p("display_pocket_l"),
                    "display_pocket_w", "display_pocket_l")
    cut_distance(comp, sk, "display_wall_h + 0.5 mm", "Cut_PcbPocket")

    step("glass pocket")
    sk = new_sketch(comp, plane_seat, "Sketch_GlassPocket")
    add_circle(sk, 0, 0, p("display_glass_pocket_d"), "display_glass_pocket_d", at_origin=True)
    cut_distance(comp, sk, "display_glass_pocket_h", "Cut_GlassPocket")

    step("FPC relief")
    sk = new_sketch(comp, plane_seat, "Sketch_FpcRelief")
    add_center_rect(sk, 0, -p("display_fpc_pocket_l") / 2.0,
                    p("display_fpc_pocket_w"), p("display_fpc_pocket_l"),
                    "display_fpc_pocket_w", "display_fpc_pocket_l")
    cut_distance(comp, sk, "display_fpc_pocket_h", "Cut_FpcRelief")

    step("straight-sided relief")
    sk = new_sketch(comp, plane_seat, "Sketch_StraightRelief")
    add_center_rect(sk, 0, -p("display_ear_l") / 2.0, p("display_ear_w"), p("display_ear_l"),
                    "display_ear_w", "display_ear_l")
    cut_distance(comp, sk, "display_glass_pocket_h", "Cut_StraightRelief")

    step("pin relief")
    pin_y = p("display_tab_reach") - p("display_pin_edge")
    sk = new_sketch(comp, plane_seat, "Sketch_PinRelief")
    add_center_rect(sk, 0, -pin_y, p("display_pin_pocket_w"), p("display_pin_pocket_l"),
                    "display_pin_pocket_w", "display_pin_pocket_l")
    cut_distance(comp, sk, "display_pin_pocket_h", "Cut_PinRelief")

    step("visible window")
    sk = new_sketch(comp, plane_seat, "Sketch_Window")
    add_circle(sk, 0, 0, p("display_window_d"), "display_window_d", at_origin=True)
    cut_through(comp, sk, "Cut_Window")

    step("pegs")
    peg_drop = "display_seat_t + display_pcb_t + display_peg_extra"
    plane_peg = offset_plane(comp, xy, "-(" + peg_drop + ")", "Plane_PegTip")
    sk = new_sketch(comp, plane_peg, "Sketch_Pegs")
    hy = -p("display_hole_y")
    add_circle(sk, p("display_hole_x1"), hy, p("display_peg_d"), "display_peg_d")
    add_center_rect(sk, p("display_hole_x2"), hy, p("display_peg2_w"), p("display_peg2_l"),
                    "display_peg2_w", "display_peg2_l")
    # The pegs run up to 0.5 mm below the plate top face, so they always fuse with
    # the solid above the seat, even where a relief is nearby.
    extrude_join_all(
        comp, sk,
        "display_seat_t + display_pcb_t + display_peg_extra + plate_thickness - 0.5 mm",
        "Extrude_Pegs")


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
