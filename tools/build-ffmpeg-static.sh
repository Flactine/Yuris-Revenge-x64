#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run from a fresh FFmpeg 8.1.4 source directory in an x64 MSVC developer shell.
set -eu
: "${VCToolsInstallDir:?Open an x64 MSVC developer shell first}"
export PATH="$(cygpath -u "$VCToolsInstallDir")/bin/Hostx64/x64:$PATH"
export LC_ALL=C
export VSLANG=1033
export CL="-experimental:deterministic -pathmap:$(cygpath -w "$PWD")=."
for tool in cl.exe link.exe lib.exe nasm make; do command -v "$tool"; done
bash ./configure --prefix=../ffmpeg-static --arch=x86_64 --target-os=win32 --toolchain=msvc \
    --enable-static --disable-shared --disable-debug --disable-programs --disable-doc \
    --disable-avdevice --disable-avfilter --disable-network --disable-autodetect \
    --disable-everything --disable-pthreads --enable-w32threads \
    --enable-swscale --enable-swresample --enable-demuxer=bink,ogg \
    --enable-decoder=bink,binkaudio_dct,binkaudio_rdft,vorbis \
    --enable-parser=vorbis --enable-protocol=file --extra-cflags="-MD -Gy -Gw"
make -j"${1:-4}"
make install
cp COPYING.LGPLv2.1 ../ffmpeg-static/LICENSE.txt
