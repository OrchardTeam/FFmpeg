#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

FFMPEG="${FFMPEG_SOURCE:-$PWD/work/ffmpeg}"
X264="${X264_SOURCE:-$PWD/work/x264}"
VPX="${VPX_SOURCE:-$PWD/work/libvpx}"
WORK="${WORK:-$PWD/work}"
HERE="$PWD"
OUT="$PWD/../dist"
DEPS="$WORK/deps"
FLAGS="-O3 -msimd128"
JOBS="$(nproc)"

join() { local IFS=,; echo "$*"; }

DECODERS=(h264 hevc vp8 vp9 mpeg4 mpeg1video mpeg2video h263 flv mjpeg png apng gif bmp webp ffv1 prores rawvideo theora
  aac mp3 mp3float opus vorbis flac alac ac3 pcm_s16le pcm_s16be pcm_s24le pcm_s32le pcm_f32le pcm_u8 pcm_mulaw pcm_alaw
  ass ssa subrip srt webvtt mov_text)
ENCODERS=(libx264 libx264rgb libvpx_vp8 mpeg4 mjpeg png apng gif bmp ffv1 prores_ks rawvideo wrapped_avframe
  aac opus vorbis flac alac ac3 pcm_s16le pcm_s24le pcm_f32le pcm_u8 ass srt webvtt mov_text)
MUXERS=(mp4 mov ipod matroska webm avi gif apng image2 image2pipe rawvideo h264 hevc ivf mpegts flv null
  wav mp3 adts flac ogg opus pcm_s16le pcm_f32le srt webvtt ass ffmetadata framemd5 md5)
DEMUXERS=(mov matroska avi flv mpegts mpegps gif apng image2 image2pipe rawvideo h264 hevc m4v mjpeg ivf concat
  image_png_pipe image_jpeg_pipe image_bmp_pipe image_webp_pipe
  wav mp3 aac flac ogg pcm_s16le pcm_f32le srt webvtt ass ffmetadata)

mkdir -p "$WORK/build-x264" "$WORK/build-vpx" "$WORK/build" "$DEPS" "$OUT"
[ -d "$FFMPEG" ] || git clone --depth 1 -b n9.1 https://github.com/FFmpeg/FFmpeg "$FFMPEG"
[ -d "$VPX" ] || git clone --depth 1 -b v1.17.0 https://github.com/webmproject/libvpx "$VPX"
if [ ! -d "$X264" ]; then
  git clone https://github.com/mirror/x264 "$X264"
  git -C "$X264" checkout 31e19f92f00c7003fa115047ce50978bc98c3a0d
fi

if [ ! -f "$DEPS/lib/libx264.a" ]; then
  cd "$WORK/build-x264"
  emconfigure "$X264/configure" --prefix="$DEPS" --host=i686-gnu --enable-static --disable-cli --disable-asm --disable-thread \
    --disable-opencl --disable-avs --disable-swscale --disable-lavf --disable-ffms --disable-gpac --disable-lsmash --extra-cflags="$FLAGS"
  emmake make -j"$JOBS" install-lib-static
fi

if [ ! -f "$DEPS/lib/libvpx.a" ]; then
  cd "$WORK/build-vpx"
  emconfigure "$VPX/configure" --prefix="$DEPS" --target=generic-gnu --disable-multithread --disable-examples --disable-tools --disable-docs \
    --disable-unit-tests --disable-vp9 --disable-vp8-decoder --enable-vp8-encoder --disable-runtime-cpu-detect --extra-cflags="$FLAGS"
  emmake make -j"$JOBS" install
fi

cd "$WORK/build"
export PKG_CONFIG_LIBDIR="$DEPS/lib/pkgconfig" EM_PKG_CONFIG_PATH="$DEPS/lib/pkgconfig"
if [ ! -f ffbuild/config.mak ]; then
  "$FFMPEG/configure" \
    --cc=emcc --cxx=em++ --ar=emar --ranlib=emranlib --nm=emnm --objcc=emcc --dep-cc=emcc --pkg-config=pkg-config \
    --enable-cross-compile --target-os=none --arch=wasm32 --cpu=generic \
    --disable-x86asm --disable-inline-asm --disable-stripping --disable-debug --disable-doc \
    --disable-autodetect --disable-network --disable-runtime-cpudetect --disable-ffplay --disable-ffprobe \
    --enable-pthreads --disable-everything --enable-zlib --enable-gpl --enable-libx264 --enable-libvpx \
    --enable-filters --enable-parsers --enable-bsfs --enable-indev=lavfi \
    --enable-protocol=file,fd,pipe,concat,data \
    --enable-decoder="$(join "${DECODERS[@]}")" --enable-encoder="$(join "${ENCODERS[@]}")" \
    --enable-muxer="$(join "${MUXERS[@]}")" --enable-demuxer="$(join "${DEMUXERS[@]}")" \
    --extra-cflags="$FLAGS -sUSE_ZLIB=1 -I$DEPS/include" --extra-ldflags="-sUSE_ZLIB=1 -L$DEPS/lib"
fi
emmake make -j"$JOBS" LD=true ECFLAGS="-include $HERE/threads.h" ffmpeg_g
emcc $FLAGS -c "$HERE/threads.c" -o threads.o

emcc $FLAGS fftools/ffmpeg*.o $(find fftools -name '*.o' ! -name 'ffmpeg*' ! -name ffprobe.o) threads.o \
  libavfilter/libavfilter.a libavformat/libavformat.a libavcodec/libavcodec.a libswresample/libswresample.a \
  libswscale/libswscale.a libavutil/libavutil.a libavdevice/libavdevice.a "$DEPS/lib/libx264.a" "$DEPS/lib/libvpx.a" \
  --js-library "$HERE/threads.js" -Wl,--wrap=read -sUSE_ZLIB=1 -sJSPI -sJSPI_EXPORTS=main,ff_run \
  -sMODULARIZE -sEXPORT_NAME=createFFmpeg -sENVIRONMENT=worker -sINVOKE_RUN=0 -sEXIT_RUNTIME=1 \
  -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB -sMAXIMUM_MEMORY=4GB -sSTACK_SIZE=4MB \
  -sFORCE_FILESYSTEM=1 -sEXPORTED_RUNTIME_METHODS=callMain,FS -o "$WORK/ffmpeg.js"
node "$HERE/pack.mjs" "$WORK/ffmpeg.js" "$WORK/ffmpeg.wasm" "$OUT/ffmpeg-single.js"
