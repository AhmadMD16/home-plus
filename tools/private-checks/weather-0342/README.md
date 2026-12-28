# Home+ 0.34.2 • Väder

Så här återskapar du jämförelsen i Linux med SDL2, Mesa, GCC, Python, Pillow och Node. Använd separata källkodskataloger hp341 (0.34.1 fix 1) och hp342 (0.34.2) bredvid varandra. Kör från hp342 i en testmiljö med ledig lokal port 47823. Programmet körs mot simulerade webOS-tjänster och väderdata.

~~~bash
set -eu
export X="$(mktemp -d)"
cp -R tools/private-checks/art tools/private-checks/env.sh tools/private-checks/run-enabled "$X/"
cp tools/private-checks/weather-0342/*.{mk,c,sh,py} tools/private-checks/weather-0342/{demo-run,screen-check} "$X/"
for v in hp341 hp342
do
  make -C "../$v/service" all -j4
  make -C "../$v/native" -f Makefile -f "$X/bench.mk" perfhost WORK="$X"
done
make -C native -f Makefile -f "$X/demo.mk" demo WORK="$X"
mkdir -p "$X/frames" "$X/screens"
cp -R "$X/art" "$X/screens/"
bash "$X/demo-run"
bash "$X/compare-342.sh"
bash "$X/screen-check"
node tools/private-checks/upgrade.js ../hp341/service/build/linux/homeplus-service
node tools/private-checks/integration.js
~~~

Kör följande för att bara läsa av befintliga mätningar.

~~~bash
python3 tools/private-checks/weather-0342/measure-342.py tools/private-checks/weather-0342/results
~~~

Varje CSV-fil avser en process. Kolumnerna anger mätmetod, moment, index, millisekunder och två kontrollvärden. För totalraderna anger de två sista kolumnerna antalet bildrutor och texturuppladdningar. CPU-raden open_weather gäller själva knapphanteringen inklusive textrenderingen. Fälten forecast och fold mäter de första 15 respektive 12 bildrutorna. Resterande bildrutor i den gamla versionen redovisas under opening_tail och closing_tail. De ingår i totalsumman. Hjälpprogrammet räknar från en stilla vy fram till första bildrutan där render inte begär en ny bildruta.

Animeringen matas med ett tidssteg på 1/60 sekund. Varje ritning inväntar renderaren med r_finish. Total tid är testdatorns arbete för hela sekvensen utan väntan på en fysisk skärm. Den säger inget om fördröjningen från LG-fjärrkontrollen till TV-panelen. Klippet innehåller de riktiga renderade bilderna med paus på de stilla lägena och har inga ljudspår. Bild 031 är ett separat test av stor text och hög kontrast.
