#!/bin/bash
# PixelPress HAP 1.2.1: builds the Windows pphap.exe on Linux (or a Mac with Homebrew), no Windows PC
# or Visual Studio needed. Output is a single static pphap.exe (no VC++ runtime DLLs).
#
#   bash scripts/build-win-cross.sh [OUTDIR]            (default OUTDIR: dist/win-cross)
#   bash scripts/build-win-cross.sh --installer [OUTDIR]
#       1.3.1: also the Adobe plugins (PPHAPPlugin.aex / .prm) and the NSIS installer
#       PixelPressHAP-<version>-Windows-x64.exe, the same layout as scripts/build-win.ps1 makes.
#       Needs the Adobe SDKs unpacked (python3 scripts/get_adobe_sdk.py <the zips in adobe-sdk/>),
#       makensis (Debian/Ubuntu: nsis; Mac: brew install makensis) and the LGPL ffmpeg.exe /
#       ffprobe.exe / build-info.txt in dist/ffmpeg-win (or PP_FFMPEG_WIN_DIR). Static MinGW build:
#       no VC++ runtime DLLs. Test it in After Effects / Premiere before shipping.
#
# How: MinGW-w64 compiles the C++; Intel's Windows ispc.exe runs under Wine to compile the bc7e
# (Hap R) encoder to Windows objects (the Linux/Mac ISPC can't emit them); FFmpeg 4.4 (QuickTime
# writer only, LGPL) is built with MinGW in its own folder. Verified: Hap / Hap Q / Hap R output is
# byte-identical to the MSVC build (scripts/build-win.ps1).
#
# Needs: x86_64-w64-mingw32-gcc-posix/g++-posix (Debian/Ubuntu: mingw-w64; Mac: brew install mingw-w64),
#        wine (wine64), cmake, make, git, curl, unzip. The Adobe SDK is NOT needed (pphap only).
set -euo pipefail
INSTALLER=0
if [ "${1:-}" = "--installer" ]; then INSTALLER=1; shift; fi
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$(mkdir -p "${1:-$ROOT/dist/win-cross}" && cd "${1:-$ROOT/dist/win-cross}" && pwd)"
WORK="${PP_WINX_WORK:-$ROOT/.build-win-cross}"
ISPCV=1.25.3
HOST=x86_64-w64-mingw32
JOBS=${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)}
CC=$HOST-gcc-posix; CXX=$HOST-g++-posix
command -v $CC >/dev/null || { CC=$HOST-gcc; CXX=$HOST-g++; }   # Homebrew's mingw-w64 is posix-threads already
for t in $CC $CXX cmake make git curl unzip; do command -v "$t" >/dev/null || { echo "missing $t"; exit 1; }; done
WINE=$(command -v wine64 || command -v wine || true); [ -n "$WINE" ] || { echo "missing wine"; exit 1; }
mkdir -p "$WORK"

# --- sources not stored in the repo ------------------------------------------
bash "$ROOT/scripts/fetch-deps.sh"
SW="$ROOT/external/foundation/external/StackWalker"   # only its folder must exist (cmake/mingw/StackWalker.h stands in)
[ -e "$SW/.fetched" ] || { rm -rf "$SW"; git clone -q --depth 1 https://github.com/JochenKalmbach/StackWalker.git "$SW"; touch "$SW/.fetched"; }

# --- FFmpeg 4.4 static libs for MinGW (own copy; the in-tree one may be a native build) ---
FF="$WORK/ffmpeg"
if [ ! -f "$FF/libavformat/libavformat.a" ]; then
  echo "Building FFmpeg for Windows (one-off) ..."
  rm -rf "$FF"; cp -R "$ROOT/external/foundation/external/ffmpeg/FFmpeg" "$FF"
  (cd "$FF" && (make distclean >/dev/null 2>&1 || true) &&
   ./configure --target-os=mingw32 --arch=x86_64 --cross-prefix=$HOST- --cc=$CC --disable-asm \
     --disable-network --disable-everything --enable-muxer=mov --enable-demuxer=mov --disable-zlib \
     --disable-iconv --disable-programs --disable-doc --disable-autodetect --enable-static --disable-shared >/dev/null &&
   make -j"$JOBS" >/dev/null)
fi

# --- Windows ISPC, run through Wine -------------------------------------------
ISPCDIR="$WORK/ispc-v$ISPCV-windows"
if [ ! -f "$ISPCDIR/bin/ispc.exe" ]; then
  echo "Downloading ISPC $ISPCV (Windows) ..."
  curl -fsSL --retry 3 -o "$WORK/ispc.zip" "https://github.com/ispc/ispc/releases/download/v$ISPCV/ispc-v$ISPCV-windows.zip"
  (cd "$WORK" && unzip -qo ispc.zip && rm ispc.zip)
fi
cat > "$WORK/ispc" <<WRAP
#!/bin/sh
export WINEDEBUG=-all
exec "$WINE" "$ISPCDIR/bin/ispc.exe" "\$@"
WRAP
chmod +x "$WORK/ispc"

# --- toolchain + build ----------------------------------------------------------
cat > "$WORK/toolchain.cmake" <<TC
include("$ROOT/cmake/mingw-w64-toolchain.cmake")
set(CMAKE_C_COMPILER $CC)
set(CMAKE_CXX_COMPILER $CXX)
set(CMAKE_ASM_COMPILER $CC)
TC
cmake -S "$ROOT" -B "$WORK/build" -DCMAKE_TOOLCHAIN_FILE="$WORK/toolchain.cmake" -DCMAKE_BUILD_TYPE=Release \
      -DISPC_EXECUTABLE="$WORK/ispc" -DPP_FFMPEG_DIR="$FF" \
      -DPP_FFMPEG_WIN_DIR="${PP_FFMPEG_WIN_DIR:-$ROOT/dist/ffmpeg-win}" >/dev/null
cmake --build "$WORK/build" --target pphap -j"$JOBS"
if [ "$INSTALLER" = 1 ]; then
  command -v makensis >/dev/null || { echo "missing makensis (nsis)"; exit 1; }
  [ -f "$ROOT/external/foundation/external/adobe/premiere/Headers/PrSDKExport.h" ] ||
    { echo "Adobe SDKs not unpacked: python3 scripts/get_adobe_sdk.py adobe-sdk/*.zip"; exit 1; }
  cmake --build "$WORK/build" --target PremierePlugin AfterEffectsPlugin -j"$JOBS"
  (cd "$WORK/build" && cpack -G NSIS -C Release >/dev/null)
  PKG=$(ls -t "$WORK/build"/PixelPressHAP-*-Windows-x64.exe | head -1)
  cp "$PKG" "$OUT/"
  echo "✓ $OUT/$(basename "$PKG")"
fi
cp "$WORK/build/tools/cli/pphap.exe" "$OUT/pphap.exe"
$HOST-strip "$OUT/pphap.exe"
echo "✓ $OUT/pphap.exe"
