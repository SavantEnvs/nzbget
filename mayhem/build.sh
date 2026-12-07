#!/usr/bin/env bash
# mayhem/build.sh — nzbget: sanitized libnzbget + libFuzzer harnesses, and the upstream Boost.Test
# suite (normal flags) that mayhem/test.sh runs. Re-runnable and offline: every FetchContent
# dependency is resolved from /opt/toolchains/deps (baked by mayhem/Dockerfile).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

DEPS=/opt/toolchains/deps
COMMON_CMAKE=(
  -G Ninja -DCMAKE_BUILD_TYPE=Release
  -DDISABLE_CURSES=ON -DENABLE_CCACHE=OFF -DBUILD_BOOST_FROM_SOURCE=ON
  -DCMAKE_CXX_SCAN_FOR_MODULES=OFF
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON
  -DFETCHCONTENT_SOURCE_DIR_BOOST="$DEPS/boost-1.92.0/src"
  -DFETCHCONTENT_SOURCE_DIR_RAPIDYENC="$DEPS/rapidyenc-v1.1.1-20261021/src"
  -DFETCHCONTENT_SOURCE_DIR_PAR2_TURBO="$SRC/mayhem/build-par2-src"
)

cd "$SRC"
B=mayhem/build-fuzz
T=mayhem/build-tests
OUT=mayhem/bin
mkdir -p "$OUT"
# par2cmdline-turbo's CMake configure_file()s include/par2/version.h into its SOURCE dir, so it
# gets a writable (gitignored) copy of the read-only cached source.
if [ ! -f mayhem/build-par2-src/CMakeLists.txt ]; then
  mkdir -p mayhem/build-par2-src
  cp -R "$DEPS/par2-turbo-v1.5.0-20261005/src/." mayhem/build-par2-src/
  chmod -R u+w mayhem/build-par2-src
fi

# 1) Sanitized + coverage-instrumented library (the fuzzed code).
FUZZ_FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
cmake -S . -B "$B" "${COMMON_CMAKE[@]}" \
  -DCMAKE_C_FLAGS="$FUZZ_FLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_FLAGS" \
  -DCMAKE_C_FLAGS_RELEASE=-O1 -DCMAKE_CXX_FLAGS_RELEASE=-O1
cmake --build "$B" -j"$MAYHEM_JOBS" --target libnzbget

# Include paths / defines exactly as libnzbget was compiled (Release: -fno-rtti, so the harnesses
# must match or they reference typeinfo the library never emits). -O1 instead of Release's
# "-O3 -DNDEBUG" keeps the project's assert()s live in the fuzzed code.
mapfile -t HFLAGS < <(python3 -I - "$B/compile_commands.json" <<'PY'
import json, shlex, sys
for e in json.load(open(sys.argv[1])):
    if e["file"].endswith("daemon/queue/NzbFile.cpp"):
        a = shlex.split(e["command"]); out = []; i = 0
        while i < len(a):
            x = a[i]
            if x in ("-isystem", "-I"):
                out += [x, a[i+1]]; i += 2; continue
            if x.startswith(("-I", "-D", "-std=")):
                out.append(x)
            i += 1
        print("\n".join(out)); break
PY
)
# rapidyenc comes uninstrumented from the deps cache (mayhem/Dockerfile), not from $B.
mapfile -t LIBS < <(find "$B" -name '*.a' ! -name libnzbget.a ! -name librapidyenc.a | sort)
LIBS+=("$DEPS/rapidyenc-v1.1.1-20261021/lib/librapidyenc.a")
LINK=("$B/libnzbget.a" -Wl,--start-group "${LIBS[@]}" -Wl,--end-group -lxml2 -lssl -lcrypto -lz -lpthread)

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$B/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"

for h in mayhem/harnesses/fuzz_*.cpp; do
  n=$(basename "$h" .cpp)
  $CXX $FUZZ_FLAGS -O1 -fno-rtti "${HFLAGS[@]}" -Imayhem/harnesses -c "$h" -o "$B/$n.o"
  $CXX $FUZZ_FLAGS $LIB_FUZZING_ENGINE "$B/$n.o" "$B/lsan_off.o" "${LINK[@]}" -o "$OUT/$n"
  $CXX $FUZZ_FLAGS "$B/standalone_main.o" "$B/$n.o" "$B/lsan_off.o" "${LINK[@]}" -o "$OUT/$n-standalone"
done

# 2) Upstream unit tests with the project's normal flags (oracle for mayhem/test.sh).
cmake -S . -B "$T" "${COMMON_CMAKE[@]}" -DENABLE_TESTS=ON \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build "$T" -j"$MAYHEM_JOBS" --target nzbget_tests
