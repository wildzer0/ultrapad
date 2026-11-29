# -*- coding: utf-8 -*-
"""
Plug - Fusion 360 script (Macropad): a press-fit cap for the display window.

Use it while the display is missing (or later, with a translucent filament, as a light
diffuser). It is inserted FROM BELOW, exactly where the display glass goes:

        top of the plate (what you see)
   ───────────────┐            ┌───────────────   <- plate
          frame   │  ┌──────┐  │   (0.6 mm thick skin around the window)
                  │  │ HEAD │  │   <- head fills the window, flush with the top face, logo here
              ┌───┘  └──────┘  └───┐
              │      FLANGE        │              <- flange sits in the glass pocket, press fit
              └────────────────────┘
        (inserted from below, the plate is upside down while you do it)

How it holds
  * The head cannot go through the window (the flange is wider): the frame stops it.
  * Three small ribs on the flange rim touch the glass pocket wall (0.1 mm interference):
    friction keeps the plug in. They are on the +Y half only: the lower half of the pocket
    has wider reliefs for the display FPC and pins, where ribs would not touch anything.
    Fit the plug with the ribs towards the BACK of the case (the side opposite to the FPC).
  * A drop of glue or a piece of tape on the flange makes it permanent if you want.

Conventions
  * User parameters are in mm. Fusion's API works in cm internally, so values read back
    from a parameter (.value) are in cm.
  * Edit PARAMS (or Modify > Change Parameters) and run again: every run creates a NEW
    document. The defaults come from case/Macropad/Macropad.py (display_* parameters);
    if you changed the case by hand in Fusion, measure the window and the glass pocket
    and update plug_window_d, plug_pocket_d, plug_pocket_h and plug_frame_t.
  * z = 0 is the flange bottom. Print it flat on that face, logo face up, no supports.

Logo
  * Default: the text LOGO_TEXT engraved in the head.
  * Own logo: set LOGO_SVG to the full path of an SVG file. It is imported into the head
    sketch and engraved instead of the text.
"""

import math
import os
import traceback

import adsk.core
import adsk.fusion

LOGO_TEXT = "ULTRAPAD"   # engraved text (ignored when LOGO_SVG is set)
LOGO_SVG = ""            # optional: full path of an .svg file to engrave instead

# (name, expression, comment)
PARAMS = [
    # --- measured on the case (same values as Macropad.py)
    ("plug_window_d", "33.4 mm", "Visible window diameter in the plate (display_window_d)"),
    ("plug_pocket_d", "36 mm", "Glass pocket diameter (display_glass_pocket_d)"),
    ("plug_pocket_h", "2.2 mm", "Glass pocket height (display_glass_pocket_h)"),
    ("plug_frame_t", "0.6 mm", "Skin of plate between the window and the pocket"),

    # --- fit
    ("plug_tol", "0.15 mm", "Clearance per side (0.1 snug, 0.2 loose; depends on the printer)"),
    ("plug_head_d", "plug_window_d - 2 * plug_tol", "Head diameter"),
    ("plug_head_h", "plug_frame_t - 0.05 mm", "Head height (just below flush)"),
    ("plug_flange_d", "plug_pocket_d - 2 * plug_tol", "Flange diameter"),
    ("plug_flange_h", "plug_pocket_h - 0.2 mm", "Flange height"),
    ("plug_total_h", "plug_flange_h + plug_head_h", "Total height"),

    # --- press-fit ribs on the flange rim
    ("plug_rib_d", "1.6 mm", "Rib diameter"),
    ("plug_rib_over", "0.1 mm", "Rib interference with the pocket wall"),

    # --- logo
    ("plug_logo_h", "4 mm", "Text height"),
    ("plug_logo_depth", "0.25 mm", "Engraving depth (the head is only about 0.55 mm thick)"),
]

RIB_ANGLES_DEG = (30.0, 90.0, 150.0)  # +Y half only, see the docstring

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
    if dist_expr is None:
        inp.setAllExtent(adsk.fusion.ExtentDirections.PositiveExtentDirection)
    else:
        inp.setDistanceExtent(False, vi(dist_expr))
    feat = comp.features.extrudeFeatures.add(inp)
    feat.name = name
    return feat


def build_body(design, comp):
    """Flange with press-fit ribs, then the head on top of it."""
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane

    step("flange and ribs")
    sk = new_sketch(comp, xy, "Sketch_Flange")
    add_circle(sk, 0.0, 0.0, "plug_flange_d", design)
    # Rib centers: outer edge of the rib reaches (pocket radius + interference).
    rib_r = p("plug_rib_d") / 2.0
    center_r = p("plug_pocket_d") / 2.0 + p("plug_rib_over") - rib_r
    for ang in RIB_ANGLES_DEG:
        cx = center_r * math.cos(math.radians(ang))
        cy = center_r * math.sin(math.radians(ang))
        add_circle(sk, cx, cy, "plug_rib_d", design)
    # Flange + ribs overlap: every sub-profile is extruded, the union is one solid.
    extrude(comp, all_profiles(sk), "new", "plug_flange_h", "Extrude_Flange")

    step("head")
    plane = offset_plane(comp, xy, "plug_flange_h", "Plane_HeadBase")
    sk = new_sketch(comp, plane, "Sketch_Head")
    add_circle(sk, 0.0, 0.0, "plug_head_d", design)
    extrude(comp, sk.profiles.item(0), "join", "plug_head_h", "Extrude_Head")


def engrave_logo(design, comp):
    """Engrave LOGO_SVG (if set) or LOGO_TEXT into the top of the head. Never fatal."""
    step("logo")
    p = lambda n: prm(design, n)
    xy = comp.xYConstructionPlane
    plane = offset_plane(comp, xy, "plug_total_h - plug_logo_depth", "Plane_Logo")
    sk = new_sketch(comp, plane, "Sketch_Logo")
    try:
        if LOGO_SVG:
            if not os.path.isfile(LOGO_SVG):
                raise RuntimeError("LOGO_SVG not found: " + LOGO_SVG)
            if not sk.importSVG(LOGO_SVG, 0.0, 0.0, 1.0):
                raise RuntimeError("SVG import failed")
            profiles = all_profiles(sk)
        else:
            h = p("plug_logo_h")
            w = p("plug_head_d") * 0.85
            txt_in = sk.sketchTexts.createInput2(LOGO_TEXT, h)
            txt_in.setAsMultiLine(
                pt(-w / 2.0, h / 2.0), pt(w / 2.0, -h / 2.0),
                adsk.core.HorizontalAlignments.CenterHorizontalAlignment,
                adsk.core.VerticalAlignments.MiddleVerticalAlignment, 0)
            txt = sk.sketchTexts.add(txt_in)
            profiles = txt  # a SketchText can be extruded directly (keeps the counters of A, O...)
        extrude(comp, profiles, "cut", None, "Cut_Logo")
    except Exception:
        WARNINGS.append("logo not engraved ({}). The plug itself is fine: engrave it in Fusion "
                        "(Sketch > Text on the top face, then Extrude > Cut).".format(
                            traceback.format_exc().strip().splitlines()[-1]))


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

        build_body(design, comp)
        engrave_logo(design, comp)

        step("finish")
        body = comp.bRepBodies.item(0)
        body.name = "DisplayPlug"
        try:
            app.activeViewport.fit()
        except Exception:
            pass
        msg = ("DisplayPlug created.\n"
               "Head {:.1f} mm, flange {:.1f} mm, total height {:.2f} mm.\n"
               "Print flat on the flange face, logo up, no supports.\n"
               "Insert it from below with the ribs towards the back of the case.".format(
                   prm(design, "plug_head_d") * 10, prm(design, "plug_flange_d") * 10,
                   prm(design, "plug_total_h") * 10))
        if WARNINGS:
            msg += "\n\nWarnings:\n- " + "\n- ".join(WARNINGS)
        ui.messageBox(msg)

    except Exception:
        if ui:
            ui.messageBox("Plug failed at step: {}\n\n{}".format(
                _step[0], traceback.format_exc()))
