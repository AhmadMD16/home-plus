# Home+ 0.34.3 • Väder

Så här återskapar du jämförelsen i Linux med SDL2, Mesa, GCC, Python, Pillow och Node. Använd separata källkodskataloger hp342 (0.34.2) och hp343 (0.34.3) bredvid varandra. Kör från hp343 i en testmiljö med ledig lokal port 47823. Programmet körs mot simulerade webOS-tjänster och väderdata.

~~~bash
set -eu
export X="$(mktemp -d)"
cp -R tools/private-checks/art tools/private-checks/env.sh tools/private-checks/run-enabled "$X/"
cp tools/private-checks/weather-0343/*.{mk,c,sh,py} tools/private-checks/weather-0343/{demo-run,compare,inputs.json,run-enabled} "$X/"
for v in hp342 hp343
do
  make -C "../$v/service" all -j4
  make -C "../$v/native" -f Makefile -f "$X/bench.mk" perfhost WORK="$X"
done
make -C native -f Makefile -f "$X/demo.mk" demo WORK="$X"
mkdir -p "$X/frames" "$X/screens"
cp -R "$X/art" "$X/screens/"
cp "$X/inputs.json" "$X/screens/art/"
bash "$X/demo-run"
bash "$X/compare"
node tools/private-checks/upgrade.js ../hp342/service/build/linux/homeplus-service
node tools/private-checks/integration.js
~~~
