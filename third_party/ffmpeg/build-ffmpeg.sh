#!/usr/bin/env bash
# Builds the small ffmpeg.exe that Slimdown ships: only what Slimdown needs
# (H.264 encoders libx264 / NVENC / Quick Sync / AMF, AAC for audio that a
# container cannot take as is, every decoder plus dav1d for AV1, every
# container, file/pipe I/O). Fully static, no DLLs.
#
# x64: run in an MSYS2 UCRT64 shell (packages: make nasm diffutils patch
# mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake
# mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-pkgconf
# mingw-w64-ucrt-x86_64-meson):
#
#   third_party/ffmpeg/build-ffmpeg.sh
#
# Output: third_party/ffmpeg/ffmpeg.exe, plus the licenses of everything
# inside it in third_party/ffmpeg/licenses/.
#
# ARM64: run the same script in an MSYS2 CLANGARM64 shell on Windows ARM64
# (packages: make diffutils patch mingw-w64-clang-aarch64-clang
# mingw-w64-clang-aarch64-llvm-tools mingw-w64-clang-aarch64-ninja
# mingw-w64-clang-aarch64-pkgconf mingw-w64-clang-aarch64-meson).
# Output: third_party/ffmpeg/arm64/. Quick Sync and AMF are left out: there is
# no Intel or AMD GPU driver for Windows ARM64.
#
# Sources are downloaded to
# third_party/ffmpeg/cache/ and checked against the SHA-256 in sources.txt.

set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
CACHE=$HERE/cache
# Build outside the user profile so no personal path ends up in ffmpeg.exe
# (its -version output and assert messages contain the build paths).
WORK=/tmp/slimdown-ffmpeg-build
PREFIX=$WORK/prefix
JOBS=${JOBS:-$(nproc)}   # lower it (JOBS=4) when memory is short

case "${MSYSTEM:-}" in
    UCRT64)     ARCH=x64;   OUT=$HERE ;;
    CLANGARM64) ARCH=arm64; OUT=$HERE/arm64 ;;
    *) echo "error: run this in an MSYS2 UCRT64 (x64) or CLANGARM64 (ARM64) shell" >&2; exit 1 ;;
esac
mkdir -p "$OUT"

mkdir -p "$CACHE"
rm -rf "$WORK"
mkdir -p "$WORK" "$PREFIX/include" "$PREFIX/lib/pkgconfig"
export PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig

# --- download + verify -------------------------------------------------------
# sources.txt: <name> <sha256> <url>
while read -r name sha url; do
    [[ -z "$name" || "$name" == \#* ]] && continue
    file=$CACHE/$name
    if [[ ! -f "$file" ]]; then
        echo "download $name"
        curl -fsSL -o "$file.part" "$url"
        mv "$file.part" "$file"
    fi
    echo "$sha  $file" | sha256sum -c --quiet - || { echo "error: SHA-256 mismatch: $name" >&2; exit 1; }
    tar -xf "$file" -C "$WORK"
done < "$HERE/sources.txt"

src() { find "$WORK" -maxdepth 1 -type d -iname "$1*" | head -1; }

# --- zlib (zlib license) -------------------------------------------------------
cd "$(src zlib-)"
if [[ $ARCH == arm64 ]]; then
    make -f win32/Makefile.gcc -j"$JOBS" CC=clang AR=llvm-ar RANLIB=llvm-ranlib STRIP=llvm-strip libz.a
else
    make -f win32/Makefile.gcc -j"$JOBS" libz.a
fi
cp zlib.h zconf.h "$PREFIX/include/"
cp libz.a "$PREFIX/lib/"
cat > "$PREFIX/lib/pkgconfig/zlib.pc" <<EOF
prefix=$PREFIX
Name: zlib
Description: zlib
Version: 1.4
Libs: -L\${prefix}/lib -lz
Cflags: -I\${prefix}/include
EOF

# --- x264 (GPL-2.0-or-later) ---------------------------------------------------
cd "$(src x264-)"
X264_ARCH=()
if [[ $ARCH == arm64 ]]; then
    # MSYS2's own shell is x64, so the architecture has to be named.
    export CC=clang AR=llvm-ar RANLIB=llvm-ranlib STRIP=llvm-strip
    X264_ARCH=(--host=aarch64-w64-mingw32)
fi
./configure "${X264_ARCH[@]}" --prefix="$PREFIX" --enable-static --disable-cli --disable-opencl --enable-strip \
    --bit-depth=8 --chroma-format=420
make -j"$JOBS"
make install

# --- NVIDIA codec headers (MIT) ------------------------------------------------
cd "$(src nv-codec-headers-)"
[[ $ARCH == arm64 ]] && patch -p1 < "$HERE/patches/nv-codec-headers-arm64-dll.patch"
make PREFIX="$PREFIX" install

if [[ $ARCH == x64 ]]; then
# --- AMD AMF headers (MIT) -----------------------------------------------------
cp -r "$(src amf-headers-)/AMF" "$PREFIX/include/"

# --- Intel oneVPL dispatcher (MIT) ---------------------------------------------
cd "$(src libvpl-)"
patch -p1 < "$HERE/patches/libvpl-mingw-wcscpy_s.patch"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTS=OFF -DBUILD_EXAMPLES=OFF -DINSTALL_EXAMPLES=OFF \
    -DBUILD_TOOLS=OFF -DBUILD_EXPERIMENTAL=OFF
cmake --build build
cmake --install build
fi

# --- dav1d: AV1 decoder (BSD-2-Clause) ------------------------------------------
cd "$(src dav1d-)"
meson setup build --prefix="$PREFIX" --libdir=lib --buildtype=release --default-library=static \
    -Denable_tools=false -Denable_tests=false -Denable_examples=false
ninja -C build install

# --- FFmpeg (GPL-2.0-or-later because of x264) -----------------------------------
cd "$(src ffmpeg-)"
if [[ $ARCH == arm64 ]]; then
    FF_ARCH=(--arch=aarch64 --target-os=mingw64 --cc=clang --cxx=clang++ --ar=llvm-ar --ranlib=llvm-ranlib
             --nm=llvm-nm --strip=llvm-strip)
    FF_GPU=()
    FF_LIBS=
    ENCODERS=libx264,h264_nvenc
else
    FF_ARCH=()
    FF_GPU=(--enable-amf --enable-libvpl)
    FF_LIBS=-lstdc++
    ENCODERS=libx264,h264_nvenc,h264_qsv,h264_amf
fi
./configure "${FF_ARCH[@]}" \
    --prefix="$WORK/ffmpeg-install" \
    --pkg-config-flags=--static \
    --extra-cflags="-I$PREFIX/include" \
    --extra-ldflags="-L$PREFIX/lib -static" \
    --extra-libs="$FF_LIBS" \
    --enable-static --disable-shared \
    --disable-autodetect \
    --enable-gpl \
    --enable-w32threads \
    --enable-zlib --enable-libx264 --enable-libdav1d \
    --enable-ffnvcodec --enable-nvenc "${FF_GPU[@]}" \
    --disable-doc --disable-debug --disable-ffplay --disable-ffprobe \
    --disable-network --disable-devices --enable-indev=lavfi \
    --disable-protocols --enable-protocol=file,pipe \
    --disable-hwaccels \
    --disable-encoders \
    --enable-encoder=$ENCODERS,rawvideo,wrapped_avframe,pcm_s16le,aac \
    --disable-filters \
    --enable-filter=scale,pad,fps,format,aformat,aresample,null,anull,setpts,asetpts,trim,atrim,copy,acopy,color,testsrc2,sine
make -j"$JOBS"
"${STRIP:-strip}" -o "$OUT/ffmpeg.exe" ffmpeg.exe

# --- licenses of everything linked into ffmpeg.exe -------------------------------
LIC=$OUT/licenses
rm -rf "$LIC"
mkdir -p "$LIC"
cp COPYING.GPLv2 "$LIC/FFmpeg-COPYING.GPLv2.txt"
cp COPYING.LGPLv2.1 "$LIC/FFmpeg-COPYING.LGPLv2.1.txt"
cp LICENSE.md "$LIC/FFmpeg-LICENSE.md"
cp "$(src x264-)/COPYING" "$LIC/x264-COPYING.txt"
cp "$(src zlib-)/LICENSE" "$LIC/zlib-LICENSE.txt"
cp "$(src dav1d-)/COPYING" "$LIC/dav1d-COPYING.txt"
[[ $ARCH == x64 ]] && cp "$(src libvpl-)/LICENSE" "$LIC/libvpl-LICENSE.txt"
# Header-only SDKs carry their MIT terms in the headers themselves.
sed -n '1,/\*\//p' "$(src nv-codec-headers-)/include/ffnvcodec/nvEncodeAPI.h" > "$LIC/nv-codec-headers-LICENSE.txt"
[[ $ARCH == x64 ]] && awk '/^\/\//{print; next} {exit}' "$(src amf-headers-)/AMF/core/Factory.h" > "$LIC/AMF-headers-LICENSE.txt"
# mingw-w64 runtime and winpthreads are linked statically by the compiler.
MINGW_LIC=$MINGW_PREFIX/share/licenses
# libstdc++ comes in through the oneVPL dispatcher (C++). GCC's runtime
# libraries are under the GCC Runtime Library Exception.
if [[ $ARCH == arm64 ]]; then
    RUNTIMES="crt winpthreads libwinpthread compiler-rt"   # clang: no libgcc, and no C++ code inside
else
    RUNTIMES="crt winpthreads libwinpthread libgcc libstdc++"
fi
for d in $RUNTIMES; do
    if [[ -d $MINGW_LIC/$d ]]; then
        cp -r "$MINGW_LIC/$d" "$LIC/mingw-$d"
    else
        echo "error: license folder $MINGW_LIC/$d not found" >&2
        exit 1
    fi
done

{
    echo "Built: $(date -u '+%Y-%m-%d %H:%M UTC')"
    echo "Toolchain: $("${CC:-gcc}" --version | head -1)"
    echo "MSYS2 packages:"
    if [[ $ARCH == arm64 ]]; then
        P=$MINGW_PACKAGE_PREFIX
        pacman -Q $P-clang $P-compiler-rt $P-crt $P-winpthreads $P-headers | sed 's/^/  /'
    else
        pacman -Q mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-crt mingw-w64-ucrt-x86_64-winpthreads \
            mingw-w64-ucrt-x86_64-headers nasm 2>/dev/null | sed 's/^/  /'
    fi
    echo
    echo "Sources (SHA-256 verified):"
    grep -v '^#' "$HERE/sources.txt" | sed 's/^/  /'
    echo
    "$OUT/ffmpeg.exe" -hide_banner -version
} > "$LIC/BUILD-INFO.txt"

echo
echo "OK: $OUT/ffmpeg.exe ($(du -h "$OUT/ffmpeg.exe" | cut -f1))"
