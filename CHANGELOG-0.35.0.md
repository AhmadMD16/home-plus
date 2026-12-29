# Home+ 0.35.0

## New since 0.34.4

- Open a Smart Life room from the top bar. Toggle lights, fans and plugs, dim a compatible light, choose its colour or turn off the room’s lights. Use demo mode without an account.
- See the next prayer and daily timetable. Choose a city, configurable reminders, sound, placement and overlays.
- Confirm delayed Tuya power and brightness updates without reopening the panel. The simulated 100% → 90% → 80% sequence passed, including out-of-order replies.
- Reuse blur buffers and prepared icons, look up cached text faster and avoid drawing pixels hidden by opaque glass interiors.

## Retained from earlier fork releases

The five-day forecast, per-input visibility, custom HDMI names, date formats, app wraparound, YouTube favourites, Top Shelf timing and looping, saver options and local backup remain available.

## Validation

The package check, 45 service tests and a simulated upgrade passed. [Compare the desktop performance results with upstream](tools/compare-035/README.md). Two localization checks still flag Swedish prayer labels. Physical TV and live-device validation remain open.
