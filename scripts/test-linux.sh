#!/usr/bin/env bash
# Build and run the logic tests with g++ on Linux (AGENTS.md section 2). The logic layers are standard C++17, so the same tests
# run here and on Windows (tests/run.ps1). Usage: scripts/test-linux.sh [doctest filter, e.g. testDraw*]
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
out=$root/work/tests-linux; mkdir -p "$out"
mapfile -t units < <(cd "$root" && ls src/core/*.cpp src/model/*.cpp src/world/*.cpp src/observe/*.cpp src/belief/*.cpp \
  src/books/*.cpp src/sim/*.cpp src/ontology/*.cpp src/headless/*.cpp tests/*.cpp 2>/dev/null | grep -v '_view\.cpp$' | sort)
cd "$root"
g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter -Isrc -Itests -Isrc/vendor -DSUPER_REPO_DIR="\"$root\"" \
  "${units[@]}" -o "$out/super-tests"
if [ $# -ge 1 ]; then "$out/super-tests" -tc="$1"; else "$out/super-tests"; fi
