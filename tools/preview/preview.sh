#!/usr/bin/env bash
# Renders the task screen to PNGs on your computer, no board needed.
# Needs: git, curl, cmake, a C++ compiler, python3 with Pillow.
# Usage: tools/preview/preview.sh   (images land in tools/preview/out/)
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p deps fonts out
[ -d deps/lvgl ] || git clone -q --depth 1 --branch v9.6.0 https://github.com/lvgl/lvgl deps/lvgl
[ -d deps/ArduinoJson ] || git clone -q --depth 1 https://github.com/bblanchon/ArduinoJson deps/ArduinoJson
[ -f fonts/nunito700.ttf ] || curl -sL -o fonts/nunito700.ttf https://fonts.gstatic.com/s/nunito/v32/XRXI3I6Li01BKofiOc5wtlZ2di8HDFwmRTM.ttf
[ -f fonts/nunito800.ttf ] || curl -sL -o fonts/nunito800.ttf https://fonts.gstatic.com/s/nunito/v32/XRXI3I6Li01BKofiOc5wtlZ2di8HDDsmRTM.ttf
[ -f fonts/fraunces600.ttf ] || curl -sL -o fonts/fraunces600.ttf "https://fonts.gstatic.com/s/fraunces/v40/6NUh8FyLNQOQZAnv9bYEvDiIdE9Ea92uemAk_WBq8U_9v0c2Wa0K7iN7hzFUPJH58nib1603gg7S2nfgRYIcaRyjDg.ttf"
[ -f fonts/notoemoji.ttf ] || curl -sL -o fonts/notoemoji.ttf https://fonts.gstatic.com/s/notoemoji/v65/bMrnmSyK7YY-MEu6aWjPDs-ar6uWaGWuob-Z0jwv.ttf
if [ ! -f deps/build/liblvgl.a ]; then
  cmake -S deps/lvgl -B deps/build -DLV_BUILD_CONF_PATH="$PWD/lv_conf.h" -DCONFIG_LV_BUILD_EXAMPLES=OFF -DCONFIG_LV_BUILD_DEMOS=OFF -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build deps/build --target lvgl -j 8 >/dev/null
fi
g++ -std=c++17 -O1 -Wno-deprecated-declarations -DLV_CONF_INCLUDE_SIMPLE -I. -Ideps/lvgl -Ideps/ArduinoJson/src \
  main.cpp deps/build/liblvgl.a deps/build/lib/liblvgl_thorvg.a -lm -lpthread -o deps/render
sed 's/"d":false/"d":true/g' sample.json > deps/alldone.json
deps/render large sample.json out/large.ppm 8E7CC3 Emma
deps/render large deps/alldone.json out/large-done.ppm 8E7CC3 Emma 0 celebrate
deps/render small sample.json out/small.ppm F28C6A Leo
deps/render round sample.json out/round.ppm 4FB3A9 Leo 2
python3 - <<'PY'
from PIL import Image, ImageDraw
import glob
for p in glob.glob('out/*.ppm'):
    im = Image.open(p).convert('RGBA')
    if 'round' in p:
        m = Image.new('L', im.size, 0); ImageDraw.Draw(m).ellipse((0, 0, 239, 239), fill=255)
        bg = Image.new('RGBA', im.size, (30, 30, 30, 255)); bg.paste(im, (0, 0), m)
        im = bg.resize((480, 480), Image.LANCZOS)
    im.save(p.replace('.ppm', '.png'))
PY
rm -f out/*.ppm
echo "Previews written to $(pwd)/out"
