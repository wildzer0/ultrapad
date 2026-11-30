#!/usr/bin/env python3
"""Tests for tools/autoswitch.py: rule matching, the rules file check and the loop against the
simulated pad (no hardware, no real window system: the active window is faked).

  python3 tools/test_autoswitch.py <path to sim_serial>      (CTest passes it)
"""
import sys

import autoswitch
import macropad

failures = 0


def check(condition, label):
    global failures
    print(("ok   " if condition else "FAIL ") + label)
    if not condition:
        failures += 1


RULES = [
    {"app": "^Code$", "profile": "vscode-debug"},
    {"app": "chrome|firefox", "profile": "browser"},
    {"app": "Terminal", "title": "ssh", "profile": "terminal"},
    {"title": "Zoom Meeting", "profile": "media"},
]


def test_matching():
    match = autoswitch.match_profile
    check(match(RULES, "Code") == "vscode-debug", "exact app")
    check(match(RULES, "Code Helper") is None, "anchored rule does not match a longer name")
    check(match(RULES, "Google Chrome") == "browser", "case-insensitive search")
    check(match(RULES, "Terminal", "ssh pi@host") == "terminal", "app and title both match")
    check(match(RULES, "Terminal", "bash") is None, "title must match too")
    check(match(RULES, "zoom.us", "Zoom Meeting") == "media", "title-only rule")
    check(match(RULES, "Finder", "", "windows") == "windows", "default when nothing matches")


def test_rules_check():
    ok = {"rules": RULES, "default": "media"}
    autoswitch.check_rules(ok)
    for bad, label in (({"rules": [{"profile": "x"}]}, "rule without app/title"),
                       ({"rules": [{"app": "("}]}, "rule without profile"),
                       ({"rules": [{"app": "(", "profile": "x"}]}, "bad regular expression"),
                       ([], "not an object")):
        try:
            autoswitch.check_rules(bad)
            check(False, "rejects: " + label)
        except ValueError:
            check(True, "rejects: " + label)


def test_loop_against_the_simulator(sim_path):
    windows = iter([("Code", ""), ("Code", ""), ("Google Chrome", ""), ("Finder", ""), ("Finder", "")])
    logs = []
    links = []

    def factory():
        link = macropad.SimLink(sim_path)
        links.append(link)
        return link

    rules = [{"app": "^Code$", "profile": "editing"}, {"app": "chrome", "profile": "media"}]
    autoswitch.run({"rules": rules, "default": None}, factory, dry_run=False, interval=0, log=logs.append,
                   sleep=lambda _: None, get_window=lambda: next(windows), max_loops=5)
    check([l for l in logs if "->" in l] == ["Code -> editing", "Google Chrome -> media"],
          "activates only when the wanted profile changes: " + str(logs))
    # The simulated pad (same process, still open) must now have the last profile active.
    pad = macropad.Pad(links[0])
    check(pad.call("list")["active"] == "media", "the pad really switched to the last matching profile")
    check(len(links) == 1, "one connection is reused for every switch")
    for link in links:
        link.close()


def test_missing_profile_is_reported_once(sim_path):
    logs = []
    links = []

    def factory():
        links.append(macropad.SimLink(sim_path))
        return links[-1]

    autoswitch.run({"rules": [{"app": "Code", "profile": "does-not-exist"}]}, factory, dry_run=False, interval=0,
                   log=logs.append, sleep=lambda _: None, get_window=lambda: ("Code", ""), max_loops=4)
    check(sum("no profile" in l for l in logs) == 1, "a profile the pad does not have is reported once, not every second")
    for link in links:
        link.close()


def test_dry_run_never_opens_the_pad():
    opened = []
    autoswitch.run({"rules": RULES}, lambda: opened.append(1), dry_run=True, interval=0, log=lambda _: None,
                   sleep=lambda _: None, get_window=lambda: ("Code", ""), max_loops=3)
    check(opened == [], "dry run does not open the serial port")


def test_unreadable_window_is_survived():
    calls = []

    def broken():
        calls.append(1)
        raise RuntimeError("no display")

    logs = []
    autoswitch.run({"rules": RULES}, lambda: None, dry_run=True, interval=0, log=logs.append, sleep=lambda _: None,
                   get_window=broken, max_loops=2)
    check(len(calls) == 2 and "no display" in logs[0], "keeps going when the window cannot be read")


def main():
    test_matching()
    test_rules_check()
    test_dry_run_never_opens_the_pad()
    test_unreadable_window_is_survived()
    if len(sys.argv) > 1:
        test_loop_against_the_simulator(sys.argv[1])
        test_missing_profile_is_reported_once(sys.argv[1])
    print("failures:", failures)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
