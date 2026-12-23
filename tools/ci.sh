#!/bin/sh
#
# Louhi - The Distributed Compute Layer
#
# Copyright (C) 2026 Tom Cully <mail@tomcully.com>
# Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
#
# One CI step on Debian 13, as the nodes have it.
#
#   tools/ci.sh check      the header block on every source, and clang-format
#   tools/ci.sh release    g++ release build, warnings as errors, and the tests
#   tools/ci.sh clang      the same with clang++ (and -Wthread-safety), where
#                          plain char is signed, as it is on x86-64 and macOS
#   tools/ci.sh asan       AddressSanitizer and UndefinedBehaviorSanitizer
#   tools/ci.sh tsan       ThreadSanitizer, with Dannan's suppressions
#   tools/ci.sh coverage   a coverage build's tests; lcov report build-ci/coverage.info
#   tools/ci.sh tidy       clang-tidy's use-after-move over Louhi's sources
#   tools/ci.sh fuzz       the four fuzz targets, LOUHI_FUZZ_SECONDS (60) each
#   tools/ci.sh events     the release step with the events publisher on Lir's
#                          client (LOUHI_BUILD_LIR, off in the other builds:
#                          no release carries events yet)
#   tools/ci.sh dashboard  the dashboard on Node 24: tsc, vitest in Node and
#                          Chromium, and the build of the page and the plugin
#
# Builds go under build-ci/ (LOUHI_CI_OUT to move it), one job per CPU
# (LOUHI_CI_JOBS to set it: 2 on the shared Pis). Needs g++ cmake ninja-build
# libdannan-dev libdagda-dev lugh-dev libssl-dev libyaml-cpp-dev libgtest-dev,
# liblir-dev for events and tidy, and for its step clang, clang-tidy,
# clang-format or lcov. The dashboard step needs none of those, but Node 24 and
# Chromium's libraries (playwright install-deps chromium, as root); Chromium is
# fetched by Playwright if its version is not there. Packages unpacked rather than installed are found by
# CMAKE_PREFIX_PATH in the environment.
#
# asan, tsan and fuzz instrument the whole process, so they build Dannan,
# Dagda and Lugh's client from source at the pinned versions
# (LOUHI_INSTRUMENTED_DEPENDENCIES): each from LOUHI_<NAME>_REPOSITORY, else
# the sibling checkout, else its public repository.

set -eu

top=$(cd "$(dirname "$0")/.." && pwd)
out=${LOUHI_CI_OUT:-$top/build-ci}
jobs=${LOUHI_CI_JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)}
step=${1:-}

# The repository a sibling ($1) is built from, $2 naming one over the default.
repository() {
  if [ -n "$2" ]; then
    echo "$2"
  elif [ -d "$top/../$1/.git" ]; then
    echo "$top/../$1"
  else
    echo "https://github.com/tomdionysus/$1.git"
  fi
}

# Warnings are errors in every build but the sanitizers': instrumented, g++
# warns inside libstdc++ and Asio, not in Louhi. The release and clang steps
# hold the warning gate.
configure() {
  dir="$1"
  shift
  # LOUHI_BUILD_LIR named, not left to its default: a build tree kept from
  # before the default moved would hold the old value in its cache. The
  # events step passes ON after it. The pins are cleared for the same reason
  # (-U), so CMakeLists.txt's own are always the ones built against.
  cmake -S "$top" -B "$out/$dir" -G Ninja -U 'LOUHI_*_VERSION' -DLOUHI_BUILD_TESTING=ON -DLOUHI_WARNINGS_AS_ERRORS=ON -DLOUHI_BUILD_LUGH=ON -DLOUHI_BUILD_DAGDA=ON -DLOUHI_BUILD_LIR=OFF "$@"
  cmake --build "$out/$dir" -j "$jobs"
}

# The same with the stack's libraries built from source, instrumented too.
configure_instrumented() {
  configure "$@" -DLOUHI_WARNINGS_AS_ERRORS=OFF -DLOUHI_INSTRUMENTED_DEPENDENCIES=ON \
    -DLOUHI_DANNAN_REPOSITORY="$(repository dannan "${LOUHI_DANNAN_REPOSITORY:-}")" \
    -DLOUHI_DAGDA_REPOSITORY="$(repository dagda "${LOUHI_DAGDA_REPOSITORY:-}")" \
    -DLOUHI_LUGH_REPOSITORY="$(repository lugh "${LOUHI_LUGH_REPOSITORY:-}")"
}

# A sanitizer step's Dannan must carry the runtime's symbols (Dannan's
# docs/building.md): a library built without them would be linked silently.
instrumented() {
  library=$(find "$out/$1/_deps/dannan-build" -name 'libdannan.so.*' -type f | head -1)
  if [ -z "$library" ] || [ "$(nm -D --undefined-only "$library" | grep -c "$2")" = 0 ]; then
    echo "Dannan's library in $1 carries no $2 symbols"
    exit 1
  fi
}

# The tracked sources matching the patterns given, in $files. None is a fault, not
# a pass: outside a git tree there would be nothing to check.
tracked() {
  files=$(git -C "$top" ls-files "$@") || exit 1
  if [ -z "$files" ]; then
    echo "no tracked source matches $*: nothing was checked" >&2
    exit 1
  fi
}

case "$step" in
  check)
    cd "$top"
    missing=0
    tracked '*.h' '*.cpp' '*.h.in' '*.ts' '*.tsx'
    for f in $files; do
      if ! head -3 "$f" | grep -qx '// Louhi - The Distributed Compute Layer'; then
        echo "no header block: $f"
        missing=1
      fi
    done
    [ "$missing" = 0 ]
    tracked '*.h' '*.cpp'
    clang-format --dry-run -Werror $files
    ;;
  release)
    configure release -DCMAKE_BUILD_TYPE=Release
    "$out/release/louhi_tests"
    "$out/release/louhi-node" --version
    ;;
  events)
    configure events -DCMAKE_BUILD_TYPE=Release -DLOUHI_BUILD_LIR=ON
    "$out/events/louhi_tests"
    ;;
  clang)
    # arm64 Linux has char unsigned, so a char compared with a byte of 0x80 or
    # more is right there and wrong elsewhere, unseen (found in Dannan,
    # 2026-12-11). The release step keeps the platform's own.
    CXX=clang++ configure clang -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS=-fsigned-char
    "$out/clang/louhi_tests"
    ;;
  asan)
    flags="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"
    # DANNAN_SANITIZE instruments Dannan and Dagda as well (Dannan 0.10.0);
    # the library is checked to carry the runtime, so an uninstrumented one is
    # never linked unseen.
    configure_instrumented asan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DDANNAN_SANITIZE=address -DCMAKE_CXX_FLAGS="$flags" -DCMAKE_EXE_LINKER_FLAGS="$flags" -DCMAKE_SHARED_LINKER_FLAGS="$flags"
    instrumented asan __asan_
    ASAN_OPTIONS=detect_stack_use_after_return=1 UBSAN_OPTIONS=print_stacktrace=1 "$out/asan/louhi_tests"
    ;;
  tsan)
    flags="-fsanitize=thread -fno-omit-frame-pointer"
    configure_instrumented tsan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DDANNAN_SANITIZE=thread -DCMAKE_CXX_FLAGS="$flags" -DCMAKE_EXE_LINKER_FLAGS="$flags" -DCMAKE_SHARED_LINKER_FLAGS="$flags"
    instrumented tsan __tsan_
    # Dannan's suppressions, from the Dannan this step built: the Asio
    # internals TSan cannot model (its executor count's fence, its kqueue
    # reactor), which Louhi meets on the same Asio. Nothing of Louhi's is
    # suppressed.
    TSAN_OPTIONS="halt_on_error=1 second_deadlock_stack=1 suppressions=$out/tsan/_deps/dannan-src/dannan/test/tsan-suppressions.txt" "$out/tsan/louhi_tests"
    ;;
  coverage)
    configure coverage -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS=--coverage -DCMAKE_EXE_LINKER_FLAGS=--coverage -DCMAKE_SHARED_LINKER_FLAGS=--coverage
    find "$out/coverage" -name '*.gcda' -delete
    (cd "$out/coverage" && ./louhi_tests)
    ignore=inconsistent,inconsistent,mismatch,negative,unused
    lcov --quiet --capture --directory "$out/coverage" --ignore-errors "$ignore" --output-file "$out/all.info"
    lcov --quiet --extract "$out/all.info" "$top/louhi/*" --ignore-errors "$ignore" --output-file "$out/library.info"
    lcov --quiet --remove "$out/library.info" "$top/louhi/test/*" "$top/louhi/fuzz/*" --ignore-errors "$ignore" --output-file "$out/coverage.info"
    rm "$out/all.info" "$out/library.info"
    lcov --summary "$out/coverage.info" --ignore-errors "$ignore"
    ;;
  tidy)
    # clang-tidy's use-after-move over Louhi's own sources, warnings as
    # errors: GCC evaluates arguments right to left on x86-64, so a value used
    # beside its own move in one call is empty on one platform and not on
    # another (found in Lugh, 2026-11-20).
    # Lir on, as tools/ci.sh events: every tracked source is checked, the
    # events publisher's included.
    tracked 'louhi/*.cpp' 'tools/*.cpp'
    CXX=clang++ cmake -S "$top" -B "$out/tidy" -G Ninja -U 'LOUHI_*_VERSION' -DLOUHI_BUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
      -DLOUHI_BUILD_LUGH=ON -DLOUHI_BUILD_DAGDA=ON -DLOUHI_BUILD_LIR=ON
    # Configuring writes every generated header; nothing is compiled.
    cd "$top"
    clang-tidy -p "$out/tidy" --quiet -checks='-*,bugprone-use-after-move' -warnings-as-errors='*' $files
    ;;
  fuzz)
    # Everything instrumented for libFuzzer, so the parsers guide it, not only
    # the harnesses; each target run LOUHI_FUZZ_SECONDS (60) from its corpus.
    # Needs clang with its runtime (libclang-rt-19-dev on Debian 13).
    flags="-fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer"
    CXX=clang++ configure_instrumented fuzz -DCMAKE_BUILD_TYPE=RelWithDebInfo -DLOUHI_BUILD_FUZZING=ON -DCMAKE_CXX_FLAGS="$flags" \
      -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
    for target in record image_reference docker_reply api_body; do
      mkdir -p "$out/fuzz/corpus/$target"
      "$out/fuzz/${target}_fuzz" -max_total_time="${LOUHI_FUZZ_SECONDS:-60}" -print_final_stats=1 "$out/fuzz/corpus/$target"
    done
    ;;
  dashboard)
    # The Node that package.json's @types/node follows: another is refused, not tried.
    node_major=$(node -p 'process.versions.node.split(".")[0]')
    if [ "$node_major" != 24 ]; then
      echo "the dashboard is built on Node 24, not $node_major" >&2
      exit 1
    fi
    cd "$top/dashboard"
    npm ci --no-fund
    npx tsc
    npx playwright install chromium
    npm test
    npm run build
    ;;
  *)
    echo "usage: tools/ci.sh check|release|events|clang|asan|tsan|coverage|tidy|fuzz|dashboard" >&2
    exit 2
    ;;
esac
