# Home+ 0.33.0 performance build

Unofficial build of [Paolo Miraka’s Home+](https://github.com/pbalazaar/home-plus) based on [v0.33.0](https://github.com/pbalazaar/home-plus/releases/tag/v0.33.0), commit `e15f8f39fdaf6cf344f7d3ac02f1c255b1eef48d`. See the [MIT license](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).

[Download the test IPK](packages/perf-test/com.github.pbalazaar.homeplus_0.33.0_all.ipk?raw=true) · [SHA-256](packages/SHA256SUMS) · [Official release](https://github.com/pbalazaar/home-plus/releases/tag/v0.33.0)

This package uses the same ID and version as upstream 0.33.0. It can replace an existing installation. Some installers may reject a same-version install. Save the original package and record your preferences first. Removing Home+ can delete settings and logins. The upstream service requires root and may register a boot script on initial setup. This build has not been installed or tested on a physical TV.

## Changes

- Generate two sizes of control symbols at build time using the original antialiasing sampler.
- Reuse unchanged text textures during a settings rebuild, releasing unused textures when the rebuild ends.
- Process icon masks and cover blurs in row order and skip unnecessary work on background pixels.
- Clear to black directly when appropriate, simplify full-screen fades and reuse the compiled vertex shader.

Animation timings, translations and the background service are unchanged. The packaged launcher grew by about 84 KiB. Follow the [build instructions](CONTRIBUTING.md#building) with a C compiler installed on the build host. The Dockerfile includes one.

## Desktop benchmark

Each build used the same preview service, local assets, GCC 14.2 at -O2 and 1920 × 1080 offscreen rendering on Linux with Mesa llvmpipe. Run order alternated. Timings are medians across runs. Lower is better.

| Workload | Upstream | This build | Runs with lower time |
| --- | ---: | ---: | ---: |
| Process launch to first completed frame | 241.1 ms | 207.4 ms | 13/20 |
| Launch to frame with 14 app icons and 11 controls loaded | 496.5 ms | 432.3 ms | 14/20 |
| Horizontal navigation, mean per frame | 39.16 ms | 25.97 ms | 6/8 |
| Vertical navigation, mean per frame | 68.05 ms | 55.06 ms | 6/8 |
| Mixed navigation, mean per frame | 71.54 ms | 64.56 ms | 5/8 |
| Mixed navigation, p95 per frame | 131.33 ms | 132.63 ms | 3/8 |
| Control Center immediately after scrolling, mean per frame | 81.06 ms | 89.89 ms | 4/8 |
| Control Center after focus settled, mean per frame | 68.46 ms | 60.91 ms | 4/8 |
| Preparing 14 icons and covers, thread CPU | 42.95 ms | 21.36 ms | 29/30 |

The mixed sequence used 32 horizontal, 32 vertical, 24 Control Center and 24 settings frames. Each render advanced the animation by 1/60 s and waited for graphics completion. The process launch tests used a warm preview service and filesystem cache. The mixed sequence took 9.8% less time per frame on average in this test. Slow frames and Control Center varied across runs. Real TV performance, input latency and installation behavior still need hardware testing.

## Checks

All 60 pairs of preview screenshots matched exactly, including animation frames, Swedish text, stronger focus and higher contrast. All 70 symbol bitmaps and 126 icon inputs matched. The native tests, 43 service tests, 304 Node tests and package checks passed. AddressSanitizer and UBSan passed with leak detection disabled because the test environment prevented LeakSanitizer from running.
