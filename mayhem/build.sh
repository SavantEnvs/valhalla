#!/usr/bin/env bash
# mayhem/build.sh — builds libvalhalla (sanitized) + the fuzz harnesses, and a normal-flags
# self-test (mayhem/selftest) that mayhem/test.sh runs. Re-runnable and offline: every dependency
# is an apt package or a third_party/ submodule in the checkout.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
# UBSan's alignment check is relaxed: valhalla's tile format stores 8-byte-aligned structs
# (e.g. baldr::ComplexRestriction, read in graphtile.h:93) at 4-byte offsets, so it fires on every
# routing request over a valid tile. ASan and every other UBSan check stay on and halting.
case "$SANITIZER_FLAGS" in *undefined*) SANITIZER_FLAGS="$SANITIZER_FLAGS -fno-sanitize=alignment" ;; esac
export CC CXX

cd "$SRC"

# Upstream's build with everything that needs extra services/data-tool deps turned off.
COMMON_CMAKE=(
  -DCMAKE_BUILD_TYPE=Release
  -DENABLE_TOOLS=OFF -DENABLE_DATA_TOOLS=OFF -DENABLE_SERVICES=OFF -DENABLE_HTTP=OFF
  -DENABLE_PYTHON_BINDINGS=OFF -DENABLE_NODE_BINDINGS=OFF -DENABLE_GEOTIFF=OFF
  -DENABLE_TESTS=OFF -DENABLE_CCACHE=OFF -DENABLE_SINGLE_FILES_WERROR=OFF
  -DENABLE_STATIC_LIBRARY_MODULES=ON -DBUILD_SHARED_LIBS=OFF
)

# 1) Sanitized + coverage-instrumented library (all modules: baldr/midgard/sif/loki/meili/thor/
#    odin/tyr/skadi + worker).
FUZZ_CFLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
cmake -S . -B build-fuzz "${COMMON_CMAKE[@]}" \
  -DCMAKE_C_FLAGS="$FUZZ_CFLAGS" \
  -DCMAKE_CXX_FLAGS="$FUZZ_CFLAGS" \
  -DCMAKE_C_FLAGS_RELEASE="-O1" -DCMAKE_CXX_FLAGS_RELEASE="-O1"
cmake --build build-fuzz -j"$MAYHEM_JOBS" --target valhalla

INCS=(-I"$SRC" -I"$SRC/valhalla" -I"$SRC/build-fuzz/src" -I"$SRC/build-fuzz/src/valhalla"
      -isystem "$SRC/third_party/rapidjson/include" -isystem "$SRC/third_party/date/include"
      -isystem "$SRC/third_party/unordered_dense/include")
DEFS=(-DHAS_REMOTE_API=0 -DAUTO_DOWNLOAD=0 -DRAPIDJSON_HAS_STDSTRING)
mapfile -t FUZZ_LIBS < <(find build-fuzz/src -name 'libvalhalla*.a' | sort)
LINK=(-Wl,--start-group "${FUZZ_LIBS[@]}" -Wl,--end-group -lprotobuf -lz -llz4 -lpthread)

OBJ=build-fuzz/mayhem-obj
mkdir -p "$OBJ"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OBJ/standalone_main.o"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OBJ/lsan_off.o"

for h in mayhem/harnesses/fuzz_*.cc; do
  name=$(basename "$h" .cc)
  $CXX -std=c++20 $SANITIZER_FLAGS $DEBUG_FLAGS -O1 "${DEFS[@]}" "${INCS[@]}" \
    -fsanitize=fuzzer-no-link -c "$h" -o "$OBJ/$name.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OBJ/$name.o" "$OBJ/lsan_off.o" \
    "${LINK[@]}" -o "$SRC/$name"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OBJ/$name.o" "$OBJ/standalone_main.o" "$OBJ/lsan_off.o" \
    "${LINK[@]}" -o "$SRC/$name-standalone"
done

# Actor targets: one harness, one binary per group of actions.
for t in route trace isochrone matrix misc; do
  T=$(echo "$t" | tr a-z A-Z)
  $CXX -std=c++20 $SANITIZER_FLAGS $DEBUG_FLAGS -O1 "${DEFS[@]}" "${INCS[@]}" -DFUZZ_ACTOR_$T \
    -fsanitize=fuzzer-no-link -c mayhem/harnesses/actor/fuzz_actor.cc -o "$OBJ/fuzz_actor_$t.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OBJ/fuzz_actor_$t.o" "$OBJ/lsan_off.o" \
    "${LINK[@]}" -o "$SRC/fuzz_actor_$t"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OBJ/fuzz_actor_$t.o" "$OBJ/standalone_main.o" "$OBJ/lsan_off.o" \
    "${LINK[@]}" -o "$SRC/fuzz_actor_$t-standalone"
done

# 2) Normal-flags build: the self-test's modules, plus valhalla_build_tiles (data tools) to make the
#    routing graph the actor targets run over.
#    Upstream's default single libvalhalla.a (module static libs do not link the data tools).
cmake -S . -B build-test "${COMMON_CMAKE[@]}" -DENABLE_DATA_TOOLS=ON -DENABLE_STATIC_LIBRARY_MODULES=OFF \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build build-test -j"$MAYHEM_JOBS" --target valhalla valhalla_build_tiles

# Graph fixture for the actor targets: Utrecht tiles + the service config (default limits), under
# build-test/actor/ next to the fuzz binaries in $SRC. Rebuilt when the stamp is missing.
ACTOR_DIR=build-test/actor
if [ ! -f "$ACTOR_DIR/tiles.stamp" ]; then
  rm -rf "$ACTOR_DIR"
  mkdir -p "$ACTOR_DIR/tiles"
  python3 scripts/valhalla_build_config \
    --mjolnir-tile-dir "$SRC/$ACTOR_DIR/tiles" --mjolnir-tile-extract "" --mjolnir-traffic-extract "" \
    --mjolnir-timezone "$SRC/$ACTOR_DIR/no-tz.sqlite" --mjolnir-admin "$SRC/$ACTOR_DIR/no-admin.sqlite" \
    --mjolnir-concurrency "$MAYHEM_JOBS" > "$ACTOR_DIR/valhalla.json"
  build-test/valhalla_build_tiles --config "$ACTOR_DIR/valhalla.json" \
    test/data/utrecht_netherlands.osm.pbf
  rm -f "$ACTOR_DIR"/tiles/*.bin
  find "$ACTOR_DIR/tiles" -name '*.gph' | grep -q . || { echo "no tiles built" >&2; exit 1; }
  touch "$ACTOR_DIR/tiles.stamp"
fi
TEST_LIBS=(build-test/src/libvalhalla.a)
$CXX -std=c++20 -O1 $COVERAGE_FLAGS "${DEFS[@]}" -I"$SRC" -I"$SRC/valhalla" \
  -I"$SRC/build-test/src" -I"$SRC/build-test/src/valhalla" \
  -isystem "$SRC/third_party/rapidjson/include" -isystem "$SRC/third_party/date/include" \
  -isystem "$SRC/third_party/unordered_dense/include" \
  mayhem/selftest/selftest.cc "${TEST_LIBS[@]}" \
  -lprotobuf -lz -llz4 $(pkg-config --libs spatialite luajit geos openssl) -lsqlite3 -lpthread \
  -o build-test/valhalla_selftest
