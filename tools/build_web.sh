#!/bin/bash
# Builds the browser version: web/build/ffweb.wasm and web/site/ (the page with the program inside).
# Needs: pip install ziglang (clang with a WebAssembly C library).
set -e
cd "$(dirname "$0")/.."
mkdir -p web/build web/site
python3 -m ziglang c++ -target wasm32-wasi -O2 -std=c++17 -fno-exceptions -fno-rtti -DFF_SIM -DFF_WEB \
  -Wall -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable \
  -I web -I FractalField web/main.cpp -o web/build/ffweb.wasm \
  -mexec-model=reactor -Wl,--export=ff_sp_get -Wl,--export=ff_sp_set -Wl,-z,stack-size=524288 -Wl,--strip-all
ls -la web/build/ffweb.wasm
# the page: index.html, app.js and the program as text (ffweb.wasm.js)
python3 - <<'PY'
import base64
b = open('web/build/ffweb.wasm','rb').read()
t = base64.b64encode(b).decode()
with open('web/site/ffweb.wasm.js','w') as f:
    f.write('// FRACTAL//FIELD compiled to WebAssembly (base64). Made by tools/build_web.sh from the sketch and web/main.cpp.\n')
    f.write('window.FFWEB_WASM =\n')
    for i in range(0, len(t), 160):
        f.write('"' + t[i:i+160] + '"' + (' +\n' if i + 160 < len(t) else ';\n'))
PY
cp web/index.html web/app.js web/site/
ls -la web/site
