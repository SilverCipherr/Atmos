#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Wire.h>
#include <math.h>
#include <time.h>

#include <Adafruit_BME280.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// =====================================================
// 1. USER CONFIGURATION
// =====================================================

const char *WIFI_SSID = "YOUR_WIFI_SSID";
const char *WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

// Default location: Dhaka, Bangladesh
#define LATITUDE 23.8103
#define LONGITUDE 90.4125

const char *TIMEZONE = "Asia/Dhaka";
const char *POSIX_TIMEZONE = "<+06>-6";

// ThingSpeak Write API Key (keep private in firmware only)
const char *THINGSPEAK_WRITE_API_KEY = "YOUR_WRITE_API_KEY";

// =====================================================
// 2. PIN CONFIGURATION
// =====================================================

#define OLED_SDA 21
#define OLED_SCL 22

#define LED_RED 25
#define LED_GREEN 26
#define LED_BLUE 27

#define BUZZER_PIN 18
#define BUTTON_PIN 19

// =====================================================
// 3. DISPLAY AND SENSOR
// =====================================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

Adafruit_BME280 bme;

bool oledReady = false;
bool bmeReady = false;
volatile bool bootScreenActive = false;
volatile bool animTaskRunning = false;
volatile int loadingProgress = 0;
const char *volatile loadingStatus = "Starting";
String bmeErrorDetail = "";

// =====================================================
// 4. TIMERS
// =====================================================

const unsigned long WEATHER_INTERVAL = 15UL * 60UL * 1000UL;
const unsigned long SENSOR_INTERVAL = 2000;
const unsigned long DISPLAY_INTERVAL = 500;
const unsigned long WIFI_INTERVAL = 15000;
const unsigned long THINGSPEAK_INTERVAL = 16000;

unsigned long lastWeatherFetch = 0;
unsigned long lastSensorRead = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastWifiAttempt = 0;
unsigned long lastButtonChange = 0;
unsigned long lastThingSpeakUpload = 0;
bool thingSpeakUploadAttempted = false;

// =====================================================
// 5. SCREEN NAVIGATION
// =====================================================

int currentScreen = 0;
const int TOTAL_SCREENS = 7;

bool lastButtonState = HIGH;
bool buttonState = HIGH;

// =====================================================
// 6. ROOM SENSOR DATA
// =====================================================

float roomTemp = NAN;
float roomHumidity = NAN;
float roomPressure = NAN;

// Temperature thresholds
const float COOL_TEMP = 25.0;
const float HOT_TEMP = 30.0;

// =====================================================
// 7. WEATHER DATA
// =====================================================

float currentTemp = NAN;
float feelsLike = NAN;
float outdoorHumidity = NAN;
float windSpeed = NAN;
int currentWeatherCode = -1;

float tomorrowMin = NAN;
float tomorrowMax = NAN;
float tomorrowRain = NAN;
int tomorrowWeatherCode = -1;

// =====================================================
// 8. AIR QUALITY DATA
// =====================================================

float currentAQI = NAN;
float currentPM25 = NAN;
float currentPM10 = NAN;
float currentOzone = NAN;

float tomorrowAQIMax = NAN;
float tomorrowAQIAvg = NAN;
float tomorrowPM25Avg = NAN;

String currentAQICategory = "No data";
String tomorrowAQICategory = "No data";

// =====================================================
// 9. ALERT DATA
// =====================================================

String alertMessage = "Checking forecast...";
String alertLevel = "WAIT";

bool weatherAvailable = false;
bool airAvailable = false;
bool clockSynced = false;
bool initialFetchDone = false;

String lastWeatherError = "";
String lastAirError = "";

// =====================================================
// 10. BUZZER CONFIGURATION
// =====================================================

#define BUZZER_CHANNEL 0
#define BUZZER_FREQUENCY 2200
#define BUZZER_RESOLUTION 8
#define BUZZER_SOFT_DUTY 50
#define BUTTON_TONE_FREQ 1800

bool buzzerBeeping = false;
bool buttonToneActive = false;
bool hotActive = false;
unsigned long buzzerStart = 0;
unsigned long buttonToneStart = 0;
unsigned long lastBeepTime = 0;
const unsigned long BEEP_DURATION = 180;
const unsigned long BEEP_INTERVAL = 700;
const unsigned long BUTTON_TONE_DURATION = 35;

// Forward declarations
void calculateWeatherAlert(JsonDocument &doc);
void updateDisplay();

// =====================================================
// 11. HELPER FUNCTIONS
// =====================================================

bool validNumber(float value) { return isfinite(value); }

String numberText(float value, int decimals = 1) {
  if (!validNumber(value))
    return "--";
  return String(value, decimals);
}

String aqiCategory(float aqi) {

  if (!validNumber(aqi))
    return "No data";

  if (aqi <= 50)
    return "Good";
  if (aqi <= 100)
    return "Moderate";
  if (aqi <= 150)
    return "Sensitive";
  if (aqi <= 200)
    return "Unhealthy";
  if (aqi <= 300)
    return "Very Unhealthy";

  return "Hazardous";
}

String weatherDescription(int code) {

  if (code == 0)
    return "Clear sky";
  if (code == 1)
    return "Mainly clear";
  if (code == 2)
    return "Partly cloudy";
  if (code == 3)
    return "Cloudy";

  if (code == 45 || code == 48)
    return "Fog";

  if (code >= 51 && code <= 57)
    return "Drizzle";

  if (code >= 61 && code <= 67)
    return "Rain";

  if (code >= 71 && code <= 77)
    return "Snow";

  if (code >= 80 && code <= 82)
    return "Rain showers";

  if (code >= 85 && code <= 86)
    return "Snow showers";

  if (code == 95)
    return "Thunderstorm";

  if (code == 96 || code == 99)
    return "Storm + hail";

  return "Unknown";
}

// =====================================================
// 12. OLED HELPER
// =====================================================

void beginScreen(String title) {

  if (!oledReady)
    return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);

  display.println(title);
  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);
}

void printLine(int x, int y, String text) {

  if (!oledReady)
    return;

  display.setCursor(x, y);
  display.print(text);
}

void finishScreen() {

  if (!oledReady)
    return;

  display.display();
}

void setLoadingState(const char *statusText, int progressPercent) {
  loadingStatus = statusText;
  loadingProgress = constrain(progressPercent, 0, 100);
}

void drawLoadingFrame(const char *statusText, int progressPercent) {

  if (!oledReady)
    return;

  unsigned long now = millis();

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  // Title centered horizontally at top
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds("ATMOS", 0, 2, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - (int)w) / 2, 2);
  display.print("ATMOS");

  // Continuously rotating sun + cloud icon (independent of dots & bar)
  const int sunX = 56;
  const int sunY = 23;
  display.fillCircle(sunX, sunY, 4, SSD1306_WHITE);

  float baseAngle = (now % 1000) * (2.0f * PI / 1000.0f);
  for (int r = 0; r < 8; r++) {
    float a = baseAngle + r * (PI / 4.0f);
    int x0 = sunX + (int)roundf(cosf(a) * 6.0f);
    int y0 = sunY + (int)roundf(sinf(a) * 6.0f);
    int x1 = sunX + (int)roundf(cosf(a) * 8.0f);
    int y1 = sunY + (int)roundf(sinf(a) * 8.0f);
    display.drawLine(x0, y0, x1, y1, SSD1306_WHITE);
  }

  // Gently bobbing cloud
  int cy = 26 + ((now / 400) % 2);
  display.fillCircle(65, cy, 4, SSD1306_WHITE);
  display.fillCircle(71, cy - 2, 5, SSD1306_WHITE);
  display.fillCircle(77, cy + 1, 3, SSD1306_WHITE);
  display.fillRect(65, cy, 13, 5, SSD1306_WHITE);

  // Status text with animated dots (independent cycle)
  String line = String(statusText);
  uint8_t dots = (now / 350) % 4;
  for (uint8_t i = 0; i < dots; i++) {
    line += ".";
  }
  display.getTextBounds(line, 0, 39, &x1, &y1, &w, &h);
  int textX = (SCREEN_WIDTH - (int)w) / 2;
  if (textX < 0)
    textX = 0;
  display.setCursor(textX, 39);
  display.print(line);

  // Rounded progress bar
  int clamped = constrain(progressPercent, 0, 100);
  display.drawRoundRect(14, 52, 100, 8, 3, SSD1306_WHITE);
  int fillW = map(clamped, 0, 100, 0, 96);
  if (fillW > 0) {
    display.fillRoundRect(16, 54, fillW, 4, 1, SSD1306_WHITE);
  }

  display.display();
}

void loadingAnimTask(void *param) {
  animTaskRunning = true;
  while (bootScreenActive) {
    drawLoadingFrame((const char *)loadingStatus, loadingProgress);
    vTaskDelay(pdMS_TO_TICKS(70));
  }
  animTaskRunning = false;
  vTaskDelete(nullptr);
}

void startLoadingAnimation() {
  if (!oledReady || animTaskRunning)
    return;
  bootScreenActive = true;
  xTaskCreatePinnedToCore(loadingAnimTask, "LoadingAnim", 4096, nullptr, 1,
                          nullptr, 0);
}

void stopLoadingAnimation() {
  bootScreenActive = false;
  while (animTaskRunning) {
    delay(10);
  }
}

// =====================================================
// 13. WIFI CONNECTION AND NTP CLOCK
// =====================================================

void connectWiFi() {

  if (WiFi.status() == WL_CONNECTED)
    return;

  Serial.println("Connecting to WiFi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {

    if (bootScreenActive) {
      int pct = 35 + ((millis() - start) * 30UL) / 15000UL;
      setLoadingState("Connecting WiFi", pct);
    }
    delay(180);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("\nWiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("\nWiFi connection failed.");
  }
}

void reconnectWiFiNonBlocking() {

  if (WiFi.status() == WL_CONNECTED)
    return;

  Serial.println("Attempting background WiFi reconnect...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void syncClock() {

  if (WiFi.status() != WL_CONNECTED)
    return;

  // Local time: Bangladesh UTC+6
  configTzTime(POSIX_TIMEZONE, "pool.ntp.org", "time.google.com",
               "time.cloudflare.com");

  Serial.println("Synchronizing clock...");

  time_t now = time(nullptr);
  int attempts = 0;

  while (now < 1700000000 && attempts < 20) {
    if (bootScreenActive) {
      setLoadingState("Syncing clock", 65 + (attempts * 15) / 20);
    }
    delay(250);
    now = time(nullptr);
    attempts++;
  }

  if (now >= 1700000000) {
    clockSynced = true;
    Serial.println("Clock synchronized!");
  } else {
    Serial.println("NTP synchronization failed!");
  }
}

// =====================================================
// 14. HTTP JSON FETCHER
// =====================================================

bool getJSON(const String &url, JsonDocument &doc) {

  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;

  http.setTimeout(12000);

  if (!http.begin(client, url)) {
    Serial.println("HTTP begin failed");
    return false;
  }

  int responseCode = http.GET();

  if (responseCode != HTTP_CODE_OK) {

    Serial.print("HTTP error: ");
    Serial.println(responseCode);

    http.end();
    return false;
  }

  String payload = http.getString();

  http.end();

  DeserializationError error = deserializeJson(doc, payload);

  if (error) {

    Serial.print("JSON error: ");
    Serial.println(error.c_str());

    return false;
  }

  if (doc["error"] == true) {

    Serial.print("API error: ");
    Serial.println(doc["reason"] | "Unknown API error");

    return false;
  }

  return true;
}

// =====================================================
// 15. FETCH WEATHER DATA
// =====================================================

void fetchWeather() {

  if (WiFi.status() != WL_CONNECTED)
    return;

  Serial.println("\nFetching weather data...");

  String url = "https://api.open-meteo.com/v1/forecast?"
               "latitude=" +
               String(LATITUDE, 4) + "&longitude=" + String(LONGITUDE, 4) +
               "&current=temperature_2m,relative_humidity_2m,"
               "apparent_temperature,weather_code,wind_speed_10m"
               "&daily=weather_code,temperature_2m_max,"
               "temperature_2m_min,precipitation_probability_max,"
               "wind_speed_10m_max"
               "&hourly=temperature_2m,precipitation_probability,"
               "weather_code,wind_gusts_10m"
               "&forecast_days=2"
               "&timezone=" +
               String(TIMEZONE);

  DynamicJsonDocument doc(20000);

  if (!getJSON(url, doc)) {

    weatherAvailable = false;
    lastWeatherError = "Weather API failed";
    Serial.println(lastWeatherError);

    return;
  }

  JsonObject current = doc["current"];

  currentTemp = current["temperature_2m"] | NAN;

  feelsLike = current["apparent_temperature"] | NAN;

  outdoorHumidity = current["relative_humidity_2m"] | NAN;

  windSpeed = current["wind_speed_10m"] | NAN;

  currentWeatherCode = current["weather_code"] | -1;

  JsonObject daily = doc["daily"];

  tomorrowMin = daily["temperature_2m_min"][1] | NAN;

  tomorrowMax = daily["temperature_2m_max"][1] | NAN;

  tomorrowRain = daily["precipitation_probability_max"][1] | NAN;

  tomorrowWeatherCode = daily["weather_code"][1] | -1;

  weatherAvailable = validNumber(currentTemp) && validNumber(tomorrowMin) &&
                     validNumber(tomorrowMax);

  lastWeatherError = weatherAvailable ? "" : "Incomplete weather data";

  Serial.println("Weather updated!");

  Serial.print("Current: ");
  Serial.println(numberText(currentTemp));

  Serial.print("Tomorrow maximum: ");
  Serial.println(numberText(tomorrowMax));

  calculateWeatherAlert(doc);
}

// =====================================================
// 16. FETCH AIR QUALITY DATA
// =====================================================

void fetchAirQuality() {

  if (WiFi.status() != WL_CONNECTED)
    return;

  Serial.println("\nFetching air quality...");

  String url = "https://air-quality-api.open-meteo.com/v1/air-quality?"
               "latitude=" +
               String(LATITUDE, 4) + "&longitude=" + String(LONGITUDE, 4) +
               "&current=us_aqi,pm2_5,pm10,ozone"
               "&hourly=us_aqi,pm2_5,pm10"
               "&forecast_days=3"
               "&timezone=" +
               String(TIMEZONE);

  DynamicJsonDocument doc(24000);

  if (!getJSON(url, doc)) {

    airAvailable = false;
    lastAirError = "Air API failed";

    Serial.println(lastAirError);

    return;
  }

  JsonObject current = doc["current"];

  currentAQI = current["us_aqi"] | NAN;

  currentPM25 = current["pm2_5"] | NAN;

  currentPM10 = current["pm10"] | NAN;

  currentOzone = current["ozone"] | NAN;

  currentAQICategory = aqiCategory(currentAQI);

  // Tomorrow's AQI calculation
  tomorrowAQIMax = NAN;
  tomorrowAQIAvg = NAN;
  tomorrowPM25Avg = NAN;

  time_t now = time(nullptr);

  if (now >= 1700000000) {

    JsonArray times = doc["hourly"]["time"].as<JsonArray>();

    JsonArray aqiValues = doc["hourly"]["us_aqi"].as<JsonArray>();

    JsonArray pmValues = doc["hourly"]["pm2_5"].as<JsonArray>();

    struct tm tomorrowTM;

    localtime_r(&now, &tomorrowTM);

    tomorrowTM.tm_mday++;
    mktime(&tomorrowTM);

    char tomorrowDate[11];

    strftime(tomorrowDate, sizeof(tomorrowDate), "%Y-%m-%d", &tomorrowTM);

    float aqiSum = 0;
    float pmSum = 0;

    int aqiCount = 0;
    int pmCount = 0;

    for (size_t i = 0; i < times.size(); i++) {

      String timestamp = times[i].as<String>();

      if (!timestamp.startsWith(tomorrowDate))
        continue;

      float aqi = aqiValues[i] | NAN;

      float pm = pmValues[i] | NAN;

      if (validNumber(aqi)) {

        if (!validNumber(tomorrowAQIMax) || aqi > tomorrowAQIMax) {

          tomorrowAQIMax = aqi;
        }

        aqiSum += aqi;
        aqiCount++;
      }

      if (validNumber(pm)) {

        pmSum += pm;
        pmCount++;
      }
    }

    if (aqiCount > 0) {
      tomorrowAQIAvg = aqiSum / aqiCount;
    }

    if (pmCount > 0) {
      tomorrowPM25Avg = pmSum / pmCount;
    }
  }

  tomorrowAQICategory = aqiCategory(tomorrowAQIMax);

  airAvailable = validNumber(currentAQI) && validNumber(currentPM25);

  lastAirError = airAvailable ? "" : "Incomplete air data";

  Serial.println("Air quality updated!");

  Serial.print("Current AQI: ");
  Serial.println(numberText(currentAQI));

  Serial.print("Tomorrow peak AQI: ");
  Serial.println(numberText(tomorrowAQIMax));
}

// =====================================================
// 17. FORECAST-BASED WEATHER ALERTS
// =====================================================

void calculateWeatherAlert(JsonDocument &doc) {

  time_t now = time(nullptr);

  if (now < 1700000000) {
    alertMessage = "Clock not synced";
    alertLevel = "WAIT";
    return;
  }

  alertMessage = "No critical alerts";
  alertLevel = "NORMAL";

  JsonArray times = doc["hourly"]["time"].as<JsonArray>();

  JsonArray rainValues =
      doc["hourly"]["precipitation_probability"].as<JsonArray>();

  JsonArray codes = doc["hourly"]["weather_code"].as<JsonArray>();

  JsonArray gusts = doc["hourly"]["wind_gusts_10m"].as<JsonArray>();

  JsonArray temperatures = doc["hourly"]["temperature_2m"].as<JsonArray>();

  bool storm = false;
  bool heavyRain = false;
  bool strongWind = false;
  bool extremeHeat = false;
  bool extremeCold = false;

  for (size_t i = 0; i < times.size(); i++) {

    String timestamp = times[i].as<String>();

    struct tm forecastTM = {};

    int year, month, day, hour, minute;

    if (sscanf(timestamp.c_str(), "%d-%d-%dT%d:%d", &year, &month, &day, &hour,
               &minute) != 5) {

      continue;
    }

    forecastTM.tm_year = year - 1900;
    forecastTM.tm_mon = month - 1;
    forecastTM.tm_mday = day;
    forecastTM.tm_hour = hour;
    forecastTM.tm_min = minute;
    forecastTM.tm_isdst = -1;

    time_t forecastTime = mktime(&forecastTM);

    if (forecastTime < now || forecastTime > now + 86400) {

      continue;
    }

    int code = codes[i] | -1;

    float rain = rainValues[i] | NAN;
    float wind = gusts[i] | NAN;
    float temp = temperatures[i] | NAN;

    if (code >= 95) {
      storm = true;
    }

    if (validNumber(rain) && rain >= 70) {
      heavyRain = true;
    }

    if (validNumber(wind) && wind >= 60) {
      strongWind = true;
    }

    if (validNumber(temp) && temp >= 38) {
      extremeHeat = true;
    }

    if (validNumber(temp) && temp <= 5) {
      extremeCold = true;
    }
  }

  // Priority order
  if (storm) {

    alertMessage = "THUNDERSTORM";
    alertLevel = "WARNING";

  } else if (heavyRain) {

    alertMessage = "HEAVY RAIN RISK";
    alertLevel = "WARNING";

  } else if (strongWind) {

    alertMessage = "STRONG WIND";
    alertLevel = "WARNING";

  } else if (extremeHeat) {

    alertMessage = "EXTREME HEAT";
    alertLevel = "WARNING";

  } else if (extremeCold) {

    alertMessage = "EXTREME COLD";
    alertLevel = "WARNING";
  }

  Serial.print("Weather alert: ");
  Serial.println(alertMessage);
}

// =====================================================
// 18. ROOM SENSOR UPDATE
// =====================================================

void updateRoomSensor() {

  // Verify BME280 is still responding on I2C
  Wire.beginTransmission(0x76);
  bool present = (Wire.endTransmission() == 0);
  if (!present) {
    Wire.beginTransmission(0x77);
    present = (Wire.endTransmission() == 0);
  }

  if (!present) {
    bmeReady = false;
    roomTemp = NAN;
    roomHumidity = NAN;
    roomPressure = NAN;
    return;
  }

  if (!bmeReady) {
    bmeReady = bme.begin(0x76, &Wire) || bme.begin(0x77, &Wire);
    if (!bmeReady) {
      roomTemp = NAN;
      roomHumidity = NAN;
      roomPressure = NAN;
      return;
    }
  }

  float newTemp = bme.readTemperature();
  float newHumidity = bme.readHumidity();
  float newPressure = bme.readPressure() / 100.0F;

  if (validNumber(newTemp) && validNumber(newHumidity) &&
      validNumber(newPressure)) {

    roomTemp = newTemp;
    roomHumidity = newHumidity;
    roomPressure = newPressure;
  } else {
    roomTemp = NAN;
    roomHumidity = NAN;
    roomPressure = NAN;
  }
}

// =====================================================
// 19. RGB LED CONTROL
// =====================================================

void setLED(bool red, bool green, bool blue) {

  digitalWrite(LED_RED, red ? HIGH : LOW);
  digitalWrite(LED_GREEN, green ? HIGH : LOW);
  digitalWrite(LED_BLUE, blue ? HIGH : LOW);
}

void updateLED() {

  if (!validNumber(roomTemp)) {
    setLED(false, false, false);
    return;
  }

  if (roomTemp < COOL_TEMP) {

    // Cool: Blue
    setLED(false, false, true);

  } else if (roomTemp < HOT_TEMP) {

    // Normal: Green
    setLED(false, true, false);

  } else {

    // Hot: Red
    setLED(true, false, false);
  }
}

// =====================================================
// 20. BUZZER CONTROL
// =====================================================

void playTone(uint32_t freq, uint8_t duty) {
  if (freq == 0 || duty == 0) {
    ledcWriteTone(BUZZER_CHANNEL, 0);
    return;
  }
  ledcWriteTone(BUZZER_CHANNEL, freq);
  ledcWrite(BUZZER_CHANNEL, duty);
}

void playStartupChime() {
  const uint32_t notes[] = {1047, 1319, 1568}; // C6, E6, G6
  for (uint8_t i = 0; i < 3; i++) {
    playTone(notes[i], BUZZER_SOFT_DUTY);
    delay(80);
    playTone(0, 0);
    if (i < 2) {
      delay(20);
    }
  }
}

void playButtonTone() {
  if (buzzerBeeping)
    return;

  playTone(BUTTON_TONE_FREQ, BUZZER_SOFT_DUTY);
  buttonToneActive = true;
  buttonToneStart = millis();
}

void startBeep() {

  if (buzzerBeeping)
    return;

  // PWM produces an audible tone for the
  // passive buzzer element on the module.
  ledcWriteTone(BUZZER_CHANNEL, BUZZER_FREQUENCY);

  buzzerBeeping = true;
  buttonToneActive = false;
  buzzerStart = millis();

  Serial.println("HOT ROOM: Buzzer beep!");
}

void updateBuzzer() {

  unsigned long now = millis();

  if (buttonToneActive) {
    if (now - buttonToneStart >= BUTTON_TONE_DURATION) {
      playTone(0, 0);
      buttonToneActive = false;
    } else {
      return;
    }
  }

  // Stop immediately whenever sensor is invalid or temp is below 30 C
  if (!validNumber(roomTemp) || roomTemp < HOT_TEMP) {
    if (buzzerBeeping) {
      ledcWriteTone(BUZZER_CHANNEL, 0);
      buzzerBeeping = false;
    }
    hotActive = false;
    return;
  }

  // Stop each beep pulse after BEEP_DURATION
  if (buzzerBeeping && now - buzzerStart >= BEEP_DURATION) {
    ledcWriteTone(BUZZER_CHANNEL, 0);
    buzzerBeeping = false;
  }

  // Beep immediately on reaching HOT_TEMP, then repeat every 0.7 seconds
  if (!hotActive) {
    hotActive = true;
    lastBeepTime = now;
    startBeep();
  } else if (!buzzerBeeping && now - lastBeepTime >= BEEP_INTERVAL) {
    lastBeepTime = now;
    startBeep();
  }
}

// =====================================================
// 21. BUTTON CONTROL
// =====================================================

void updateButton() {

  bool reading = digitalRead(BUTTON_PIN);

  if (reading != lastButtonState) {
    lastButtonChange = millis();
  }

  if (millis() - lastButtonChange > 50) {

    if (reading != buttonState) {

      buttonState = reading;

      if (buttonState == LOW) {

        currentScreen++;

        if (currentScreen >= TOTAL_SCREENS) {
          currentScreen = 0;
        }

        updateDisplay();
        lastDisplayUpdate = millis();
        playButtonTone();

        Serial.print("Screen: ");
        Serial.println(currentScreen + 1);
      }
    }
  }

  lastButtonState = reading;
}

// =====================================================
// 22. SCREEN 1: CURRENT WEATHER
// =====================================================

void screenCurrentWeather() {

  beginScreen("CURRENT WEATHER");

  if (!weatherAvailable) {

    printLine(0, 20, "Weather unavailable");
    printLine(0, 34, lastWeatherError);

  } else {

    printLine(0, 15, "Temp: " + numberText(currentTemp) + " C");

    printLine(0, 26, "Feels: " + numberText(feelsLike) + " C");

    printLine(0, 37, "Humidity: " + numberText(outdoorHumidity, 0) + "%");

    printLine(0, 47, "Wind: " + numberText(windSpeed) + " km/h");

    // Weather description is available
    // on the serial monitor.
  }

  finishScreen();
}

// =====================================================
// 23. SCREEN 2: CURRENT AIR QUALITY
// =====================================================

void screenAirQuality() {

  beginScreen("CURRENT AIR QUALITY");

  if (!airAvailable) {

    printLine(0, 23, "Air data unavailable");
    printLine(0, 35, lastAirError);

  } else {

    printLine(0, 14, "US AQI: " + numberText(currentAQI, 0));

    printLine(0, 25, "Status: " + currentAQICategory);

    printLine(0, 36, "PM2.5: " + numberText(currentPM25) + " ug/m3");

    printLine(0, 47, "PM10: " + numberText(currentPM10) + " ug/m3");
  }

  finishScreen();
}

// =====================================================
// 24. SCREEN 3: TOMORROW WEATHER
// =====================================================

void screenTomorrowWeather() {

  beginScreen("TOMORROW WEATHER");

  if (!weatherAvailable) {

    printLine(0, 24, "Weather unavailable");

  } else {

    printLine(0, 15, "Min: " + numberText(tomorrowMin) + " C");

    printLine(0, 26, "Max: " + numberText(tomorrowMax) + " C");

    printLine(0, 37, "Rain chance: " + numberText(tomorrowRain, 0) + "%");

    printLine(0, 47, weatherDescription(tomorrowWeatherCode));
  }

  finishScreen();
}

// =====================================================
// 25. SCREEN 4: TOMORROW AIR QUALITY
// =====================================================

void screenTomorrowAir() {

  beginScreen("TOMORROW AIR QUALITY");

  if (!airAvailable) {

    printLine(0, 24, "Air forecast unavailable");

  } else {

    printLine(0, 15, "Peak AQI: " + numberText(tomorrowAQIMax, 0));

    printLine(0, 26, "Avg AQI: " + numberText(tomorrowAQIAvg, 0));

    printLine(0, 37, "Status: " + tomorrowAQICategory);

    printLine(0, 47, "Avg PM2.5: " + numberText(tomorrowPM25Avg));
  }

  finishScreen();
}

// =====================================================
// 26. SCREEN 5: WEATHER ALERT
// =====================================================

void screenWeatherAlert() {

  beginScreen("WEATHER ALERT");

  printLine(0, 17, "Next 24 hours:");

  printLine(0, 30, alertLevel);

  printLine(0, 42, alertMessage);

  finishScreen();
}

// =====================================================
// 27. SCREEN 6: ROOM MONITOR
// =====================================================

void screenRoomMonitor() {

  beginScreen("INDOOR MONITOR");

  if (!bmeReady) {

    printLine(0, 20, "BME280 not detected");
    if (bmeErrorDetail.length() > 0) {
      printLine(0, 34, bmeErrorDetail);
    }

  } else {

    printLine(0, 14, "Temp: " + numberText(roomTemp) + " C");

    printLine(0, 25, "Humidity: " + numberText(roomHumidity) + "%");

    printLine(0, 36, "Pressure: " + numberText(roomPressure, 1) + " hPa");

    String status = "NORMAL";

    if (roomTemp < COOL_TEMP)
      status = "COOL";

    if (roomTemp >= HOT_TEMP)
      status = "HOT";

    printLine(0, 47, "Room: " + status);
  }

  finishScreen();
}

// =====================================================
// 27B. SCREEN 7: WEB DASHBOARD QR CODE
// =====================================================

// ISO/IEC 18004 Version 3-M (29x29) for https://atmos-azure-three.vercel.app
static const uint32_t ATMOS_QR_ROWS[29] PROGMEM = {
    0x1FC7A37FUL, 0x1040EC41UL, 0x1754A45DUL, 0x17517A5DUL, 0x1751175DUL,
    0x10562041UL, 0x1FD5557FUL, 0x00116100UL, 0x17C1397CUL, 0x1B1AD771UL,
    0x0844F1A0UL, 0x142AA16AUL, 0x05DF6E8CUL, 0x0DB11EF1UL, 0x0FF8297CUL,
    0x08315522UL, 0x0760080CUL, 0x15BCC3F5UL, 0x1277E894UL, 0x179AB632UL,
    0x176F49F7UL, 0x0016171FUL, 0x1FCA335CUL, 0x105E7312UL, 0x175F29F4UL,
    0x175DD22FUL, 0x175A7E7EUL, 0x104307FAUL, 0x1FDF6AD4UL};

void screenQRCode() {

  if (!oledReady)
    return;

  display.clearDisplay();

  // White 64x64 quiet zone + 2x scaled 29x29 (58x58) black QR modules on left
  display.fillRect(0, 0, 64, 64, SSD1306_WHITE);
  for (int r = 0; r < 29; r++) {
    uint32_t rowBits = pgm_read_dword(&ATMOS_QR_ROWS[r]);
    for (int c = 0; c < 29; c++) {
      if ((rowBits >> (28 - c)) & 1UL) {
        display.fillRect(3 + c * 2, 3 + r * 2, 2, 2, SSD1306_BLACK);
      }
    }
  }

  // Label on the right half
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(68, 6);
  display.print("ATMOS WEB");
  display.drawLine(68, 17, 125, 17, SSD1306_WHITE);
  display.setCursor(68, 24);
  display.print("Scan QR");
  display.setCursor(68, 35);
  display.print("to open");
  display.setCursor(68, 46);
  display.print("dashboard");

  display.display();
}

// =====================================================
// 28. SCREEN MANAGER
// =====================================================

void updateDisplay() {

  if (!oledReady)
    return;

  switch (currentScreen) {

  case 0:
    screenCurrentWeather();
    break;

  case 1:
    screenAirQuality();
    break;

  case 2:
    screenTomorrowWeather();
    break;

  case 3:
    screenTomorrowAir();
    break;

  case 4:
    screenWeatherAlert();
    break;

  case 5:
    screenRoomMonitor();
    break;

  case 6:
    screenQRCode();
    break;
  }
}

// =====================================================
// 29. FETCH ALL ONLINE DATA
// =====================================================

void fetchAllData() {

  if (WiFi.status() != WL_CONNECTED)
    return;

  if (bootScreenActive) {
    setLoadingState("Loading weather", 82);
  }
  fetchWeather();

  if (bootScreenActive) {
    setLoadingState("Loading air data", 92);
  }
  fetchAirQuality();

  initialFetchDone = true;
  lastWeatherFetch = millis();
}

// =====================================================
// 29B. UPLOAD ROOM SENSOR DATA TO THINGSPEAK
// =====================================================

void uploadToThingSpeak() {

  if (WiFi.status() != WL_CONNECTED)
    return;

  if (!bmeReady || !validNumber(roomTemp) || !validNumber(roomHumidity) ||
      !validNumber(roomPressure)) {
    return;
  }

  if (strlen(THINGSPEAK_WRITE_API_KEY) == 0) {
    lastThingSpeakUpload = millis();
    thingSpeakUploadAttempted = true;
    Serial.println(
        "ThingSpeak Write API key not configured; skipping cloud upload.");
    return;
  }

  lastThingSpeakUpload = millis();
  thingSpeakUploadAttempted = true;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setTimeout(8000);

  if (!http.begin(client, "https://api.thingspeak.com/update")) {
    Serial.println("ThingSpeak HTTP begin failed");
    return;
  }

  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  String body = "api_key=" + String(THINGSPEAK_WRITE_API_KEY) +
                "&field1=" + String(roomTemp, 2) +
                "&field2=" + String(roomHumidity, 2) +
                "&field3=" + String(roomPressure, 2);

  int responseCode = http.POST(body);
  String responseBody = (responseCode > 0) ? http.getString() : "";
  http.end();

  lastThingSpeakUpload = millis();

  if (responseCode == HTTP_CODE_OK && responseBody.toInt() > 0) {
    Serial.print("ThingSpeak updated! Entry ID: ");
    Serial.println(responseBody);
  } else {
    Serial.print("ThingSpeak upload failed. HTTP: ");
    Serial.print(responseCode);
    Serial.print(" Body: ");
    Serial.println(responseBody);
  }
}

// =====================================================
// 30. SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  Serial.println();
  Serial.println("==============================");
  Serial.println("ATMOS");
  Serial.println("==============================");

  // GPIO setup
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);

  pinMode(19, INPUT_PULLUP);

  setLED(false, false, false);

  // Buzzer PWM
  ledcSetup(BUZZER_CHANNEL, BUZZER_FREQUENCY, BUZZER_RESOLUTION);

  ledcAttachPin(BUZZER_PIN, BUZZER_CHANNEL);

  ledcWriteTone(BUZZER_CHANNEL, 0);

  // I2C
  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(100000);

  // OLED
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS, true, false);

  if (oledReady) {

    Serial.println("OLED initialized.");

  } else {

    Serial.println("OLED initialization failed!");
  }

  // Scan I2C bus for debugging
  Serial.print("I2C scan:");
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print(" 0x");
      if (addr < 16)
        Serial.print("0");
      Serial.print(addr, HEX);
    }
  }
  Serial.println();

  // BME280: try both common I2C addresses
  Wire.setClock(100000);
  bmeReady = bme.begin(0x76, &Wire);

  if (!bmeReady) {
    bmeReady = bme.begin(0x77, &Wire);
  }

  if (bmeReady) {

    bmeErrorDetail = "";
    Serial.println("BME280 initialized!");

  } else {

    bmeErrorDetail = "No I2C at 0x76/0x77";
    const uint8_t addrs[2] = {0x76, 0x77};
    for (uint8_t i = 0; i < 2; i++) {
      Wire.beginTransmission(addrs[i]);
      if (Wire.endTransmission() == 0) {
        Wire.beginTransmission(addrs[i]);
        Wire.write(0xD0);
        if (Wire.endTransmission(false) == 0 &&
            Wire.requestFrom(addrs[i], (uint8_t)1) == 1) {
          uint8_t chipId = Wire.read();
          if (chipId == 0x58) {
            bmeErrorDetail = "BMP280 found (0x58)";
          } else {
            bmeErrorDetail =
                "0x" + String(addrs[i], HEX) + " ID:0x" + String(chipId, HEX);
          }
        } else {
          bmeErrorDetail = "Ack at 0x" + String(addrs[i], HEX);
        }
        break;
      }
    }

    Serial.print("BME280 not found! ");
    Serial.println(bmeErrorDetail);
  }

  // Initial sensor read before starting background OLED animation
  updateRoomSensor();
  updateLED();

  // Start continuous spinning sun loading animation during startup
  setLoadingState("Starting", 10);
  startLoadingAnimation();
  for (int i = 1; i <= 6; i++) {
    setLoadingState("Starting", i * 5);
    delay(100);
  }

  // WiFi
  connectWiFi();

  // Initial online data
  if (WiFi.status() == WL_CONNECTED) {

    syncClock();
    fetchAllData();
    if (bmeReady && validNumber(roomTemp)) {
      setLoadingState("Syncing cloud", 97);
      uploadToThingSpeak();
    }

    setLoadingState("Ready!", 100);
    delay(450);

  } else {

    weatherAvailable = false;
    airAvailable = false;

    alertMessage = "WiFi unavailable";
    alertLevel = "OFFLINE";

    setLoadingState("Offline mode", 100);
    delay(450);
  }

  stopLoadingAnimation();

  lastWeatherFetch = millis();
  lastSensorRead = millis();
  lastDisplayUpdate = millis();
  lastWifiAttempt = millis();

  Serial.println("Setup completed!");
}

// =====================================================
// 31. MAIN LOOP
// =====================================================

void loop() {

  unsigned long now = millis();

  // Button
  updateButton();

  // Buzzer timing
  updateBuzzer();

  // Non-blocking WiFi reconnection so button/OLED stay responsive offline
  if (WiFi.status() != WL_CONNECTED && now - lastWifiAttempt >= WIFI_INTERVAL) {

    lastWifiAttempt = now;
    reconnectWiFiNonBlocking();
  }

  // Sync clock & perform initial fetch once WiFi connects
  if (WiFi.status() == WL_CONNECTED) {

    if (!clockSynced || time(nullptr) < 1700000000) {
      syncClock();
    }

    if (!initialFetchDone) {
      fetchAllData();
    }
  }

  // Sensor update
  if (now - lastSensorRead >= SENSOR_INTERVAL) {

    lastSensorRead = now;

    updateRoomSensor();
    updateLED();
  }

  // Online weather refresh
  if (WiFi.status() == WL_CONNECTED &&
      now - lastWeatherFetch >= WEATHER_INTERVAL) {

    fetchAllData();
  }

  // Upload local BME280 readings to ThingSpeak for the ATMOS web dashboard
  if (WiFi.status() == WL_CONNECTED && bmeReady && validNumber(roomTemp) &&
      (!thingSpeakUploadAttempted ||
       now - lastThingSpeakUpload >= THINGSPEAK_INTERVAL)) {

    uploadToThingSpeak();
  }

  // OLED refresh
  if (now - lastDisplayUpdate >= DISPLAY_INTERVAL) {

    lastDisplayUpdate = now;

    updateDisplay();
  }

  delay(5);
}
