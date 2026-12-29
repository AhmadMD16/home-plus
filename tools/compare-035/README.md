# Home+ launcher benchmark

[All timings](../../docs/v035/timings.csv) · [Raw samples](../../docs/v035/measurements.zip) · [Tested upstream source](https://github.com/pbalazaar/home-plus/tree/98be5f4b1b23466f31d16b673f25b3fefbe1d02f)

## What the numbers mean

This comparison uses pbalazaar’s v0.34.1 as the baseline. The fork originally branched from v0.34.0. Both native launchers were built with GCC 14.2 at -O2 on Debian 13. Both used the same already running 0.35.0 service with simulated webOS responses. This isolates the launcher and excludes service startup, network latency, input latency and physical TV hardware. We tested the shared controls with weather and prayer times disabled. The fork still shows its Smart Home button. Screenshots in the main README come from a separate session with widgets enabled.

The SDL2 test runs at 1920 × 1080 with Mesa software rendering, OpenGL ES 2.0 and four rendering threads. One untimed warm-up per version precedes four balanced blocks of eight full runs and eight blocks of eight startup-only runs. The order in each block is ABBA BAAB. A is upstream and B is this fork. All 48 starts and all 16 full runs per version are included.

- **First frame** starts immediately before process launch and ends after the first completed render. Placeholders can be visible. **Icons visible** also requires 14 loaded app logos and Control Center data.
- **Frame time** covers one update and render, including a wait for graphics work to finish. Animation time advances by a fixed 1/60 s per step. The 84 measured frames per run cover 24 horizontal, 24 vertical, 18 Control Center and 18 Settings frames. The resting Home frame, preparation and transitions between tests are excluded. Screenshots were disabled.
- **Median** and **p95** use pooled times in milliseconds. P95 uses nearest rank. Percentage change is 100 × (fork / original − 1), calculated before rounding. Negative is less time. The 95th percentile of the 1,344 frames fell from 44.15 to 34.80 ms. Of those frames, 771 and 639 respectively took longer than 16.67 ms. These are elapsed times on the test host, not TV frame drops.
- **Trade-offs** include horizontal p95 rising from 12.78 to 13.03 ms and a cached category switch taking 3.04 µs vs 2.50 µs of thread CPU time. Small differences may reflect host scheduling. The 10.8% memory saving applies only to allocated render targets, from 5,994,240 to 5,346,240 bytes. Separate live textures at the sample point grew from 1,355,923 bytes to about 1,384,600 bytes. Driver overhead and whole-process memory were not measured.

## Reproduce

Use an empty working directory on Linux, with Git, GCC, Make, SDL2, Mesa, libjpeg.so.62, OpenSSL 3 and zlib development packages, Bash, Node, Python 3 and curl. Keep local port 47823 free. The harness uses mock data. Never point it at a TV.

~~~bash
git clone --depth 1 -b v0.34.1 https://github.com/pbalazaar/home-plus.git original
git clone --depth 1 -b homeplus-0.35.0 https://github.com/AhmadMD16/home-plus.git dim35
test "$(git -C original rev-parse HEAD)" = 98be5f4b1b23466f31d16b673f25b3fefbe1d02f
cp -R dim35/tools/compare-035 versus
cp -R dim35/tools/private-checks/art versus/art
touch versus/art/inputhook
make -C dim35/service -j4 all
bash versus/test.sh
~~~

To recalculate the published figures without building, extract the 96 CSV files into a fresh directory and pass that directory to `python3 sum.py DIRECTORY original dim35`. The output gives the metric, both counts, both medians, percentage change in the median and both p95 times. The raw columns are type, action, step, milliseconds and two diagnostic fields. Wall rows count logos and controls. Frame rows identify focus and category. CPU rows count uploads and items.

## Checks for 0.35.0

The package check and 45 service tests passed. A simulated upgrade preserved layout, preferences and mock sign-ins. Mock Tuya tests include delayed switch and brightness updates, no repeated command and rejection. Two previously failing localization tests still flag hard-coded Swedish text in prayer settings. The physical remote, TV firmware and real cloud devices require separate testing.
