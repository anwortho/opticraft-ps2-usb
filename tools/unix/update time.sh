#!/usr/bin/env bash
#
# Repair file timestamps that sit ahead of the wall clock (linux).
# Mirrors tools/update time.bat.
#
# Ninja regenerates build.ninja whenever one of its CMake inputs
# (CMakeLists.txt, cmake/*.cmake, the toolchain file) is newer than build.ninja
# itself. When a bulk copy or an archive extraction stamps the tree with times
# ahead of the wall clock, CMake keeps reconfiguring and the build spins forever.
# Restamping the offending files to the current time breaks the loop.
#
# Only files dated in the future are restamped, so a run on a healthy tree changes
# nothing and does not force a full rebuild. Pass "all" for the old unconditional
# behaviour.
#
# Usage:
#   update time.sh        restamp the files dated in the future
#   update time.sh all    restamp every file in the tree
#
# .git is never touched: git keeps its own stat cache in there and restamping it
# only makes the next git command re-read the whole index.
#
set -e
cd "$(dirname "$0")/.."

MODE="${1:-}"

now=$(date +%s)
limit=$((now - 2))

all_mode=0
if [ "${MODE,,}" = "all" ]; then all_mode=1; fi

fixed=0
failed=0
stale=0

while IFS= read -r f; do
    [ -n "$f" ] || continue
    if [ "$all_mode" = "1" ]; then
        target=1
    else
        mtime=$(date -r "$f" +%s 2>/dev/null || echo 0)
        [ "$mtime" -gt "$limit" ] || continue
        target=1
    fi
    if touch -- "$f" 2>/dev/null; then
        fixed=$((fixed + 1))
    else
        failed=$((failed + 1))
    fi
    case "$f" in
        */build/*) stale=$((stale + 1)) ;;
    esac
done < <(find . -path './.git' -prune -o -type f -print)

if [ "$fixed" -eq 0 ]; then
    echo "Timestamps are sane; nothing to restamp."
    exit 0
fi

echo "Restamped $fixed file(s) to $(date '+%Y-%m-%d %H:%M:%S')."
if [ "$failed" -gt 0 ]; then
    echo "WARNING: $failed file(s) could not be restamped (read-only or locked)."
fi
if [ "$stale" -gt 0 ]; then
    echo
    echo "WARNING: $stale of them live under build/, so incremental state there is"
    echo "         unreliable. Reconfigure from scratch, e.g. build wii.sh clean game."
fi
