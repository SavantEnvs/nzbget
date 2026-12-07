#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# Upstream's Boost.Test suite (tests/, built by build.sh as mayhem/build-tests/tests/nzbget_tests
# with normal flags). It runs from the build's tests dir, where CMake copied tests/testdata.
# Every compiled test runs: no allowlist, so new upstream suites are picked up automatically
# (this includes NetworkTest, which uses only loopback and reserved *.example names, and the
# DecoderSuite/RawDecoderSuite/UuDecoderSuite/YencDecoderSuite streaming-decoder suites that
# upstream's ctest list omits). ScriptControllerTest is compiled on WIN32 only, so it is absent here.
TDIR="$SRC/mayhem/build-tests/tests"
BIN="$TDIR/nzbget_tests"
if [ ! -x "$BIN" ]; then echo "test.sh: $BIN missing — run mayhem/build.sh" >&2; emit_ctrf boost-test 0 1; exit 1; fi
# The DupeMatcher/DirectUnpack (unrar) and ArchiveProcessor (7z) cases look the tools up on PATH and
# report a bare pass when they are missing, so a missing tool would hide six untested cases.
for tool in unrar 7z; do
  if ! command -v "$tool" >/dev/null; then
    echo "test.sh: '$tool' not on PATH — the Dockerfile must install it (unrar, 7zip)" >&2
    emit_ctrf boost-test 0 1; exit 1
  fi
done
FILTER=()
[ -n "${NZBGET_TEST_FILTER:-}" ] && FILTER=(--run_test="$NZBGET_TEST_FILTER")
REPORT="$(mktemp)"
( cd "$TDIR" && "$BIN" "${FILTER[@]}" --report_format=XML --report_level=detailed --report_sink="$REPORT" --log_level=error )
rc=$?
read -r P F S < <(python3 -I - "$REPORT" <<'PY' || echo "0 0 0"
import sys, xml.etree.ElementTree as ET
try:
    r = ET.parse(sys.argv[1]).getroot()
    tc = r.iter("TestCase")
    p = f = s = 0
    for t in tc:
        res = t.get("result")
        if res == "passed": p += 1
        elif res == "skipped": s += 1
        else: f += 1
    print(p, f, s)
except Exception:
    print(0, 0, 0)
PY
)
rm -f "$REPORT"
# A crash or a non-zero exit with no failing case recorded still fails the oracle.
if [ "$rc" -ne 0 ] && [ "$F" -eq 0 ]; then F=1; fi
if [ "$P" -eq 0 ]; then F=$(( F > 0 ? F : 1 )); fi
emit_ctrf boost-test "$P" "$F" "$S"
