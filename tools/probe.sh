#!/bin/bash
# usage: tools/probe.sh "k=v,k=v" "k=v,..." ...   -> out/probe.png (grid, 4 per row)
cd "$(dirname "$0")/.."
[ sim/probe -nt sim/probe.cpp ] && [ sim/probe -nt FractalField/fractal.h ] && [ sim/probe -nt FractalField/scene.h ] && [ sim/probe -nt FractalField/render.h ] || g++ -std=c++17 -O2 -DFF_SIM -I sim -I FractalField -pthread sim/probe.cpp -o sim/probe 2>&1 | grep -E "error" | head
./sim/probe out/probe.ppm "$@"
python3 - <<'PY'
from PIL import Image
im = Image.open('out/probe.ppm'); n = im.height // 240; cols = min(4, n); rows = (n + cols - 1) // cols
sheet = Image.new('RGB', (cols * 324, rows * 244), (20, 20, 20))
for i in range(n): sheet.paste(im.crop((0, i * 240, 320, (i + 1) * 240)), ((i % cols) * 324 + 2, (i // cols) * 244 + 2))
sheet.save('out/probe.png')
PY
