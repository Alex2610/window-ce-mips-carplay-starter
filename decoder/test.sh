#!/bin/bash
# Compares the decoder with ffmpeg on generated test videos, on your computer. Needs ffmpeg with libx264 and a C compiler. Leaves its files in build/video
set -euo pipefail
cd "$(dirname "$0")/.."; mkdir -p build/video
cc -O2 -w -fno-strict-aliasing -Idecoder -o build/host decoder/host.c decoder/h264sw.c
X="bframes=0:cabac=1:8x8dct=1:slices=1:threads=1:repeat-headers=1:weightp=0"             # what a CarPlay dongle sends: High, CABAC, 8x8 transform, no B pictures, one slice
gen() { ffmpeg -v error -y -f lavfi -i "$2" -frames:v 60 -pix_fmt yuv420p -c:v libx264 -profile:v high "${@:4}" -x264-params "$X:ref=$3" "build/video/$1.h264"; }
gen pattern "testsrc2=s=800x480:r=30" 3 -crf 24
gen mandel "mandelbrot=s=800x480:r=30" 1 -crf 22
gen noise "testsrc2=s=800x480:r=30,noise=alls=60:allf=t" 1 -qp 10
gen life "life=s=200x120:r=30:mold=10:ratio=0.3:death_color=#C83232:life_color=#00ff00,scale=800:480:flags=neighbor" 4 -crf 22
gen scroll "mandelbrot=s=1600x960:r=30,scroll=horizontal=0.03:vertical=0.02,crop=800:480" 2 -crf 28
bad=0
for f in pattern mandel noise life scroll; do
  build/host build/video/$f.h264 build/video/$f.yuv > build/video/$f.txt
  if ffmpeg -v error -i build/video/$f.h264 -fps_mode passthrough -f rawvideo -pix_fmt yuv420p - | cmp -s - build/video/$f.yuv; then w="identical to ffmpeg"; else w="DIFFERENT"; bad=1; fi
  echo "$f: $w ($(cat build/video/$f.txt))"; rm -f build/video/$f.yuv
done
exit $bad
