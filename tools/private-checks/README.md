# Home+ 0.34.2

See [weather-0342](weather-0342/README.md) for the new regression checks and timings. Run upgrade.js against the private 0.34.1 fix 1 service from the new branch. The historical commands below use the original hp341 tree.

# Historical checks for 0.34.1

Linux, GCC, SDL2, Mesa and the dependencies in the main README. Use sibling source directories hp-next (private 0.33.2), hp-tag (v0.34.0) and hp341 (this build). Begin in hp341. Use a fresh directory, with localhost port 47823 free. Never run these tests on a real TV.

~~~bash
set -eu
export X="$(mktemp -d)"
cp -R tools/private-checks/. "$X/"
for v in hp-next hp-tag hp341
do
 make -C "../$v/service" all -j4
 make -C "../$v/native" -f Makefile -f "$X/bench.mk" perfhost WORK="$X"
done
node tools/private-checks/upgrade.js ../hp-next/service/build/linux/homeplus-service
node tools/private-checks/integration.js
bash "$X/compare.sh"
~~~

The measured default runs are in results/default. Run python3 tools/private-checks/measure.py tools/private-checks/results/default for medians in ms by version and relative changes for 0.34.1 vs the other versions in percent. For the enabled runs create another temporary X, copy the same fixtures, copy run-enabled over run and execute only the first loop of compare.sh with hp341 hp-next hp-next hp341 hp341 hp-next. The CSV rows give timer, event, index, ms and two diagnostics (wall time: icons and controls, frame: focus and category, CPU: uploads counted via r_tex and rows). Older 0.33.2 output may use literal backslash-n, handled in measure.py. Images are simulated. The mixed emoji test builds in native with cc -O1 -Isrc -Ithird_party -Ithird_party/SDL2 test/mixed_test.c src/gfx.c -lm -o build/host/mixed.
