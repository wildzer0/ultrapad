#!/usr/bin/env python3
"""Tests tools/macropad.py against the host simulator (no hardware).

Usage: test_client_sim.py <path to sim_serial>
"""
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import macropad  # noqa: E402

failures = 0


def check(cond, what):
    global failures
    if not cond:
        failures += 1
        print("FAIL:", what)


def main():
    sim = sys.argv[1]
    pad = macropad.Pad(macropad.SimLink(sim))

    info = pad.info()
    check(info["proto"] == macropad.PROTO, "protocol version")
    check(info["profiles"] >= 5, "default profiles installed")

    listing = pad.call("list")
    ids = [p["id"] for p in listing["profiles"]]
    check("vscode-debug" in ids, "vscode-debug listed")

    profile = pad.call("get", profile="media")["profile"]
    profile["id"] = "copy"
    profile["name"] = "Copy"
    pad.call("put", profile=profile)
    check("copy" in [p["id"] for p in pad.call("list")["profiles"]], "put creates a profile")

    profile["keys"] = profile["keys"][:3]
    try:
        pad.call("put", profile=profile)
        check(False, "invalid profile must be rejected")
    except macropad.LinkError as e:
        check("keys" in str(e), "error mentions the field path")

    order = [p["id"] for p in pad.call("list")["profiles"]][::-1]
    pad.call("order", ids=order)
    check([p["id"] for p in pad.call("list")["profiles"]] == order, "order is applied")

    pad.call("set_settings", settings={"os": "mac", "brightness": 55})
    s = pad.call("get_settings")["settings"]
    check(s["os"] == "mac" and s["brightness"] == 55, "settings round trip")

    pad.call("activate", profile="copy")
    check(pad.call("list")["active"] == "copy", "activate")

    # Events: the simulator marks the pad as connected.
    pad.link.send("!key 3 down")
    pad.link.send("!key 3 up")
    pad.link.send("!enc 1")
    got = [pad.link.readline() for _ in range(3)]
    kinds = [json.loads(g)["evt"] for g in got]
    check(kinds == ["key", "key", "enc"], f"events seen: {kinds}")

    with tempfile.TemporaryDirectory() as tmp:
        args = macropad.argparse.Namespace(command="export", dir=tmp)
        macropad.run(args, pad)
        check(os.path.exists(os.path.join(tmp, "copy.json")), "export writes profile files")
        macropad.run(macropad.argparse.Namespace(command="delete", id="copy"), pad)
        macropad.run(macropad.argparse.Namespace(command="import", dir=tmp), pad)
        check("copy" in [p["id"] for p in pad.call("list")["profiles"]], "import restores a deleted profile")

    pad.call("factory_reset")
    check("copy" not in [p["id"] for p in pad.call("list")["profiles"]], "factory reset removes custom profiles")

    pad.call("bootloader")
    check(pad.link.readline() is not None, "bootloader acknowledged")

    print("OK" if failures == 0 else f"{failures} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
