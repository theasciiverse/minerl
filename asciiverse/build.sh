#!/bin/sh
# Builds minerl into out/ with upstream's Makefile. The compiler, flags and
# curses library come from the environment, so one script serves every
# target (see .github/workflows/release.yml):
#
#   asciiverse/build.sh                                         # Debian, Ubuntu
#   LIBS=-lncursesw LDFLAGS="-static -s" asciiverse/build.sh    # Alpine, static
#   CXXFLAGS="-O2 -arch arm64" LDFLAGS="-arch arm64" asciiverse/build.sh  # macOS
#
# Only the game is built; upstream's interface editor (cussed) and its test
# program are not part of the catalog title.
set -eu
cd "$(dirname "$0")/.."
CXX="${CXX:-c++}"
CXXFLAGS="${CXXFLAGS:--O2}"
LDFLAGS="${LDFLAGS:-}"
LIBS="${LIBS:--lncurses}"
rm -rf obj minerl minerl.exe
mkdir -p out
make -j"${JOBS:-2}" minerl \
  CXX="$CXX" WARNINGS= DEBUG= OTHERS="$CXXFLAGS" LDFLAGS="$LDFLAGS $LIBS"
# Windows (MSYS2): the linker names it minerl.exe
if [ -f minerl.exe ]; then mv minerl.exe out/minerl.exe; else mv minerl out/minerl; fi
echo "built minerl"
