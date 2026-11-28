#!/usr/bin/env bash
# ============================================================================
# _run_pch_speed_ubuntu.sh -- cold-build A/B timer for the layered PCH (S440).
#
# Runs on the Ubuntu VM, from /mnt/hgfs/VamlPOC (the VMware shared folder).
# Configures the clang-debug preset twice into the SAME build dir, toggling
# VAML_ENABLE_PCH, does a --clean-first build of each, and reports the delta.
#
# Why same build dir: the preset pins binaryDir, so reconfiguring in place is
# the only way to flip a cache option without duplicating the preset's logic.
# --clean-first guarantees both numbers are cold.
#
# WARNING: do NOT use -Winvalid-pch for the engagement check. Clang does not
# implement it, and GCC ignores a rejected PCH silently. We grep the verbose
# build log for 'cmake_pch.hxx' instead -- that is the positive signal that the
# force-include actually reached the compiler.
#
# Usage:
#   bash _run_pch_speed_ubuntu.sh
#   JOBS=4 bash _run_pch_speed_ubuntu.sh
#   KEEP=1 bash _run_pch_speed_ubuntu.sh       # keep logs, skip cleanup
#   BUILD_TYPE=Release bash _run_pch_speed_ubuntu.sh
# ============================================================================
set -euo pipefail

cd "$(dirname "$0")"

JOBS="${JOBS:-2}"
KEEP="${KEEP:-0}"
BUILD_TYPE="${BUILD_TYPE:-Debug}"
PRESET="clang-debug"
OUT="/tmp/pch_speed"
mkdir -p "$OUT"

echo "=============================================================="
echo " VAML layered-PCH cold-build A/B"
echo " preset=$PRESET  build_type=$BUILD_TYPE  jobs=$JOBS"
echo " pwd=$(pwd)"
echo "=============================================================="

# Ensure the preset is configured at least once so the build dir exists.
cmake --preset "$PRESET" -DCMAKE_BUILD_TYPE="$BUILD_TYPE" >/dev/null

# time_build <on|off> <logfile> -- prints elapsed seconds to stdout.
time_build() {
    local mode="$1" log="$2"
    local enable="OFF"
    [ "$mode" = "on" ] && enable="ON"

    cmake --preset "$PRESET" \
          -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
          -DVAML_ENABLE_PCH="$enable" >/dev/null

    local t0 t1
    t0=$(date +%s%N)
    # --clean-first => cold every time. --verbose => capture the force-include
    # lines so we can prove the PCH engaged instead of trusting the clock.
    cmake --build --preset "$PRESET" --clean-first --verbose -j "$JOBS" \
          >"$log" 2>&1
    t1=$(date +%s%N)

    echo "$(( (t1 - t0) / 1000000 ))"   # milliseconds
}

echo
echo "--- build 1/2: PCH OFF (baseline) ---------------------------------"
OFF_MS=$(time_build off "$OUT/off.log")
echo "    PCH off: $((OFF_MS / 1000)).$(( (OFF_MS % 1000) / 100 ))s"

echo
echo "--- build 2/2: PCH ON (layered) -----------------------------------"
ON_MS=$(time_build on "$OUT/on.log")
echo "    PCH on : $((ON_MS / 1000)).$(( (ON_MS % 1000) / 100 ))s"

# --- engagement check: did the PCH actually reach the compiler? -------------
ENGAGED=$(grep -c 'cmake_pch\.hxx' "$OUT/on.log" || true)
HEADERS=$(grep -c 'x c++-header' "$OUT/on.log" || true)
TIERS=$(grep -o 'VAML PCH: [a-z0-9-]*' "$OUT/on.log" 2>/dev/null | sort -u | wc -l || true)

DELTA_MS=$(( OFF_MS - ON_MS ))
if [ "$OFF_MS" -gt 0 ]; then
    PCT=$(( DELTA_MS * 100 / OFF_MS ))
else
    PCT=0
fi

echo
echo "=============================================================="
echo " RESULT"
echo "   PCH off build : $((OFF_MS / 1000)) s"
echo "   PCH on  build : $((ON_MS / 1000)) s"
if [ "$DELTA_MS" -ge 0 ]; then
    echo "   => PCH saved $((DELTA_MS / 1000)) s  (${PCT}% faster cold build)"
else
    echo "   => PCH COST $(( -DELTA_MS / 1000)) s  (slower -- investigate)"
fi
echo
echo "   lines referencing cmake_pch.hxx : $ENGAGED"
echo "   precompiled-header compiles     : $HEADERS"
if [ "$ENGAGED" -eq 0 ]; then
    echo
    echo "   *** WARNING: PCH never engaged. The timing above is NOISE. ***"
    echo "   *** Check /tmp/pch_speed/on.log for the configure step.    ***"
fi
echo "=============================================================="

if [ "$KEEP" -eq 0 ]; then
    echo "logs: $OUT/{off,on}.log (kept -- rm -rf $OUT to clean)"
fi

# Leave the tree in the ON state so a follow-up build is fast.
cmake --preset "$PRESET" -DVAML_ENABLE_PCH=ON >/dev/null
