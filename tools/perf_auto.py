#!/usr/bin/env python3
"""Apply one tuning patch, rebuild, sweep, compare, keep or revert.

Usage:
  python3 tools/perf_auto.py NAME BASELINE_CSV FILE=OLD=NEW [FILE=OLD=NEW ...]

Example:
  python3 tools/perf_auto.py buildbudget /tmp/opencode/perf-baseline-drain.csv \
    'src/ps2/tuning/Ps2MeshTuning.h=#define PS2_CHUNK_BUILD_BUDGET_MS 6=#define PS2_CHUNK_BUILD_BUDGET_MS 10'
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "ps2-perf"
ENV = os.environ.copy()
ENV.update({
    "PS2DEV": "/home/user/toolchain/ps2dev/ps2dev",
    "PS2SDK": "/home/user/toolchain/ps2dev/ps2dev/ps2sdk",
    "PATH": "/home/user/toolchain/ps2dev/ps2dev/ee/bin:/home/user/toolchain/ps2dev/ps2dev/bin:" + ENV.get("PATH", ""),
})


def run(args, **kwargs):
    print("+", " ".join(args), flush=True)
    return subprocess.run(args, cwd=ROOT, env=ENV, check=True, **kwargs)


def main():
    name, baseline, *patches = sys.argv[1:]
    backups = []
    try:
        for index, spec in enumerate(patches):
            filename, old, new = spec.split("=", 2)
            path = ROOT / filename
            text = path.read_text()
            if old not in text:
                raise SystemExit(f"pattern not found in {filename}: {old!r}")
            backup = Path(f"/tmp/opencode/perf-auto-{name}-{index}-{path.name}.bak")
            shutil.copy2(path, backup)
            backups.append((path, backup))
            path.write_text(text.replace(old, new))

        run(["ninja", "-C", str(BUILD), "-j4"])
        out = Path(f"/tmp/opencode/perf-{name}.csv")
        run(["python3", "tools/perf_sweep.py", "--elf", "bin/ps2/OptiCraft.elf", "--out", str(out)])
        result = subprocess.run(
            ["python3", "tools/perf_compare.py", str(baseline), str(out)],
            cwd=ROOT, text=True, capture_output=True,
        )
        print(result.stdout)
        if result.returncode == 0:
            print(f"KEEP {name}: changes applied")
            return 0
        print(f"REVERT {name}: gate failed")
        for path, backup in backups:
            shutil.copy2(backup, path)
        run(["ninja", "-C", str(BUILD), "-j4"])
        return 1
    except Exception as exc:
        print(f"ERROR {name}: {exc}; reverting", flush=True)
        for path, backup in backups:
            shutil.copy2(backup, path)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
