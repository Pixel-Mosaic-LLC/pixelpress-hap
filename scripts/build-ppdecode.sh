#!/bin/bash
# PixelPress HAP 1.6.0: builds ppdecode - FFmpeg's own command-line program (FFmpeg 7.1.1, LGPL) as a
# library that pphap loads to decode in its own process instead of reading frames from an ffmpeg
# process through a pipe (tools/ppdecode/ppdecode.c). Same FFmpeg version and components as the
# ffmpeg bundled with the PixelPress app (snappy, zlib, FreeType, HarfBuzz), so every option and the
# colour conversion behave exactly as with that ffmpeg. FFmpeg is linked statically inside the library
# and only pp_decode_* is exported, so it can't clash with the older FFmpeg in pphap's QuickTime writer.
#
#   bash scripts/build-ppdecode.sh win [OUTDIR]   ppdecode.dll, cross-compiled with MinGW-w64 (Linux / WSL)
#   bash scripts/build-ppdecode.sh mac [OUTDIR]   libppdecode.dylib for this Mac's architecture (Xcode tools)
#   (default OUTDIR: dist/ppdecode-win or dist/ppdecode-mac)
#
# OUTDIR also gets build-info.txt and source/ (the exact source archives + the fftools patch and
# ppdecode.c = the LGPL "corresponding source"; with them anyone can rebuild or relink the library).
# PPDEC_SLIM=1: only the common decoders and filters (quick test builds; not for release).
# Needs: cmake, make, curl, pkg-config, python3; win: mingw-w64 (posix threads) + nasm; mac: Xcode tools
# (+ nasm on Intel Macs).
set -euo pipefail
TARGET="${1:-}"; shift || true
case "$TARGET" in win|mac) ;; *) echo "usage: build-ppdecode.sh win|mac [OUTDIR]"; exit 1 ;; esac
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$(mkdir -p "${1:-$ROOT/dist/ppdecode-$TARGET}" && cd "${1:-$ROOT/dist/ppdecode-$TARGET}" && pwd)"
WORK="${PP_PPDEC_WORK:-/tmp/pixelpress-ppdecode-$TARGET}"
FFV=7.1.1; SNV=1.2.1; ZV=1.3.1; FTV=2.13.3; HBV=10.1.0
JOBS=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
SRC="$WORK/src"; BLD="$WORK/build"; P="$WORK/prefix"
mkdir -p "$SRC" "$BLD" "$P"
if [ "$TARGET" = win ]; then
  HOST=x86_64-w64-mingw32
  CC=$HOST-gcc-posix; CXX=$HOST-g++-posix
  command -v $CC >/dev/null || { CC=$HOST-gcc; CXX=$HOST-g++; }
  for t in $CC $CXX cmake nasm make curl pkg-config python3; do command -v "$t" >/dev/null || { echo "missing $t"; exit 1; }; done
else
  CC=clang; CXX=clang++
  for t in clang cmake make curl pkg-config python3; do command -v "$t" >/dev/null || { echo "missing $t (brew install cmake pkg-config; Intel Macs also nasm)"; exit 1; }; done
  export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-11.0}"
fi

fetch() {   # url file
  [ -s "$SRC/$2" ] && return
  echo "Downloading $2"
  curl -fsSL --retry 3 -o "$SRC/$2.part" "$1" && mv "$SRC/$2.part" "$SRC/$2"
}
fetch "https://github.com/FFmpeg/FFmpeg/archive/refs/tags/n$FFV.tar.gz"     "FFmpeg-n$FFV.tar.gz"
fetch "https://github.com/google/snappy/archive/refs/tags/$SNV.tar.gz"      "snappy-$SNV.tar.gz"
fetch "https://github.com/madler/zlib/releases/download/v$ZV/zlib-$ZV.tar.gz" "zlib-$ZV.tar.gz"
fetch "https://download.savannah.gnu.org/releases/freetype/freetype-$FTV.tar.xz" "freetype-$FTV.tar.xz" 2>/dev/null ||
  fetch "http://archive.ubuntu.com/ubuntu/pool/main/f/freetype/freetype_$FTV+dfsg.orig.tar.xz" "freetype-$FTV.tar.xz"
fetch "https://github.com/harfbuzz/harfbuzz/releases/download/$HBV/harfbuzz-$HBV.tar.xz" "harfbuzz-$HBV.tar.xz"
unpack() { rm -rf "$BLD/$1"; mkdir -p "$BLD/$1"; tar -xf "$SRC/$2" -C "$BLD/$1" --strip-components=1; }

CM=(-DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DCMAKE_INSTALL_PREFIX="$P" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_POLICY_VERSION_MINIMUM=3.5)
if [ "$TARGET" = win ]; then
  TC="$WORK/mingw.cmake"
  cat > "$TC" <<EOF
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER $CC)
set(CMAKE_CXX_COMPILER $CXX)
set(CMAKE_RC_COMPILER $HOST-windres)
set(CMAKE_FIND_ROOT_PATH $P)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
EOF
  CM+=(-DCMAKE_TOOLCHAIN_FILE="$TC")
fi

if [ ! -f "$P/.deps-done" ]; then
  echo "== zlib $ZV"
  unpack zlib "zlib-$ZV.tar.gz"
  if [ "$TARGET" = win ]; then
    ( cd "$BLD/zlib" && make -f win32/Makefile.gcc PREFIX=$HOST- -j"$JOBS" libz.a >/dev/null &&
      mkdir -p "$P/lib" "$P/include" && cp libz.a "$P/lib/" && cp zlib.h zconf.h "$P/include/" )
  else
    ( cd "$BLD/zlib" && CFLAGS="-O2 -fPIC" ./configure --static --prefix="$P" >/dev/null && make -j"$JOBS" >/dev/null && make install >/dev/null )
  fi
  echo "== snappy $SNV"
  unpack snappy "snappy-$SNV.tar.gz"
  cmake -S "$BLD/snappy" -B "$BLD/snappy/b" "${CM[@]}" -DSNAPPY_BUILD_TESTS=OFF -DSNAPPY_BUILD_BENCHMARKS=OFF >/dev/null
  cmake --build "$BLD/snappy/b" -j "$JOBS" >/dev/null && cmake --install "$BLD/snappy/b" >/dev/null
  echo "== FreeType $FTV"
  unpack freetype "freetype-$FTV.tar.xz"
  cmake -S "$BLD/freetype" -B "$BLD/freetype/b" "${CM[@]}" -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON \
        -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON >/dev/null
  cmake --build "$BLD/freetype/b" -j "$JOBS" >/dev/null && cmake --install "$BLD/freetype/b" >/dev/null
  echo "== HarfBuzz $HBV"
  unpack harfbuzz "harfbuzz-$HBV.tar.xz"
  cmake -S "$BLD/harfbuzz" -B "$BLD/harfbuzz/b" "${CM[@]}" -DHB_HAVE_FREETYPE=ON -DHB_HAVE_GLIB=OFF \
        -DHB_HAVE_ICU=OFF -DHB_HAVE_GOBJECT=OFF -DHB_HAVE_GDI=OFF -DHB_HAVE_UNISCRIBE=OFF \
        -DHB_HAVE_DIRECTWRITE=OFF -DHB_HAVE_CORETEXT=OFF -DHB_BUILD_SUBSET=OFF -DHB_BUILD_UTILS=OFF >/dev/null
  cmake --build "$BLD/harfbuzz/b" -j "$JOBS" >/dev/null && cmake --install "$BLD/harfbuzz/b" >/dev/null
  touch "$P/.deps-done"
fi

echo "== FFmpeg $FFV (LGPL), fftools patched for ppdecode"
unpack ffmpeg "FFmpeg-n$FFV.tar.gz"
python3 "$ROOT/tools/ppdecode/patch-fftools.py" "$BLD/ffmpeg"
CONFIGURE=(--prefix="$P" --pkg-config=pkg-config --pkg-config-flags=--static
           --enable-static --disable-shared --enable-pic --disable-autodetect --disable-programs
           --enable-zlib --enable-libsnappy --enable-libfreetype --enable-libharfbuzz
           --disable-doc --disable-network --disable-debug
           --extra-version=PixelPress-LGPL
           --extra-cflags="-I$P/include" --extra-ldflags="-L$P/lib"
           --extra-libs="-lstdc++ -lm")
if [ "$TARGET" = win ]; then
  CONFIGURE+=(--enable-cross-compile --target-os=mingw32 --arch=x86_64 --cross-prefix=$HOST- --cc=$CC --cxx=$CXX
              --enable-w32threads --enable-d3d11va --enable-dxva2)   # 1.7.0: -hwdec (the card's video decoder)
else
  CONFIGURE+=(--cc=clang --cxx=clang++ --enable-videotoolbox)   # 1.7.0: -hwdec
fi
if [ "${PPDEC_SLIM:-0}" = 1 ]; then
  echo "   (PPDEC_SLIM=1: test build with the common decoders and filters only)"
  CONFIGURE+=(--disable-everything
    --enable-decoder=h264,hevc,prores,ffv1,png,mjpeg,rawvideo,dnxhd,qtrle,hap,v210,mpeg4,vp9,av1,pcm_s16le,pcm_s24le,aac
    --enable-demuxer=mov,matroska,avi,image2,rawvideo,mpegts,h264,image_png_pipe
    --enable-muxer=rawvideo,null --enable-encoder=rawvideo,wrapped_avframe
    --enable-parser=h264,hevc,png,mjpeg,vp9,av1,aac --enable-protocol=file,pipe
    --enable-filter=scale,format,trim,fps,null,showinfo,setpts,settb,drawtext,copy,aformat,anull,atrim,aresample,pad,crop
    --enable-bsf=h264_mp4toannexb,hevc_mp4toannexb)
fi
( cd "$BLD/ffmpeg" && PKG_CONFIG_LIBDIR="$P/lib/pkgconfig" ./configure "${CONFIGURE[@]}" >/dev/null ) \
  || { echo "configure failed - see $BLD/ffmpeg/ffbuild/config.log"; tail -30 "$BLD/ffmpeg/ffbuild/config.log"; exit 1; }
make -C "$BLD/ffmpeg" -j"$JOBS" >/dev/null
make -C "$BLD/ffmpeg" install >/dev/null
CONF=$(grep -m1 'FFMPEG_CONFIGURATION' "$BLD/ffmpeg/config.h")
if grep -qE -- "--enable-(gpl|nonfree)" <<< "$CONF"; then echo "GPL/nonfree enabled"; exit 1; fi

echo "== ppdecode"
# fftools compiled the way FFmpeg's own Makefile would, plus -DPPDECODE
cat > "$BLD/ffmpeg/pp-flags.mk" <<'EOF'
include ffbuild/config.mak
SRC_PATH := .
print:
	@printf '%s\n' "$(CPPFLAGS) $(CFLAGS)"
EOF
FLAGS=$(make -s -C "$BLD/ffmpeg" -f pp-flags.mk print)
OBJ="$BLD/ppdecode-obj"; rm -rf "$OBJ"; mkdir -p "$OBJ"
VIS=""; [ "$TARGET" = mac ] && VIS="-fvisibility=hidden"
for f in cmdutils opt_common ffmpeg ffmpeg_dec ffmpeg_demux ffmpeg_enc ffmpeg_filter ffmpeg_hw ffmpeg_mux \
         ffmpeg_mux_init ffmpeg_opt ffmpeg_sched objpool sync_queue thread_queue; do
  ( cd "$BLD/ffmpeg" && $CC -I. $FLAGS $VIS -DPPDECODE -c "fftools/$f.c" -o "$OBJ/$f.o" )
done
$CC -O2 -I"$BLD/ffmpeg" $VIS -c "$ROOT/tools/ppdecode/ppdecode.c" -o "$OBJ/ppdecode.o"
LIBS=$(PKG_CONFIG_LIBDIR="$P/lib/pkgconfig" pkg-config --static --libs libavdevice libavfilter libavformat libavcodec libswresample libswscale libavutil)
if [ "$TARGET" = win ]; then
  # FFmpeg's symbols stay inside: only the dllexport'ed pp_decode_* are exported
  $CC -shared -o "$OUT/ppdecode.dll" "$OBJ"/*.o -L"$P/lib" $LIBS -static -static-libgcc -static-libstdc++ \
      -Wl,--exclude-all-symbols
  $HOST-strip --strip-unneeded "$OUT/ppdecode.dll"
  EXPORTS=$($HOST-objdump -p "$OUT/ppdecode.dll" | sed -n '/\[Ordinal\/Name Pointer\] Table/,/^$/p' | grep -o 'pp_decode_[a-z0-9_]*' | sort | tr '\n' ' ')
  DLLS=$($HOST-objdump -p "$OUT/ppdecode.dll" | sed -n 's/^\s*DLL Name: //p' | tr 'A-Z' 'a-z' | sort -u | tr '\n' ' ')
  for d in $DLLS; do
    case "$d" in kernel32.dll|user32.dll|advapi32.dll|bcrypt.dll|ole32.dll|oleaut32.dll|shell32.dll|shlwapi.dll|psapi.dll|msvcrt.dll|api-ms-win-*|ws2_32.dll|secur32.dll|gdi32.dll|vfw32.dll|avicap32.dll|crypt32.dll|mfplat.dll|mfuuid.dll|strmiids.dll) ;;
      *) echo "unexpected DLL dependency: $d"; exit 1 ;;
    esac
  done
  LIBFILE="$OUT/ppdecode.dll"
else
  printf '_pp_decode_run2\n_pp_decode_release\n_pp_decode_stop\n_pp_decode_version\n' > "$OBJ/exports.txt"
  clang -dynamiclib -o "$OUT/libppdecode.dylib" "$OBJ"/*.o -L"$P/lib" $LIBS -lc++ \
        -Wl,-exported_symbols_list,"$OBJ/exports.txt" -install_name @loader_path/libppdecode.dylib
  strip -x "$OUT/libppdecode.dylib"
  EXPORTS=$(nm -gU "$OUT/libppdecode.dylib" | grep -o 'pp_decode_[a-z0-9_]*' | sort | tr '\n' ' ')
  DLLS=$(otool -L "$OUT/libppdecode.dylib" | tail -n +2 | awk '{print $1}' | tr '\n' ' ')
  LIBFILE="$OUT/libppdecode.dylib"
fi
[ "$EXPORTS" = "pp_decode_release pp_decode_run2 pp_decode_stop pp_decode_version " ] || { echo "unexpected exports: $EXPORTS"; exit 1; }

{
  echo "PixelPress HAP - ppdecode ($(basename "$LIBFILE")): FFmpeg's command-line program as a library, loaded by pphap"
  echo "Built $(date -u '+%Y-%m-%d %H:%M UTC') by scripts/build-ppdecode.sh $TARGET${PPDEC_SLIM:+ (PPDEC_SLIM=$PPDEC_SLIM)}"
  echo
  echo "FFmpeg $FFV  (LGPL v2.1 or later)  https://github.com/FFmpeg/FFmpeg/archive/refs/tags/n$FFV.tar.gz"
  echo "  fftools patched by tools/ppdecode/patch-fftools.py (included in source/)"
  echo "snappy $SNV  (BSD-3-Clause)         https://github.com/google/snappy"
  echo "zlib $ZV    (zlib licence)          https://zlib.net"
  echo "FreeType $FTV (FreeType licence)    https://freetype.org"
  echo "HarfBuzz $HBV (MIT)                 https://harfbuzz.github.io"
  echo "Exports: $EXPORTS"
  echo "Links to: $DLLS"
  echo
  echo "SHA-256 of the source archives:"
  ( cd "$SRC" && shasum -a 256 *.tar.* 2>/dev/null || sha256sum *.tar.* )
  echo
  echo "FFmpeg configure:"
  printf '  %q\n' "${CONFIGURE[@]}"
  echo
  echo "To rebuild or relink: run scripts/build-ppdecode.sh $TARGET with these archives in \$PP_PPDEC_WORK/src."
} > "$OUT/build-info.txt"
mkdir -p "$OUT/source"
cp "$SRC"/*.tar.* "$0" "$ROOT/tools/ppdecode/ppdecode.c" "$ROOT/tools/ppdecode/patch-fftools.py" "$OUT/source/"
echo "$(basename "$LIBFILE") in $OUT ($(du -h "$LIBFILE" | cut -f1))"
