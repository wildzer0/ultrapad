#!/usr/bin/env python3
"""Check the contract between the LVGL Pro project (ui/) and the firmware (firmware/src/ui/screens.cpp).

The firmware fills the widgets of the screens designed in the editor by NAME (ui/README.md, "Widget names").
This script fails when
  - a screen the firmware creates is missing in ui/ (XML or generated C),
  - a widget the firmware looks for has no `name` in the XML, or is not in the generated C (forgot to Generate?),
  - the firmware looks for a name that is not declared in REQUIRED below (keep the table up to date).

Usage: check_ui_names.py [repo_root]
"""
import pathlib
import re
import sys

# screen (XML file name, no extension) -> names of the widgets the firmware fills in
HOME_NAMES = ["home_ring", "home_dot", "home_test", "timer_arc_indicator", "home_timer_time", "home_toast",
              "home_toast_text"]
CELL_NAMES = ["cell_number", "cell_extras", "cell_label", "cell_icon_slot", "cell_label_small"]  # inside components/key_cell.xml
INDEXED = lambda prefix, count: [f"{prefix}{index}" for index in range(count)]  # noqa: E731
REQUIRED = {
    "screen_selector": ["selector_ring", "selector_orbit", "icon_slot", "selector_name", "selector_hint"],
    "screen_menu": ["menu_ring"] + INDEXED("menu_item_", 5),
    "screen_settings": ["settings_ring"] + INDEXED("settings_row_", 5),
    "screen_map": ["map_ring", "map_knob_label"] + INDEXED("map_key_", 9) + CELL_NAMES,
    "screen_map_fn": ["map_knob_label"] + INDEXED("map_key_", 9) + CELL_NAMES,
    "screen_stats": ["stats_ring", "stats_title", "row_label", "row_value"] + INDEXED("stats_row_", 5) + INDEXED("stats_dot_", 3),
    "screen_stats_keys": ["stats_ring", "stats_title", "heat_label"] + INDEXED("heat_cell_", 9) + INDEXED("stats_dot_", 3),
    "screen_timer": ["timer_caption", "timer_time", "timer_hint1", "timer_hint2", "timer_arc_indicator"],
    "screen_home": HOME_NAMES + ["icon_slot", "home_name", "home_enc_label", "home_dots"],
    # The peek (the map shown over Home while the knob is held). screen_home_name / screen_home_icon are no longer
    # used by the firmware (one Home only): delete them in the editor.
    "screen_home_map": HOME_NAMES + ["peek_title", "map_knob_label"] + INDEXED("map_key_", 9) + CELL_NAMES,
    "screen_release_preview": ["preview_ring", "preview_title", "preview_action"],
    "screen_release_cancelled": ["preview_title"],
    "screen_test": ["test_line1", "test_line2"],
    "screen_test_idle": [],
    "screen_standby": ["standby_ring", "standby_text"] + [f"standby_key_{index}" for index in range(9)],
    "screen_standby_icon": ["standby_ring", "icon_slot"],
    "screen_standby_text": ["standby_ring", "standby_text"],
}


def main() -> int:
    root = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent
    ui, screens_cpp = root / "ui", root / "firmware/src/ui/screens.cpp"
    errors = []

    for screen, names in REQUIRED.items():
        xml_path, c_path = ui / "screens" / f"{screen}.xml", ui / "screens" / f"{screen}_gen.c"
        if not xml_path.exists():
            errors.append(f"{xml_path.relative_to(root)}: missing")
            continue
        if not c_path.exists():
            errors.append(f"{c_path.relative_to(root)}: missing (open the project in LVGL Pro and Generate)")
            continue
        # A name may also come from a component used by the screen (e.g. home_overlay): look in all of them.
        xml = xml_path.read_text() + "".join(p.read_text() for p in (ui / "components").glob("*.xml"))
        generated = c_path.read_text() + "".join(p.read_text() for p in (ui / "components").glob("*_gen.c"))
        if f"{screen}_create" not in generated:
            errors.append(f"{c_path.relative_to(root)}: no {screen}_create()")
        for name in names:
            if not re.search(rf'\bname="{re.escape(name)}"', xml):
                errors.append(f"{xml_path.relative_to(root)}: widget name=\"{name}\" not found")
            elif f'"{name}"' not in generated:
                errors.append(f"{c_path.relative_to(root)}: \"{name}\" not in the generated code (Generate again)")

    # The XML must have one row per menu entry / stats row / page, as many as the firmware counts.
    header = (root / "firmware/src/app/ui_snapshot.h").read_text()
    for constant, prefix in (("kMenuItems", "menu_item_"), ("kStatsRows", "stats_row_"), ("kStatsPages", "stats_dot_")):
        match = re.search(rf"{constant}\s*=\s*(\d+)", header)
        count = int(match.group(1)) if match else 0
        required = set(REQUIRED["screen_menu" if prefix == "menu_item_" else "screen_stats"])
        missing = [f"{prefix}{index}" for index in range(count) if f"{prefix}{index}" not in required]
        if missing:
            errors.append(f"{constant} = {count} in ui_snapshot.h: add {', '.join(missing)} to the XML and to REQUIRED")

    # Names used by the firmware must be declared above.
    declared = {name for names in REQUIRED.values() for name in names}
    code = screens_cpp.read_text()
    used = set(re.findall(r'(?:named|fit_named|set_bg|set_border|set_hidden|set_text_color)\(\s*\w+,\s*"(\w+)"', code))
    for prefix in re.findall(r'snprintf\(\s*name,\s*sizeof\(name\),\s*"(\w+?)%d"', code):
        used |= {f"{prefix}0"}
    for prefix in re.findall(r'named_indexed\(\s*\w+,\s*"(\w+?)%d"', code):
        used |= {f"{prefix}0"}
    for name in sorted(used - declared):
        errors.append(f"screens.cpp uses the widget name \"{name}\", not declared in REQUIRED")

    for error in errors:
        print("ERROR:", error, file=sys.stderr)
    if not errors:
        print(f"ui names ok: {sum(len(names) for names in REQUIRED.values())} widgets in {len(REQUIRED)} screens")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
