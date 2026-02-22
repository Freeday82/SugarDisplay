#include "Arduino_GFX_Library.h"
#include "pins_config.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Wire.h>
#include <XPowersLib.h>
#include <math.h>
#include <time.h>

#include "Montserrat_Bold10pt7b.h"
#include "Montserrat_Bold24pt7b.h"
#include "Montserrat_Regular9pt7b.h"
#include "secrets.h" // local only — see secrets.h.example

// Weather: Open-Meteo (free, global, no API key)
// Edit WEATHER_LAT / WEATHER_LON in secrets.h to set your location
#define OPENMETEO_URL                                                          \
  "http://api.open-meteo.com/v1/forecast?latitude=" WEATHER_LAT                \
  "&longitude=" WEATHER_LON                                                    \
  "&daily=weather_code,temperature_2m_max,temperature_2m_min"                  \
  "&forecast_days=3&timezone=auto"

#define BG_COLOR 0x0000    // Deepest gray-black
#define PANEL_COLOR 0x10A2 // Softer #1A1A1A
#define TEXT_GRAY 0x7BEF
#define TEXT_WHITE 0xFFFF
#define GLUCOSE_RED 0xF800
#define GLUCOSE_GREEN 0x07E0
#define GLUCOSE_YELLOW 0xFFE0
#define DELTA_CYAN 0x07FF

#define LCD_WIDTH 180
#define LCD_HEIGHT 640

Arduino_DataBus *bus =
    new Arduino_ESP32QSPI(TFT_QSPI_CS, TFT_QSPI_SCK, TFT_QSPI_D0, TFT_QSPI_D1,
                          TFT_QSPI_D2, TFT_QSPI_D3);
Arduino_GFX *gfx =
    new Arduino_AXS15231(bus, TFT_QSPI_RST, 0, false, LCD_WIDTH, LCD_HEIGHT);
Arduino_Canvas *canvas = new Arduino_Canvas(640, 180, gfx);
PowersSY6970 PMU;

unsigned long lastFetchTime = 0;
unsigned long lastWeatherFetch = 0;
const unsigned long fetchInterval = 300000;
const unsigned long weatherInterval = 900000;

struct BloodSugarData {
  float mmol;
  String direction;
};
struct WeatherData {
  float tempMax;
  float tempMin;
  int code;
  String dayName;
};

BloodSugarData history[15];
int historyCount = 0;
WeatherData forecast[3];
bool weatherLoaded = false;
const char *ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 3600;
const int daylightOffset_sec = 3600;

uint16_t blendColor(uint16_t fg, uint16_t bg, uint8_t alpha) {
  uint32_t r = (((fg >> 11) * alpha) + ((bg >> 11) * (255 - alpha))) / 255;
  uint32_t g =
      ((((fg >> 5) & 0x3F) * alpha) + (((bg >> 5) & 0x3F) * (255 - alpha))) /
      255;
  uint32_t b = (((fg & 0x1F) * alpha) + ((bg & 0x1F) * (255 - alpha))) / 255;
  return (r << 11) | (g << 5) | b;
}

void rotationFlush() {
  uint16_t *fb = canvas->getFramebuffer();
  if (!fb)
    return;
  uint16_t row_buffer[180];
  gfx->startWrite();
  for (int x = 0; x < 640; x++) {
    for (int y = 0; y < 180; y++) {
      uint16_t color = fb[y * 640 + x];
      row_buffer[y] = (color << 8) | (color >> 8);
    }
    gfx->draw16bitBeRGBBitmap(0, 639 - x, row_buffer, 180, 1);
  }
  gfx->endWrite();
}

uint16_t getGlucoseColor(float val) {
  if (val < 3.0f || val > 9.0f)
    return GLUCOSE_RED;
  if ((val >= 3.0f && val < 4.0f) || (val > 7.5f && val <= 9.0f))
    return GLUCOSE_YELLOW;
  return GLUCOSE_GREEN;
}

void drawTrendArrow(int16_t x, int16_t y, String direction, uint16_t color) {
  int size = 32; // larger arrow
  int half = size / 2;
  uint16_t glowFaint = blendColor(color, PANEL_COLOR, 30);
  uint16_t glowMid = blendColor(color, PANEL_COLOR, 65);

  // Layer 1: wide outer glow (5px halo)
  for (int i = -5; i <= 5; i++)
    canvas->drawLine(x, y + i, x + size, y + i, glowFaint);
  // Layer 2: mid glow (3px)
  for (int i = -3; i <= 3; i++)
    canvas->drawLine(x, y + i, x + size, y + i, glowMid);
  // Layer 3: bright solid shaft (7px thick)
  if (direction == "Flat" || direction == "SingleUp" ||
      direction == "SingleDown" || direction == "") {
    for (int i = -3; i <= 3; i++)
      canvas->drawLine(x, y + i, x + size, y + i, color);
    // glowing arrowhead
    canvas->fillTriangle(x + size + 4, y, x + size - 6, y - 9, x + size - 6,
                         y + 9, glowMid);
    canvas->fillTriangle(x + size + 4, y, x + size - 6, y - 6, x + size - 6,
                         y + 6, color);
  } else if (direction == "FortyFiveUp") {
    for (int i = -3; i <= 3; i++)
      canvas->drawLine(x, y + half + i, x + size, y - half + i, color);
    canvas->fillTriangle(x + size + 3, y - half - 2, x + size - 9, y - half + 3,
                         x + size, y - half + 12, glowMid);
    canvas->fillTriangle(x + size + 3, y - half - 2, x + size - 7, y - half + 2,
                         x + size, y - half + 10, color);
  } else if (direction == "FortyFiveDown") {
    for (int i = -3; i <= 3; i++)
      canvas->drawLine(x, y - half + i, x + size, y + half + i, color);
    canvas->fillTriangle(x + size + 3, y + half + 2, x + size - 9, y + half - 3,
                         x + size, y + half - 12, glowMid);
    canvas->fillTriangle(x + size + 3, y + half + 2, x + size - 7, y + half - 2,
                         x + size, y + half - 10, color);
  } else {
    for (int i = -3; i <= 3; i++)
      canvas->drawLine(x, y + i, x + size, y + i, color);
    canvas->fillTriangle(x + size + 4, y, x + size - 6, y - 9, x + size - 6,
                         y + 9, glowMid);
    canvas->fillTriangle(x + size + 4, y, x + size - 6, y - 6, x + size - 6,
                         y + 6, color);
  }
}

void drawMdiSun(int x, int y, uint16_t c) {
  canvas->drawCircle(x, y, 4, c);
  canvas->drawCircle(x, y, 5, c);
  for (int i = 0; i < 8; i++) {
    float a = i * 3.14159 / 4.0;
    int px1 = x + cos(a) * 7.5;
    int py1 = y + sin(a) * 7.5;
    int px2 = x + cos(a) * 11;
    int py2 = y + sin(a) * 11;
    canvas->drawLine(px1, py1, px2, py2, c);
    float aP = a + 3.14159 / 2.0;
    canvas->drawLine(px1 + (cos(aP) > 0 ? 1 : -1), py1 + (sin(aP) > 0 ? 1 : -1),
                     px2 + (cos(aP) > 0 ? 1 : -1), py2 + (sin(aP) > 0 ? 1 : -1),
                     c);
  }
}

void drawMdiCloud(int x, int y, uint16_t c) {
  y -= 2;
  canvas->fillCircle(x - 6, y + 2, 5, c);
  canvas->fillCircle(x + 5, y + 3, 4, c);
  canvas->fillCircle(x, y - 3, 6, c);
  canvas->fillRect(x - 6, y + 1, 11, 7, c);
  canvas->fillCircle(x - 6, y + 2, 3, PANEL_COLOR);
  canvas->fillCircle(x + 5, y + 3, 2, PANEL_COLOR);
  canvas->fillCircle(x, y - 3, 4, PANEL_COLOR);
  canvas->fillRect(x - 5, y + 1, 9, 5, PANEL_COLOR);
  canvas->fillRect(x - 3, y - 1, 7, 6, PANEL_COLOR);
}
void drawMdiPartlyCloudy(int x, int y, uint16_t c) {
  int sx = x + 7, sy = y - 4;
  canvas->drawCircle(sx, sy, 3, c);
  canvas->drawCircle(sx, sy, 2, c);
  for (int i = 0; i < 8; i++) {
    float a = i * 3.14159 / 4.0;
    canvas->drawLine(sx + cos(a) * 4, sy + sin(a) * 4, sx + cos(a) * 6,
                     sy + sin(a) * 6, c);
  }
  drawMdiCloud(x - 2, y + 2, c);
}
void drawMdiRain(int x, int y, uint16_t c) {
  drawMdiCloud(x, y, c);
  y += 5;
  canvas->drawLine(x - 4, y + 3, x - 6, y + 6, c);
  canvas->drawLine(x - 3, y + 3, x - 5, y + 6, c);
  canvas->drawLine(x + 1, y + 3, x - 1, y + 6, c);
  canvas->drawLine(x + 2, y + 3, x, y + 6, c);
  canvas->drawLine(x + 6, y + 3, x + 4, y + 6, c);
  canvas->drawLine(x + 7, y + 3, x + 5, y + 6, c);
}
void drawMdiSnow(int x, int y, uint16_t c) {
  drawMdiCloud(x, y, c);
  y += 6;
  canvas->drawLine(x - 4, y + 2, x, y + 6, c);
  canvas->drawLine(x, y + 2, x - 4, y + 6, c);
  canvas->drawLine(x + 4, y + 2, x + 8, y + 6, c);
  canvas->drawLine(x + 8, y + 2, x + 4, y + 6, c);
}
void drawMdiLightning(int x, int y, uint16_t c) {
  drawMdiCloud(x, y, c);
  y += 5;
  canvas->fillTriangle(x + 3, y, x - 3, y + 5, x + 1, y + 5, c);
  canvas->fillTriangle(x + 1, y + 5, x - 3, y + 10, x + 2, y + 5, c);
}
// WMO weather code → icon (Open-Meteo uses WMO 4677 codes)
void drawLineIcon(int x, int y, int code) {
  uint16_t c = DELTA_CYAN;
  if (code == 0 || code == 1)
    drawMdiSun(x, y, c); // clear / mainly clear
  else if (code == 2)
    drawMdiPartlyCloudy(x, y, c); // partly cloudy
  else if (code == 3)
    drawMdiCloud(x, y, c);           // overcast
  else if (code >= 51 && code <= 67) // drizzle / rain
    drawMdiRain(x, y, c);
  else if (code >= 71 && code <= 77) // snow
    drawMdiSnow(x, y, c);
  else if (code >= 80 && code <= 82) // rain showers
    drawMdiRain(x, y, c);
  else if (code == 85 || code == 86) // snow showers
    drawMdiSnow(x, y, c);
  else if (code >= 95 && code <= 99) // thunderstorm
    drawMdiLightning(x, y, c);
  else if (code == 45 || code == 48) // fog
    drawMdiCloud(x, y, c);
  else
    drawMdiPartlyCloudy(x, y, c);
}

void drawVuGradientPanel(int x, int y, int w, int h, uint16_t startColor,
                         uint16_t endColor, int r) {
  for (int i = 0; i < h; i++) {
    uint8_t alpha = 255 - ((i * 255) / h);
    uint16_t c = blendColor(startColor, endColor, alpha);
    canvas->drawFastHLine(x + r, y + i, w - (r * 2), c);
  }
  canvas->fillRoundRect(x, y, w, h, r, 0x0000); // clear corners
  canvas->drawRoundRect(x, y, w, h, r, PANEL_COLOR);
}

void updateDisplay() {
  canvas->fillScreen(BG_COLOR); // Soft gradient-like ambient black

  // Panel — full screen, no border
  canvas->fillRect(0, 0, 640, 180, PANEL_COLOR);

  // GLUCOSE SECTION label (tiny pixel font)
  canvas->setFont(nullptr);
  canvas->setTextColor(TEXT_GRAY);
  canvas->setTextSize(1);
  canvas->setCursor(20, 22);
  canvas->print("GLUCOSE");

  if (historyCount > 0) {
    float currentMmol = history[0].mmol;
    uint16_t vColor = getGlucoseColor(currentMmol);
    char valStr[16];
    sprintf(valStr, "%.1f", currentMmol);

    canvas->setFont(&Montserrat_Bold24pt7b);
    uint16_t darkGlow =
        (vColor & 0xF800) ? 0x6000 : ((vColor & 0x07E0) ? 0x0300 : 0x6300);
    // Extra thick soft bloom layer
    canvas->setTextColor(darkGlow);
    for (int gx = -2; gx <= 2; gx++) {
      for (int gy = -2; gy <= 2; gy++) {
        canvas->setCursor(20 + gx, 80 + gy);
        canvas->print(valStr);
      }
    }
    canvas->setTextColor(vColor);
    canvas->setCursor(20, 80);
    canvas->print(valStr);

    canvas->setFont(nullptr);
    canvas->setTextColor(TEXT_GRAY);
    canvas->setTextSize(1);
    canvas->setCursor(20, 113);
    canvas->print("DELTA");

    float delta = history[0].mmol -
                  (historyCount > 1 ? history[1].mmol : history[0].mmol);
    char deltaStr[16];
    sprintf(deltaStr, delta >= 0 ? "+%.1f" : "%.1f", delta);
    canvas->setFont(&Montserrat_Bold10pt7b);
    canvas->setTextColor(DELTA_CYAN);
    canvas->setCursor(20, 145);
    canvas->print(deltaStr);
    drawTrendArrow(75, 139, history[0].direction, DELTA_CYAN);
  }

  // HISTORY SECTION
  canvas->setFont(nullptr);
  canvas->setTextColor(TEXT_GRAY);
  canvas->setTextSize(1);
  canvas->setCursor(155, 22);
  canvas->print("HISTORY");

  int gX = 155, gY = 40, gW = 275, gH = 120;

  // Background dot grid — slightly brighter for visibility
  for (int gx = gX + 8; gx < gX + gW - 4; gx += 16) {
    for (int gy = gY + 8; gy < gY + gH - 4; gy += 16) {
      canvas->drawPixel(gx, gy, 0x3186);
      canvas->drawPixel(gx + 1, gy, 0x2124); // faint neighbours for a soft blob
      canvas->drawPixel(gx, gy + 1, 0x2124);
    }
  }

  if (historyCount > 0) {
    float minVal = 3.0, maxVal = 10.0;
    for (int i = 0; i < historyCount; i++) {
      if (history[i].mmol < minVal)
        minVal = history[i].mmol;
      if (history[i].mmol > maxVal)
        maxVal = history[i].mmol;
    }
    float yScale = (float)(gH - 20) / (maxVal - minVal + 2);
    float xScale = (float)(gW - 20) / 11.0f;

    // Fixed reference lines at 2,4,6,8,10 mmol/L
    float refs[] = {2.0f, 4.0f, 6.0f, 8.0f, 10.0f};
    uint16_t rCols[] = {GLUCOSE_RED, GLUCOSE_RED, GLUCOSE_GREEN, GLUCOSE_YELLOW,
                        GLUCOSE_YELLOW};
    for (int j = 0; j < 5; j++) {
      int yR = gY + gH - 10 - (int)((refs[j] - (minVal - 1)) * yScale);
      if (yR < gY || yR > gY + gH)
        continue; // skip if out of bounds
      // solid faint line — extended 5px further left
      canvas->drawFastHLine(gX, yR, gW - 5,
                            blendColor(rCols[j], PANEL_COLOR, 45));
      // tiny label at LEFT edge (so newest dot doesn't cover it)
      canvas->setFont(nullptr);
      canvas->setTextSize(1);
      canvas->setTextColor(blendColor(rCols[j], PANEL_COLOR, 120));
      canvas->setCursor(gX + 2, yR - 3);
      canvas->printf("%d", (int)refs[j]);
    }

    // 3-layer glowing dots: wide corona → mid glow → bright core
    for (int i = 0; i < historyCount; i++) {
      int px = gX + gW - 10 - (int)(i * xScale);
      int py = gY + gH - 10 - (int)((history[i].mmol - (minVal - 1)) * yScale);
      uint16_t pColor = getGlucoseColor(history[i].mmol);

      // Layer 1: wide outer corona (very faint)
      canvas->fillCircle(px, py, 10, blendColor(pColor, PANEL_COLOR, 25));
      // Layer 2: mid glow
      canvas->fillCircle(px, py, 6, blendColor(pColor, PANEL_COLOR, 55));
      // Layer 3: bright solid core
      canvas->fillCircle(px, py, 3, pColor);
      // Layer 4: tiny white highlight for sparkle
      canvas->drawPixel(px - 1, py - 1, blendColor(0xFFFF, pColor, 180));
    }
  }

  // WEATHER SECTION
  canvas->setFont(nullptr);
  canvas->setTextColor(TEXT_GRAY);
  canvas->setTextSize(1);
  canvas->setCursor(470, 22);
  canvas->print("SCHACHEN LU");

  if (weatherLoaded) {
    for (int i = 0; i < 3; i++) {
      int wY = 70 + (i * 40);
      canvas->setFont(&Montserrat_Regular9pt7b);
      canvas->setTextColor(TEXT_WHITE);
      canvas->setCursor(470, wY);
      canvas->print(i == 0 ? "Tdy" : (i == 1 ? "Sun" : "Mon"));
      drawLineIcon(525, wY - 4, forecast[i].code);
      canvas->setFont(&Montserrat_Bold10pt7b);
      canvas->setTextColor(TEXT_WHITE);
      canvas->setCursor(550, wY);
      canvas->printf("%.0f", forecast[i].tempMax);
      canvas->drawCircle(canvas->getCursorX() + 2, wY - 10, 2, TEXT_WHITE);
      canvas->setFont(&Montserrat_Regular9pt7b);
      canvas->setTextColor(TEXT_GRAY);
      canvas->setCursor(585, wY);
      canvas->printf("%.0f", forecast[i].tempMin);
      canvas->drawCircle(canvas->getCursorX() + 2, wY - 8, 1, TEXT_GRAY);
    }
  } else {
    canvas->setTextColor(TEXT_GRAY);
    canvas->setCursor(470, 80);
    canvas->print("Loading...");
  }
  rotationFlush();
}

void fetchData() {
  if (WiFi.status() != WL_CONNECTED)
    return;

  // Nightscout is HTTPS — must use WiFiClientSecure
  WiFiClientSecure sc;
  sc.setInsecure(); // skip cert validation (self-hosted instances often use
                    // self-signed certs)
  HTTPClient http;
  http.begin(sc, NIGHTSCOUT_ENTRIES_URL);
  http.setTimeout(10000);
  int code = http.GET();
  Serial.printf("Nightscout GET: %d\n", code);
  if (code == 200) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream());
    if (!err) {
      historyCount = 0;
      for (JsonObject entry : doc.as<JsonArray>()) {
        if (historyCount < 12 && entry.containsKey("sgv") &&
            entry["sgv"].as<float>() > 0) {
          float sgvRaw = entry["sgv"].as<float>();
          history[historyCount].mmol =
              sgvRaw > 30.0f ? sgvRaw / 18.0182f : sgvRaw;
          history[historyCount].direction = entry["direction"].as<String>();
          historyCount++;
        }
      }
      if (historyCount > 0)
        Serial.printf("Nightscout: %d readings, latest %.1f mmol\n",
                      historyCount, history[0].mmol);
    } else {
      Serial.printf("Nightscout parse error: %s\n", err.c_str());
    }
  }
  http.end();
}

void fetchWeather() {
  if (WiFi.status() == WL_CONNECTED) {
    // Open-Meteo: free, global, no API key, ~300 byte response
    HTTPClient h;
    h.begin(OPENMETEO_URL);
    h.setTimeout(10000);
    int code = h.GET();
    Serial.printf("Open-Meteo GET: %d\n", code);
    if (code == 200) {
      JsonDocument doc;
      DeserializationError err = deserializeJson(doc, h.getString());
      if (!err && doc["daily"]["time"].is<JsonArray>() &&
          doc["daily"]["time"].as<JsonArray>().size() >= 3) {
        for (int i = 0; i < 3; i++) {
          forecast[i].tempMax =
              doc["daily"]["temperature_2m_max"][i].as<float>();
          forecast[i].tempMin =
              doc["daily"]["temperature_2m_min"][i].as<float>();
          forecast[i].code = doc["daily"]["weather_code"][i].as<int>();
          Serial.printf("Day%d: %.1f/%.1f wmo=%d\n", i, forecast[i].tempMax,
                        forecast[i].tempMin, forecast[i].code);
        }
        weatherLoaded = true;
      } else {
        Serial.printf("Open-Meteo parse err: %s\n", err.c_str());
      }
    } else {
      Serial.printf("Open-Meteo failed: %d\n", code);
    }
    h.end();
  }
}

void setup() {
  Wire.begin(TOUCH_IICSDA, TOUCH_IICSCL);
  if (PMU.init(Wire, TOUCH_IICSDA, TOUCH_IICSCL, SY6970_SLAVE_ADDRESS)) {
    PMU.disableStatLed();
    PMU.disableOTG();
  }
  pinMode(TFT_BL, OUTPUT);
  ledcAttachPin(TFT_BL, 1);
  ledcSetup(1, 2000, 8);
  ledcWrite(1, 255);
  gfx->begin();
  gfx->fillScreen(0x0000);
  canvas->begin(GFX_SKIP_OUTPUT_BEGIN);
  canvas->setRotation(0);
  canvas->fillScreen(BG_COLOR);
  canvas->setFont(&Montserrat_Regular9pt7b);
  canvas->setTextColor(TEXT_WHITE);
  canvas->setCursor(30, 90);
  canvas->print("Connecting WiFi...");
  rotationFlush();
  WiFi.begin(SSID_NAME, SSID_PASSWORD);
  while (WiFi.status() != WL_CONNECTED)
    delay(500);
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  canvas->fillScreen(BG_COLOR);
  canvas->setCursor(30, 90);
  canvas->print("WiFi Connected...");
  rotationFlush();
  fetchWeather();
  fetchData();
  updateDisplay();
}

void loop() {
  // WiFi watchdog: reconnect silently if dropped
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi lost — reconnecting...");
    WiFi.disconnect();
    WiFi.begin(SSID_NAME, SSID_PASSWORD);
    // Wait up to 15 s for reconnect; skip fetch this cycle if it fails
    for (int i = 0; i < 15 && WiFi.status() != WL_CONNECTED; i++)
      delay(1000);
    if (WiFi.status() == WL_CONNECTED)
      Serial.println("WiFi reconnected");
    else {
      Serial.println("WiFi reconnect failed — retrying next cycle");
      delay(1000);
      return;
    }
  }

  unsigned long now = millis();
  bool up = false;
  if (now - lastFetchTime >= fetchInterval || lastFetchTime == 0) {
    lastFetchTime = now;
    fetchData();
    up = true;
  }
  if (now - lastWeatherFetch >= weatherInterval || lastWeatherFetch == 0) {
    lastWeatherFetch = now;
    fetchWeather();
    up = true;
  }
  if (up)
    updateDisplay();
  delay(1000);
}
