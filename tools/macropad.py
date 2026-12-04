#!/usr/bin/env python3
"""Command-line client for the Macropad serial protocol (SPEC.md section 7).

Talks JSON lines over the USB serial port of the pad (needs `pip install pyserial`),
or to the host simulator with `--sim <path to sim_serial>` (no hardware needed).

Examples:
  macropad.py info
  macropad.py list
  macropad.py get vscode-debug > vscode-debug.json
  macropad.py put profiles/media.json
  macropad.py delete my-profile
  macropad.py activate media
  macropad.py settings                          # show
  macropad.py settings os=mac layout=it-mac long_press_ms=800 enc_invert=false
  macropad.py watch                             # print key/encoder events (Ctrl-C to stop)
  macropad.py export backup/                    # all profiles + settings
  macropad.py import backup/
  macropad.py bootloader                        # reboot the pad into UF2 mode
  macropad.py factory-reset

Protocol version: PROTO below must match firmware/src/version.h (kProto).
"""
import argparse
import glob
import json
import os
import subprocess
import sys
import time

PROTO = 14


class LinkError(Exception):
    """Transport or protocol failure."""


class SerialLink:
    """Real device over a USB serial port."""

    def __init__(self, port=None, timeout=3.0):
        try:
            import serial
            from serial.tools import list_ports
        except ImportError:
            raise LinkError("pyserial is required: pip install pyserial")
        if port is None:
            candidates = [p.device for p in list_ports.comports() if p.vid == 0x1209 and p.pid == 0x0001]
            if not candidates:
                raise LinkError("no Macropad found (VID 1209, PID 0001); use --port")
            port = candidates[0]
        self._ser = serial.Serial(port, 115200, timeout=timeout)
        self._ser.dtr = True  # the firmware treats DTR as "web app connected"
        self.port = port

    def send(self, text):
        self._ser.write((text + "\n").encode("utf-8"))

    def readline(self):
        raw = self._ser.readline()
        return raw.decode("utf-8").strip() if raw else None

    def close(self):
        self._ser.close()


class SimLink:
    """The firmware logic compiled for the PC, talking over pipes."""

    def __init__(self, path):
        self._p = subprocess.Popen([path], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)

    def send(self, text):
        self._p.stdin.write(text + "\n")
        self._p.stdin.flush()

    def readline(self):
        line = self._p.stdout.readline()
        return line.strip() if line else None

    def close(self):
        try:
            self._p.stdin.close()
        except Exception:
            pass
        self._p.wait(timeout=2)


class Pad:
    """Request/response helper: matches replies by id and collects events."""

    def __init__(self, link):
        self.link = link
        self._next_id = 1
        self.events = []

    def call(self, cmd, **fields):
        req_id = self._next_id
        self._next_id += 1
        self.link.send(json.dumps({"id": req_id, "cmd": cmd, **fields}, separators=(",", ":")))
        while True:
            line = self.link.readline()
            if line is None:
                raise LinkError("no reply from the pad (timeout)")
            msg = json.loads(line)
            if "evt" in msg:
                self.events.append(msg)
                continue
            if msg.get("id") != req_id:
                continue
            if not msg.get("ok"):
                where = f" at {msg['path']}" if msg.get("path") else ""
                raise LinkError(f"{msg.get('error')}: {msg.get('msg')}{where}")
            return msg

    def info(self, check=True):
        """Device information. With check=True a pad speaking another protocol version is an error;
        `info` and `bootloader` pass check=False so an OLD pad can still be inspected and put into
        update mode (the way out of a version mismatch is to flash the new firmware)."""
        msg = self.call("info")
        if msg["proto"] != PROTO:
            if check:
                raise LinkError(f"protocol mismatch: pad speaks {msg['proto']}, client {PROTO}. "
                                "Update the firmware: python3 tools/macropad.py bootloader, then copy the new .uf2 "
                                "to the RPI-RP2 drive")
            print(f"warning: pad speaks protocol {msg['proto']}, this client {PROTO}: update the firmware",
                  file=sys.stderr)
        return msg


def parse_settings(pairs):
    out = {}
    for pair in pairs:
        key, _, value = pair.partition("=")
        if value.lower() in ("true", "false"):
            out[key] = value.lower() == "true"
        else:
            out[key] = int(value) if value.lstrip("-").isdigit() else value
    return out


def run(args, pad):
    if args.command == "info":
        print(json.dumps(pad.info(), indent=2))
    elif args.command == "list":
        msg = pad.call("list")
        for p in msg["profiles"]:
            mark = "*" if p["id"] == msg["active"] else " "
            print(f"{mark} {p['id']:<24} {p['name']:<16} {p['icon']:<10} {p['color']}")
    elif args.command == "get":
        print(json.dumps(pad.call("get", profile=args.id)["profile"], indent=2))
    elif args.command == "put":
        with open(args.file, encoding="utf-8") as f:
            pad.call("put", profile=json.load(f))
        print("ok")
    elif args.command == "delete":
        pad.call("delete", profile=args.id)
        print("ok")
    elif args.command == "order":
        pad.call("order", ids=args.ids)
        print("ok")
    elif args.command == "activate":
        pad.call("activate", profile=args.id)
        print("ok")
    elif args.command == "settings":
        if args.pairs:
            pad.call("set_settings", settings=parse_settings(args.pairs))
        print(json.dumps(pad.call("get_settings")["settings"], indent=2))
    elif args.command == "watch":
        pad.call("test", on=args.no_hid)
        print("watching events (Ctrl-C to stop)" + ("; HID is disabled" if args.no_hid else ""))
        try:
            while True:
                line = pad.link.readline()
                if line:
                    print(line)
        except KeyboardInterrupt:
            pass
        finally:
            if args.no_hid:
                pad.call("test", on=False)
    elif args.command == "export":
        os.makedirs(args.dir, exist_ok=True)
        for p in pad.call("list")["profiles"]:
            with open(os.path.join(args.dir, p["id"] + ".json"), "w", encoding="utf-8") as f:
                json.dump(pad.call("get", profile=p["id"])["profile"], f, indent=2)
        with open(os.path.join(args.dir, "_order.json"), "w", encoding="utf-8") as f:
            json.dump([p["id"] for p in pad.call("list")["profiles"]], f)
        print(f"exported to {args.dir}")
    elif args.command == "import":
        for path in sorted(glob.glob(os.path.join(args.dir, "*.json"))):
            if os.path.basename(path).startswith("_"):
                continue
            with open(path, encoding="utf-8") as f:
                pad.call("put", profile=json.load(f))
            print("imported", os.path.basename(path))
        order_file = os.path.join(args.dir, "_order.json")
        if os.path.exists(order_file):
            with open(order_file, encoding="utf-8") as f:
                try:
                    pad.call("order", ids=json.load(f))
                except LinkError as e:
                    print("order not applied:", e)
    elif args.command == "bootloader":
        pad.call("bootloader")
        print("the pad is rebooting into UF2 mode (drive RPI-RP2)")
    elif args.command == "factory-reset":
        pad.call("factory_reset")
        print("ok")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="serial port (default: autodetect)")
    ap.add_argument("--sim", help="path to the sim_serial executable instead of real hardware")
    sub = ap.add_subparsers(dest="command", required=True)
    sub.add_parser("info")
    sub.add_parser("list")
    sub.add_parser("get").add_argument("id")
    sub.add_parser("put").add_argument("file")
    sub.add_parser("delete").add_argument("id")
    sub.add_parser("order").add_argument("ids", nargs="+")
    sub.add_parser("activate").add_argument("id")
    sub.add_parser("settings").add_argument("pairs", nargs="*", help="key=value to change")
    w = sub.add_parser("watch")
    w.add_argument("--no-hid", action="store_true", help="do not send keys to the PC while watching")
    sub.add_parser("export").add_argument("dir")
    sub.add_parser("import").add_argument("dir")
    sub.add_parser("bootloader")
    sub.add_parser("factory-reset")
    args = ap.parse_args(argv)

    try:
        link = SimLink(args.sim) if args.sim else SerialLink(args.port)
        pad = Pad(link)
        pad.info(check=args.command not in ("info", "bootloader"))  # also checks the protocol version
        run(args, pad)
        link.close()
    except LinkError as e:
        print("error:", e, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
