#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
dlls="$(realpath "${1:?directory containing custom d3d12.dll and d3d12core.dll}")"
count="${2:-128}"
for dll in d3d12.dll d3d12core.dll; do test -f "$dlls/$dll"; cp "$dlls/$dll" .; done
"${CXX:-x86_64-w64-mingw32-g++}" -O3 -std=c++17 -static upload.cpp -o upload.exe -ld3d12 -ldxgi -ld3dcompiler
mkdir -p results
export WINEPREFIX="${WINEPREFIX:-$PWD/wine-prefix}"
export WINEDLLOVERRIDES="d3d12,d3d12core=n"
export NEUROVRAM_THREADS="${NEUROVRAM_THREADS:-6}"
for unique in 0 1; do
 for mode in 0 1 2 3; do
  for dedup in 0 1; do
   if [[ "$mode" == 0 && "$dedup" == 1 ]]; then continue; fi
   name="u${unique}-m${mode}-d${dedup}"
   env NEUROVRAM_UNIQUE_TEXTURES="$unique" NEUROVRAM_DEDUP="$dedup" NEUROVRAM_DX12=0 wine upload.exe "$count" "$mode" >"results/$name.txt" 2>"results/$name.log"
   cat "results/$name.txt"
  done
 done
done
python3 - <<'PY'
import json,re,pathlib
root=pathlib.Path("results")
print("unique mode dedup converted shared payload_MiB DXGI_delta_MiB saving_pct FPS p99_ms")
for u in (0,1):
    def load(m,d):
        s=(root/f"u{u}-m{m}-d{d}.txt").read_text()
        row=next(json.loads(l) for l in s.splitlines() if l.startswith('{"mode"'))
        fps=re.search(r"render_fps=([0-9.]+).*p99_ms=([0-9.]+)",s)
        if not fps: raise RuntimeError("Missing render result")
        return row,fps.groups()
    base,_=load(0,0)
    for m in range(4):
        for d in range(1 if m==0 else 2):
            r,f=load(m,d)
            saving=100*(1-r["delta"]/base["delta"]) if base["delta"]>0 else float("nan")
            print(u,m,d,r["converted"],r["shared"],round(r["payload"]/2**20,2),round(r["delta"]/2**20,2),round(saving,2),*f)
PY
