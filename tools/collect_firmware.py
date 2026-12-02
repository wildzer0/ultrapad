#!/usr/bin/env python3
"""Collect the last N GitHub releases' firmware (.uf2) next to the web app, so it can offer them to flash.

Run by .github/workflows/pages.yml before the web app is built (needs the `gh` CLI and GH_TOKEN).
Writes <out>/<tag>.uf2 for each release and <out>/index.json, newest first:
  [{"tag": "v1.1", "name": "UltraPad 1.1", "date": "2026-12-02", "file": "v1.1.uf2", "bytes": 123456}]
Releases without a macropad-*.uf2 file, drafts and pre-releases are skipped.

Usage: tools/collect_firmware.py [--out webapp/public/firmware] [--count 5]
"""
import argparse
import glob
import json
import os
import shutil
import subprocess
import tempfile


def gh(*args):
    return subprocess.run(["gh", *args], check=True, capture_output=True, text=True).stdout


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default="webapp/public/firmware")
    parser.add_argument("--count", type=int, default=5)
    args = parser.parse_args()

    releases = json.loads(gh("release", "list", "--limit", "30", "--json",
                             "tagName,name,publishedAt,isDraft,isPrerelease"))
    os.makedirs(args.out, exist_ok=True)
    index = []
    for release in releases:
        if len(index) >= args.count:
            break
        if release["isDraft"] or release["isPrerelease"]:
            continue
        tag = release["tagName"]
        with tempfile.TemporaryDirectory() as work:
            try:
                gh("release", "download", tag, "--pattern", "macropad-*.uf2", "--dir", work)
            except subprocess.CalledProcessError:
                continue
            found = glob.glob(os.path.join(work, "macropad-*.uf2"))
            if not found:
                continue
            target = f"{tag}.uf2"
            shutil.copy(found[0], os.path.join(args.out, target))
        index.append({"tag": tag, "name": release["name"] or tag, "date": release["publishedAt"][:10],
                      "file": target, "bytes": os.path.getsize(os.path.join(args.out, target))})
    with open(os.path.join(args.out, "index.json"), "w") as handle:
        json.dump(index, handle, indent=1)
    print(f"{len(index)} firmware release(s) collected in {args.out}")


if __name__ == "__main__":
    main()
