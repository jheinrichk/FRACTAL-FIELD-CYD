#!/bin/bash
# usage: tools/sheet.sh [tier] [seconds]  -> out/presets.png
cd "$(dirname "$0")/.."
g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-function -Wno-unused-variable -DFF_SIM -I sim -I FractalField -pthread sim/sheet.cpp -o sim/sheet 2>&1 | grep -E "error|warning" | head -30
./sim/sheet out/presets.ppm ${1:-0} ${2:-0} 2>&1 | tail -32
python3 - <<'PY'
from PIL import Image
im = Image.open('out/presets.ppm')
W,H=320,240
sheet = Image.new('RGB', (W*5+6*4, H*6+7*4), (20,20,20))
for i in range(29):
    sheet.paste(im.crop((0, i*H, W, (i+1)*H)), (4+(i%5)*(W+4), 4+(i//5)*(H+4)))
sheet.save('out/presets.png')
a = sheet.crop((0,0,sheet.width, 3*(H+4)+4)); b = sheet.crop((0,3*(H+4),sheet.width, sheet.height))
a.save('out/presets_a.png'); b.save('out/presets_b.png')
PY
