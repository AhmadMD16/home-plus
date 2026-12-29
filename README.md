<div align="center">

# Home+ · 0.35.0

**A home screen for rooted LG webOS TVs with weather, prayer times and Smart Life controls.**

[**Download HomePlus-0.35.0.ipk**](https://github.com/AhmadMD16/home-plus/releases/download/homeplus-0.35.0/HomePlus-0.35.0.ipk) &nbsp; · &nbsp; [Install](#installation) &nbsp; · &nbsp; [Benchmarks](#performance) &nbsp; · &nbsp; [Changelog](CHANGELOG-0.35.0.md)

[![Home+ showing app navigation, the five-day forecast, prayer times and a dimmable light](docs/v035/preview.gif)](docs/v035/home.jpg)

*Native desktop preview with Swedish labels, sample weather and demo devices. Playback timing edited for the tour.*

[Full-resolution still](docs/v035/home.jpg) · [SHA-256](packages/SHA256SUMS) · [Original Home+ by pbalazaar](https://github.com/pbalazaar/home-plus)

</div>

Move up from your apps to see the next prayer, check the weekend forecast or turn down the lights before a film. Press **OK** to open a panel and **Back** to return to your apps.

This independent fork builds on Paolo Miraka’s [Home+ v0.34.0](https://github.com/pbalazaar/home-plus/tree/v0.34.0). The ad-free launcher, app switcher, Control Center, media integrations, wallpapers and accessibility controls come from the original project.

## Three panels above your apps

| Prayer times | Five-day weather | Smart Life |
|:---:|:---:|:---:|
| [![Next prayer, countdown and daily schedule](docs/v035/prayer.jpg)](docs/v035/prayer.jpg) | [![Weather with daily rain chances and temperatures](docs/v035/forecast.jpg)](docs/v035/forecast.jpg) | [![Room with a dimmer, lights, plug and fan](docs/v035/room.jpg)](docs/v035/room.jpg) |
| See the next prayer and the time remaining. Open the full schedule for the day. | Check highs, lows and rain chances. Use **Up** and **Down** to select a day. | Change rooms, toggle devices, dim the main light, pick a colour or turn off the room’s lights. |

**Prayer reminders.** Under **Settings → General → Bönetider**, choose a city and whether to show the Home widget or notifications over apps. Select reminders 15, 10, 5 or 1 minute before prayer and at prayer time. Choose a corner, sound and a duration of 3, 5 or 10 seconds. Preview the notification before saving. Jönköping uses [Råslättsmoskén](https://www.islamjkpg.se/) with a bundled 2026 timetable. Other cities use [AlAdhan](https://aladhan.com/) with the Muslim World League method. Check the times against your local mosque.

**Weather.** Choose a city during setup or later under **General → Weather**. The forecast opens below the weather button and follows Reduce Motion. City search and weather data use [Open-Meteo](https://open-meteo.com/) and GeoNames.

**Smart Life.** Try the panel in demo mode first. Real controls require a compatible Tuya cloud project. Use **Left/Right** on the first dimmable light or drag its slider, then confirm with **OK**. The widget shows the requested brightness immediately. If Tuya initially returns the previous value, Home+ checks the selected device again without resending the command. An unconfirmed state displays **Okänd** (unknown). Press **OK** on the room name to refresh. [Set up Smart Life](tools/smart-life/README.md)

## What this fork adds

| Area | Original v0.34.1 | This fork · 0.35.0 |
|---|---|---|
| Top bar | Clock and system controls | Optional date, weather, prayer countdown and a Smart Life panel |
| Home automation | No built-in Tuya panel | Up to 20 rooms and 5 devices per room, including compatible lights, plugs and fans |
| App navigation | Standard grid navigation | Optional wrap between the first and last app |
| TV inputs | Inputs row | Choose each HDMI shortcut and Live TV separately. Set Home+-only HDMI names without changing input routing |
| Top Shelf | Automatic or manual rotation | Choose 5 seconds, 10 seconds or Off. Loop recommendations or stop at the last card |
| YouTube | Recommendations from subscriptions | Prioritise favourite channels while keeping the others in the list |
| Idle display | Dimming and black screen | Additional Screen Off and TV saver / Aerial requests on supported TVs |
| Backup | Local settings | Export and restore layout, selected preferences and Control Center configuration without sign-in details |

Find input visibility, recommendations and saver options under **Display & OLED**. Open **General** for date formats, wraparound, HDMI labels and backup. YouTube favourites are under **Accounts**.

## Performance

![Percentage of time saved for the first frame, changing rows, Settings and overall p95](docs/v035/timing.svg)

**The first frame took 16.4% less time.** Across navigation, Control Center and Settings, the median frame took **8.7% less time** and the 95th percentile fell **21.2%**. That last figure measures the slower end of the frame times.

| Desktop measurement | Original v0.34.1 | This fork | Time saved |
|---|---:|---:|---:|
| First frame | 103.91 ms | 86.92 ms | **16.4%** |
| All 14 app logos visible | 140.15 ms | 131.90 ms | **5.9%** |
| Navigation overall | 14.11 ms | 13.05 ms | **7.5%** |
| Moving between rows | 18.38 ms | 15.70 ms | **14.6%** |
| Moving sideways | 10.41 ms | 10.16 ms | **2.3%** |
| Settings | 33.47 ms | 28.85 ms | **13.8%** |
| Control Center | 18.93 ms | 18.58 ms | **1.9%** |
| All motion frames · p95 | 44.15 ms | 34.80 ms | **21.2%** |

The renderer reuses blur buffers, skips hidden pixels, indexes cached text and precomputes icon masks. Render targets use **648,000 fewer bytes (10.8%)**. Other live textures grew by about 29 kB. A cached category switch took 0.54 µs more CPU time and sideways p95 rose by 0.26 ms.

**Test conditions.** 48 launches and 1,344 motion frames per version on the same Linux machine with software rendering, a shared mock service, and weather and prayer widgets disabled. Times are medians unless labelled p95. These results describe the desktop test. Actual LG TV frame rates and remote response times still need hardware testing.

[Reproduce the comparison](tools/compare-035/README.md) · [See every result](docs/v035/timings.csv) · [Download raw measurements](docs/v035/measurements.zip)

## Installation

> [!IMPORTANT]
> This is an unofficial build for an **already rooted LG TV** with the [Homebrew Channel](https://github.com/webosbrew/webos-homebrew-channel). It uses the same app ID as upstream and replaces an existing Home+ installation. The background service uses root privileges and can configure startup. Install only if you trust the source.

1. If your version supports it, open **Settings → General → Backup and restore → Export settings**. Keep a separate copy of the backup and your previous installer. The backup omits account credentials, Smart Life keys and prayer preferences.
2. Download [HomePlus-0.35.0.ipk](https://github.com/AhmadMD16/home-plus/releases/download/homeplus-0.35.0/HomePlus-0.35.0.ipk) and compare its [SHA-256](packages/SHA256SUMS).
3. In [webOS Dev Manager](https://github.com/webosbrew/dev-manager-desktop), select your TV, then **Apps → Install** and select the IPK. Stop if asked to erase app data.
4. Open Home+ manually. Check the remote, app launching and return path to LG Home before choosing a default launcher. Keep LG Home selected while testing.
5. For future versions of this fork, use [this repository’s releases](https://github.com/AhmadMD16/home-plus/releases). The built-in updater and the standard Homebrew listing point to upstream.

The original project targets webOS 4 and later. Available overlays, screensavers and Home button options vary by firmware. [Upstream compatibility reports](https://github.com/pbalazaar/home-plus/blob/v0.34.1/COMPATIBILITY.md) describe the original build. New prayer and Smart Life controls include Swedish-only labels. Two existing localization checks flag prayer strings.

## Privacy and project credits

Weather and prayer features use the selected city or coordinates to retrieve local data. Smart Life sends requests to Tuya when you open or refresh a room or issue a command. Keep your local configuration, backup and logs private. No Tuya account is needed for demo mode.

Created by [Paolo Miraka · pbalazaar](https://github.com/pbalazaar/home-plus). This fork is maintained by [AhmadMD16](https://github.com/AhmadMD16) under the [MIT licence](LICENSE). Thanks to the original contributors and the webOS Homebrew community.

[Original project guide](https://github.com/pbalazaar/home-plus/blob/v0.34.0/README.md) · [Build instructions](CONTRIBUTING.md) · [Previous fork documentation](README-0.34.4.md)
