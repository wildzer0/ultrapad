#!/usr/bin/env python3
"""Optional helper: switch the pad's profile automatically to match the app in front.

The pad and the web app need nothing installed on the computer; this is a small separate script for
whoever wants the automatic switch. It watches the frontmost app and, when a rule matches, sends
`activate` to the pad over the USB serial port (same protocol as tools/macropad.py).

  python3 tools/autoswitch.py --print-active          # which name do I write in the rules?
  python3 tools/autoswitch.py                         # run with ~/.config/macropad/autoswitch.json
  python3 tools/autoswitch.py --rules my-rules.json   # another rules file
  python3 tools/autoswitch.py --dry-run               # show what it would do, never touch the pad

Rules file (see tools/autoswitch.example.json):
  {"rules": [{"app": "Code", "profile": "vscode-debug"},
             {"app": "chrome|firefox|safari", "profile": "browser"},
             {"app": "Terminal", "title": "ssh", "profile": "terminal"}],
   "default": "media"}
`app` and `title` are case-insensitive regular expressions searched in the app name / window title;
the first rule that matches wins; `default` (optional) is used when none does.

The serial port can be open in ONE program at a time: stop this script (Ctrl+C) before connecting the
web app, and start it again afterwards. Works on macOS, Windows and Linux with X11 (needs `xdotool`;
Wayland does not let other programs see the active window).
"""
import argparse
import json
import os
import re
import subprocess
import sys
import time

import macropad


def match_profile(rules, app_name, title="", default=None):
    """Id of the profile for this app/window, or `default`. First matching rule wins."""
    for rule in rules:
        app_pattern = rule.get("app")
        title_pattern = rule.get("title")
        if app_pattern is None and title_pattern is None:
            continue
        if app_pattern is not None and not re.search(app_pattern, app_name or "", re.IGNORECASE):
            continue
        if title_pattern is not None and not re.search(title_pattern, title or "", re.IGNORECASE):
            continue
        return rule["profile"]
    return default


def check_rules(config):
    """Raise ValueError with a readable message if the rules file is malformed."""
    if not isinstance(config, dict) or not isinstance(config.get("rules", []), list):
        raise ValueError('the file must be {"rules": [...], "default": "..."}')
    for index, rule in enumerate(config.get("rules", []), 1):
        if not isinstance(rule, dict) or "profile" not in rule or ("app" not in rule and "title" not in rule):
            raise ValueError(f'rule {index}: needs "profile" and "app" and/or "title"')
        for key in ("app", "title"):
            if key in rule:
                try:
                    re.compile(rule[key])
                except re.error as error:
                    raise ValueError(f'rule {index}: bad regular expression in "{key}": {error}')


# ---- Active window, per operating system ------------------------------------------------------


def active_window_macos():
    script = ('tell application "System Events"\n'
              'set frontApp to first application process whose frontmost is true\n'
              'set appName to name of frontApp\n'
              'try\n set winTitle to name of front window of frontApp\n on error\n set winTitle to ""\n end try\n'
              'return appName & "\\n" & winTitle\nend tell')
    out = subprocess.run(["osascript", "-e", script], capture_output=True, text=True, timeout=3)
    if out.returncode != 0:
        raise RuntimeError(out.stderr.strip() or "osascript failed (System Settings > Privacy > Automation)")
    name, _, title = out.stdout.partition("\n")
    return name.strip(), title.strip()


def active_window_windows():
    import ctypes
    from ctypes import wintypes
    user32, kernel32 = ctypes.windll.user32, ctypes.windll.kernel32
    hwnd = user32.GetForegroundWindow()
    if not hwnd:
        return "", ""
    length = user32.GetWindowTextLengthW(hwnd)
    buf = ctypes.create_unicode_buffer(length + 1)
    user32.GetWindowTextW(hwnd, buf, length + 1)
    pid = wintypes.DWORD()
    user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
    handle = kernel32.OpenProcess(0x1000, False, pid.value)  # PROCESS_QUERY_LIMITED_INFORMATION
    name = ""
    if handle:
        size = wintypes.DWORD(1024)
        path = ctypes.create_unicode_buffer(1024)
        if kernel32.QueryFullProcessImageNameW(handle, 0, path, ctypes.byref(size)):
            name = os.path.basename(path.value)
        kernel32.CloseHandle(handle)
    return name, buf.value


def active_window_linux():
    def run(*cmd):
        return subprocess.run(cmd, capture_output=True, text=True, timeout=3).stdout.strip()
    try:
        window = run("xdotool", "getactivewindow")
    except FileNotFoundError:
        raise RuntimeError("xdotool is not installed (sudo apt install xdotool); Wayland is not supported")
    if not window:
        return "", ""
    title = run("xdotool", "getwindowname", window)
    pid = run("xdotool", "getwindowpid", window)
    name = ""
    if pid.isdigit():
        try:
            name = open(f"/proc/{pid}/comm").read().strip()
        except OSError:
            pass
    return name, title


def active_window():
    """(app name, window title) of the frontmost window on this computer."""
    if sys.platform == "darwin":
        return active_window_macos()
    if sys.platform.startswith("win"):
        return active_window_windows()
    return active_window_linux()


# ---- Main loop --------------------------------------------------------------------------------


def run(config, link_factory, dry_run, interval, log=print, sleep=time.sleep, get_window=active_window, max_loops=None):
    """Poll the active app and activate the matching profile. `max_loops` is for tests."""
    pad = None
    last_wanted = None
    loops = 0
    while max_loops is None or loops < max_loops:
        loops += 1
        try:
            app_name, title = get_window()
        except Exception as error:
            log(f"cannot read the active window: {error}")
            sleep(interval)
            continue
        wanted = match_profile(config.get("rules", []), app_name, title, config.get("default"))
        if wanted and wanted != last_wanted:
            log(f"{app_name or '?'} -> {wanted}")
            if not dry_run:
                try:
                    if pad is None:
                        pad = macropad.Pad(link_factory())
                        pad.info()  # checks the protocol version
                    pad.call("activate", profile=wanted)
                    last_wanted = wanted
                except macropad.LinkError as error:
                    if str(error).startswith("not_found"):
                        log(f"the pad has no profile '{wanted}' (import it with the web app): rule ignored until the app changes")
                        last_wanted = wanted  # a missing profile will not appear by asking again every second
                    else:
                        log(f"pad: {error}")
                        pad = None  # unplugged or busy (is the web app connected?): try again next time
            else:
                last_wanted = wanted
        sleep(interval)


def main():
    parser = argparse.ArgumentParser(description="Switch the Macropad profile by frontmost app")
    parser.add_argument("--rules", default=os.path.expanduser("~/.config/macropad/autoswitch.json"))
    parser.add_argument("--port", help="serial port (default: find the Macropad)")
    parser.add_argument("--interval", type=float, default=1.0, help="seconds between checks")
    parser.add_argument("--dry-run", action="store_true", help="only print what would be activated")
    parser.add_argument("--print-active", action="store_true", help="print the active app name and window title, then exit")
    args = parser.parse_args()

    if args.print_active:
        print("Switch to the app you want within 3 seconds...")
        time.sleep(3)
        name, title = active_window()
        print(f"app:   {name}\ntitle: {title}")
        return 0
    try:
        config = json.load(open(args.rules, encoding="utf-8"))
        check_rules(config)
    except (OSError, ValueError) as error:
        print(f"rules file {args.rules}: {error}", file=sys.stderr)
        return 2
    print(f"watching the active app ({len(config.get('rules', []))} rules); Ctrl+C to stop")
    try:
        run(config, lambda: macropad.SerialLink(args.port), args.dry_run, args.interval)
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
