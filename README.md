# SugarDisplay

![Version](https://img.shields.io/badge/version-v1.1.0-blue)

A real-time blood glucose monitor for the **LilyGo T-Display S3 Long** (ESP32-S3).  
Fetches data from [Nightscout](https://nightscout.github.io/), displays your current glucose value, trend arrow, history graph, and a 3-day weather forecast — all on a sleek 640×180 landscape display.

![SugarDisplay running on T-Display S3 Long](docs/preview.jpg)

---

## Features

- 🩸 **Live glucose value** in mmol/L with colour-coded status (green / yellow / red)
- 📈 **History graph** — last 12 readings as glowing dots with reference lines at 2, 4, 6, 8, 10 mmol/L
- ↗️ **Trend arrow** — direction and delta from previous reading
- 🌤️ **3-day weather forecast** via [Open-Meteo](https://open-meteo.com) (free, no API key, worldwide)
- 🎨 Smooth dark UI with glow effects and custom Montserrat fonts
- 🔄 Auto-refresh: glucose every 5 min, weather every 15 min

---

## Hardware

| Component | Details |
|---|---|
| **Display board** | [LilyGo T-Display S3 Long](https://www.lilygo.cc/products/t-display-s3-long) |
| **Chip** | ESP32-S3, 240 MHz, 8 MB PSRAM |
| **Display** | 1.47" 172×320 IPS (driven as 640×180 landscape via software rotation) |
| **USB** | USB-C (programming + power) |

---

## Prerequisites

### Software

- [Visual Studio Code](https://code.visualstudio.com/)
- [PlatformIO IDE extension](https://platformio.org/install/ide?install=vscode) for VS Code
- Git (optional, for cloning)

### Accounts / Services

- A running [Nightscout](https://nightscout.github.io/) instance (self-hosted or cloud)
- No weather API account needed — [Open-Meteo](https://open-meteo.com) is completely free

---

## Installation

### 1. Clone or download the project

```bash
git clone https://github.com/YOUR_USERNAME/SugarDisplay.git
cd SugarDisplay
```

Or download the ZIP from GitHub and extract it.

### 2. Open in VS Code

```
File → Open Folder → select the SugarDisplay folder
```

PlatformIO will automatically detect the `platformio.ini` and offer to install dependencies.

### 3. Configure your credentials

Copy the example secrets file:

```bash
cp include/secrets.h.example include/secrets.h
```

Then open `include/secrets.h` and fill in your values:

```cpp
// WiFi
#define SSID_NAME     "YourWiFiNetwork"
#define SSID_PASSWORD "YourWiFiPassword"

// Nightscout — replace with your own instance URL
#define NIGHTSCOUT_ENTRIES_URL \
  "https://your-nightscout.fly.dev/api/v1/entries.json?count=12"

// Weather location — find coordinates at https://open-meteo.com
#define WEATHER_LAT "47.0360"   // your latitude
#define WEATHER_LON "8.1448"    // your longitude
```

> **Note:** `secrets.h` is listed in `.gitignore` and will never be committed to git.

### 4. Install PlatformIO libraries

PlatformIO installs all dependencies automatically on first build. They are listed in `platformio.ini`:

- `ArduinoJson`
- `GFX Library for Arduino`
- `HTTPClient`, `WiFi`, `WiFiClientSecure`
- `XPowersLib`

### 5. Build and upload

Connect your T-Display S3 Long via USB-C, then in VS Code:

- Click the **✔ Build** button (bottom toolbar) to verify the code compiles
- Click the **→ Upload** button to flash it to the board

Or use the terminal:

```bash
pio run --target upload
```

### 6. Monitor serial output (optional)

Click the **🔌 Serial Monitor** button in VS Code (115200 baud) to see connection status and weather fetch results:

```
Connecting WiFi...
Open-Meteo GET: 200
Day0: 11.8/4.8 wmo=3
Day1: 13.1/7.4 wmo=80
Day2: 14.2/6.0 wmo=3
```

---

## Nightscout setup

Your Nightscout URL should point to the entries JSON endpoint:

```
https://YOUR_SITE/api/v1/entries.json?count=12
```

The display reads:

- `sgv` — sensor glucose value (converts mg/dL → mmol/L automatically if >30)
- `direction` — trend direction (`Flat`, `FortyFiveUp`, `FortyFiveDown`, `SingleUp`, `SingleDown`, etc.)

No Nightscout API token is required if your site is set to `AUTH_DEFAULT_ROLES=readable`.

---

## Glucose colour coding

| Range | Colour |
|---|---|
| < 3.0 or > 9.0 mmol/L | 🔴 Red |
| 3.0–4.0 or 7.5–9.0 mmol/L | 🟡 Yellow |
| 4.0–7.5 mmol/L | 🟢 Green |

---

## Weather

Weather is provided by [Open-Meteo](https://open-meteo.com):

- ✅ 100% free, no account or API key required
- ✅ Works worldwide — just set your latitude/longitude
- ✅ Tiny response (~300 bytes), fast and reliable on ESP32

Set your location in `secrets.h`:

```cpp
#define WEATHER_LAT "51.5074"  // London, UK
#define WEATHER_LON "-0.1278"
```

Find your coordinates at [open-meteo.com](https://open-meteo.com) or [latlong.net](https://www.latlong.net/).

---

## Project structure

```
SugarDisplay/
├── src/
│   └── main.cpp              # Main application
├── include/
│   ├── secrets.h             # Your credentials (gitignored!)
│   ├── secrets.h.example     # Template — copy and fill in
│   ├── pins_config.h         # T-Display S3 Long pin definitions
│   ├── Montserrat_Bold10pt7b.h
│   ├── Montserrat_Bold24pt7b.h
│   └── Montserrat_Regular9pt7b.h
├── lib/
│   └── Arduino_GFX-1.3.7/   # Bundled GFX library with AXS15231 driver
├── platformio.ini            # PlatformIO project config
├── .gitignore
└── README.md
```

---

## Troubleshooting

| Problem | Solution |
|---|---|
| Black screen after upload | Hold BOOT button while pressing RST, then re-upload |
| Weather shows "Loading..." | Check Serial Monitor — Open-Meteo GET code should be 200 |
| No glucose data | Verify your Nightscout URL is correct and reachable |
| WiFi won't connect | Double-check SSID/password in `secrets.h` |
| Compile error about `secrets.h` | Make sure you copied `secrets.h.example` → `secrets.h` |

---

## Pushing to GitHub

### First time setup

1. Create a new repository on [github.com](https://github.com/new)  
   - Name: `SugarDisplay`  
   - Visibility: Public  
   - **Do NOT** initialise with README (you already have one)

2. In your terminal, from the `SugarDisplay_public` folder:

```bash
git init
git add .
git commit -m "Initial commit: SugarDisplay for LilyGo T-Display S3 Long"
git branch -M main
git remote add origin https://github.com/YOUR_USERNAME/SugarDisplay.git
git push -u origin main
```

1. Verify on GitHub that `include/secrets.h` is **not** listed in the files — only `secrets.h.example` should be there.

### Subsequent updates

```bash
git add .
git commit -m "describe your change"
git push
```

---

## License

MIT — free to use, modify, and share. A credit or star is always appreciated! ⭐

---

## Credits

- [LilyGo](https://www.lilygo.cc/) for the T-Display S3 Long hardware
- [Nightscout Project](https://nightscout.github.io/) for the open-source CGM platform
- [Open-Meteo](https://open-meteo.com) for free global weather data
- [Arduino GFX Library](https://github.com/moononournation/Arduino_GFX) by moononournation
