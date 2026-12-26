#!/bin/bash
# The film of the D14-362's case (22 s, 528 frames, about 40 minutes) and the GIF of its README:
#   case/tools/film.sh                 -> case/d14-362/film.mp4, film.gif
#   ONLY=99,200,480 case/tools/film.sh -> only these frames, in build/case-film/test, no film
# The frames go to build/case-film (FILM=... for another folder). Frames already there are kept, so a
# stopped run goes on; empty the folder after a change to the case, the boards or film.py.
# SIZE, SAMPLES, LIGHT, AMB: see film.py. Needs KiCad, OpenSCAD, Blender and ffmpeg.
set -e
cd "$(dirname "$0")/../.."
export FILM=${FILM:-$PWD/build/case-film${ONLY:+/test}}
mkdir -p "$FILM"
FILM=$(cd "$FILM" && pwd)
TUBE=D14-362 sh case/tools/render_case.sh film
if [ -n "$ONLY" ]; then echo "frames in $FILM"; exit; fi
n=$(ls "$FILM" | grep -c '^[0-9]*\.png$')
[ "$n" = 528 ] || { echo "only $n of 528 frames in $FILM: start again to go on" >&2; exit 1; }

OUT=case/d14-362
# a green glow round the bright lines, darker parts lifted, a fade at the end
ffmpeg -loglevel error -y -framerate 24 -i "$FILM/%04d.png" -filter_complex "format=gbrp,split[a][b];\
[b]colorlevels=rimin=0.35:gimin=0.55:bimin=0.35,colorchannelmixer=rr=0.25:gg=1:bb=0.35,gblur=sigma=9[g];\
[a][g]blend=all_mode=screen:all_opacity=0.55,curves=all='0/0 0.12/0.19 0.35/0.48 0.7/0.8 1/1',\
fade=t=out:st=21.4:d=0.6,format=yuv420p[v]" -map '[v]' \
  -c:v libx264 -crf 18 -preset slow -pix_fmt yuv420p -movflags +faststart $OUT/film.mp4
# the GIF: the case opens and closes
ffmpeg -loglevel error -y -ss 11.2 -t 6.6 -i $OUT/film.mp4 -vf "fps=10,scale=480:-1:flags=lanczos,split[a][b];\
[a]palettegen=max_colors=96:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=5:diff_mode=rectangle" $OUT/film.gif
ls -l $OUT/film.mp4 $OUT/film.gif
