#!/usr/bin/env python3
"""Automatic PS2 perf sweep: build dir ELF -> headless PCSX2 -> CSV.

Everything is driven by the in-game harness: it booby-traps the boot into the
read-only tutorial world, skips the save prompt, uncaps FPS and sweeps the
view-distance ladder. This script just waits for [PERF] sweep done and parses
the result.
"""
import argparse
import csv
import os
import re
import shutil
import subprocess
import time
from pathlib import Path

DEFAULT_ASSETS = Path("/home/user/Descargas/OptiCraft y Homebrew/Builds y Versiones/OptiCraft Heritage PS2 101.2")
TEST = Path("/tmp/opencode/ps2-perf-auto")
DATAPATH = Path("/tmp/opencode/pcsx2-headless")
FIELDS = [
    "phase", "rung", "fine", "frames", "elapsed_ms", "fps", "mean_ms",
    "p50_ms", "p95_ms", "p99_ms", "min_ms", "max_ms", "tick_ms", "render_ms",
    "other_ms", "draws", "prims", "native", "sprites", "heap_used_kb", "heap_free_kb",
]


def setup(elf, assets):
    TEST.mkdir(parents=True, exist_ok=True)
    (TEST / "data").mkdir(exist_ok=True)
    shutil.copy2(elf, TEST / "OptiCraftPerf.elf")
    for name in ("assets.pak", "newfeatures.pak", "newfeatures_blocks.txt",
                 "newfeatures_items.txt", "skins", "texturepacks", "impworlds"):
        src, dst = assets / name, TEST / name
        if src.exists() and not dst.exists():
            dst.symlink_to(src)
    irx = TEST / "data" / "irx"
    if not irx.exists() and (assets / "data" / "irx").exists():
        irx.symlink_to(assets / "data" / "irx")
    (TEST / "debug.log").unlink(missing_ok=True)


def start_xvfb():
    try:
        subprocess.run(["xdpyinfo"], env={**os.environ, "DISPLAY": ":99"},
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=2)
        return
    except Exception:
        pass
    subprocess.Popen([
        "Xvfb", ":99", "-screen", "0", "1280x800x24", "-ac",
        "+extension", "GLX", "+render", "-noreset",
    ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def launch():
    env = os.environ.copy()
    env.update({"DISPLAY": ":99", "QT_QPA_PLATFORM": "xcb",
                "SDL_VIDEODRIVER": "x11", "LIBGL_ALWAYS_SOFTWARE": "1"})
    env.pop("WAYLAND_DISPLAY", None)
    log = open("/tmp/opencode/perf-sweep-pcsx2.log", "w")
    return subprocess.Popen(
        ["pcsx2-qt", "-datapath", str(DATAPATH), "-fullscreen", "-fastboot",
         str(TEST / "OptiCraftPerf.elf")],
        cwd=TEST, env=env, stdout=log, stderr=subprocess.STDOUT,
    )


def text():
    try:
        return (TEST / "debug.log").read_bytes().decode("utf-8", "ignore")
    except OSError:
        return ""


def wait_done(proc, timeout):
    end = time.time() + timeout
    while time.time() < end:
        if proc.poll() is not None:
            break
        if "[PERF] sweep done" in text():
            return True
        time.sleep(1)
    proc.terminate()
    try:
        proc.wait(5)
    except subprocess.TimeoutExpired:
        proc.kill()
    return False


def num(value):
    value = value.strip()
    for suffix in ("ms", "KB", "MB", "%"):
        if value.endswith(suffix):
            value = value[: -len(suffix)]
    try:
        return float(value)
    except ValueError:
        return value


def parse():
    rows = []
    for line in text().splitlines():
        if "[PERF] phase=" not in line:
            continue
        raw = {}
        for match in re.finditer(r"([A-Za-z][A-Za-z0-9_]*)=([^ ]+)", line):
            raw[match.group(1)] = num(match.group(2))
        row = {
            "phase": raw.get("phase", ""),
            "rung": int(raw.get("rung", 0)),
            "fine": int(raw.get("fine", 0)),
            "frames": int(raw.get("frames", 0)),
            "elapsed_ms": raw.get("elapsed", 0),
            "fps": raw.get("fps", 0),
            "mean_ms": raw.get("mean", 0),
            "p50_ms": raw.get("p50", 0),
            "p95_ms": raw.get("p95", 0),
            "p99_ms": raw.get("p99", 0),
            "min_ms": raw.get("min", 0),
            "max_ms": raw.get("max", 0),
            "tick_ms": raw.get("tick", 0),
            "render_ms": raw.get("render", 0),
            "other_ms": raw.get("other", 0),
            "draws": raw.get("draws", 0),
            "prims": raw.get("prims", 0),
            "native": raw.get("native", 0),
            "sprites": raw.get("sprites", 0),
            "heap_used_kb": raw.get("heapUsed", 0),
            "heap_free_kb": raw.get("heapFree", 0),
        }
        if row["phase"]:
            rows.append(row)
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--assets", default=str(DEFAULT_ASSETS))
    ap.add_argument("--timeout", type=int, default=300)
    args = ap.parse_args()

    start_xvfb()
    setup(Path(args.elf), Path(args.assets))
    proc = launch()
    done = wait_done(proc, args.timeout)

    rows = parse()
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    with open(args.out, "w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=FIELDS)
        writer.writeheader()
        writer.writerows(rows)

    print(f"sweep_done={done} rows={len(rows)} out={args.out}")
    for phase in ("load", "steady"):
        line = [f"{phase}:"]
        for row in rows:
            if row["phase"] == phase:
                line.append(f"r{row['rung']}={row['fps']:.1f}fps/p95={row['p95_ms']:.1f}ms")
        print(" ".join(line))


if __name__ == "__main__":
    main()
