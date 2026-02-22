# Changelog

All notable changes to SugarDisplay are documented here.

---

## [v1.1.0] — 2026-02-22

### Fixed

- **Glucose readings froze after startup** — `fetchData()` was calling `http.begin(url)` on an HTTPS Nightscout URL without a `WiFiClientSecure` client. On ESP32 this silently fails (returns `-1`), so only the initial reading from `setup()` was ever shown. Now uses `WiFiClientSecure` with `setInsecure()`, matching the pattern required for HTTPS on the ESP32 Arduino stack.

- **WiFi dropout caused permanent freeze** — if the router dropped the connection, `loop()` would silently skip all fetches forever with no recovery attempt. A WiFi watchdog is now run at the start of every loop cycle: on disconnect it calls `WiFi.begin()` and waits up to 15 seconds to reconnect before resuming normal operation.

---

## [v1.0.0] — 2026-02-21

### Initial public release

- Live glucose value in mmol/L with colour-coded status (green / yellow / red)
- 12-point history graph with reference lines
- Trend arrow with direction and delta
- 3-day weather forecast via Open-Meteo (free, no API key)
- Software-rotation landscape framebuffer (640×180) for the AXS15231 driver
- Custom Montserrat fonts, dark aero UI with glow effects
