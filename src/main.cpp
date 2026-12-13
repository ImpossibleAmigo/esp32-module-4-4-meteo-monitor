#include <Arduino.h>
#include <Wire.h>
#include <stdarg.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_BME280.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// --- Піни підключення (ESP32-S3) ---
static constexpr uint8_t I2C_SDA_PIN  = 8;
static constexpr uint8_t I2C_SCL_PIN  = 9;
static constexpr uint8_t DS18B20_PIN  = 4;

// --- Параметри OLED та таймінги ---
static constexpr uint8_t  OLED_WIDTH      = 128;
static constexpr uint8_t  OLED_HEIGHT     = 64;
static constexpr uint8_t  OLED_ADDR       = 0x3C;
static constexpr uint32_t UPDATE_MS       = 1000; // 1 Гц (не рідше 1 разу/сек)

Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
Adafruit_BME280  bme;
OneWire          oneWire(DS18B20_PIN);
DallasTemperature ds18b20(&oneWire);

bool oledReady    = false;
bool bmeReady     = false;
bool ds18b20Ready = false;

uint32_t lastUpdateMs = 0;

// --- Система логування ---
void logPrint(const char* level, const char* fmt, ...) {
    char buf[192];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    Serial.printf("[%10lu ms][%s] %s\n", millis(), level, buf);
}

#define LOG_I(...) logPrint("INFO", __VA_ARGS__)
#define LOG_W(...) logPrint("WARN", __VA_ARGS__)
#define LOG_E(...) logPrint("ERR ", __VA_ARGS__)

// --- I2C-сканер для перевірки макетки ---
void scanI2C() {
    LOG_I("Scanning I2C bus (SDA=GPIO%u, SCL=GPIO%u)...", I2C_SDA_PIN, I2C_SCL_PIN);
    uint8_t found = 0;

    for (uint8_t addr = 1; addr < 127; ++addr) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            LOG_I("  -> Device found at 0x%02X", addr);
            found++;
        }
    }

    if (found == 0) {
        LOG_E("No I2C devices found! Check wiring and 3.3V power.");
    }
}

void renderScreen(float tBme, float rhBme, float pHpa, float tDs, bool dsValid) {
    if (!oledReady) {
        return;
    }

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.cp437(true); // дозволяє символ градуса (char)248

    // Заголовок
    display.setCursor(0, 0);
    display.println("HW 4.4  BME280");
    display.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    // Поля BME280: T, RH, P
    display.setCursor(0, 16);
    if (bmeReady && !isnan(tBme)) {
        display.printf("T:  %.1f%cC", tBme, (char)248);
    } else {
        display.print("T:  ERR");
    }

    display.setCursor(0, 28);
    if (bmeReady && !isnan(rhBme)) {
        display.printf("RH: %.1f%%", rhBme);
    } else {
        display.print("RH: ERR");
    }

    display.setCursor(0, 40);
    if (bmeReady && !isnan(pHpa)) {
        display.printf("P:  %.1f hPa", pHpa);
    } else {
        display.print("P:  ERR");
    }

    // Друга температура з DS18B20 (якщо підключений)
    display.setCursor(0, 53);
    if (ds18b20Ready) {
        if (dsValid) {
            display.printf("T_DS: %.1f%cC", tDs, (char)248);
        } else {
            display.print("T_DS: WAIT");
        }
    } else {
        display.print("T_DS: N/C");
    }

    display.display();
}

void updateSensorsAndOutput() {
    float tBme  = NAN;
    float rhBme = NAN;
    float pHpa  = NAN;
    float tDs   = DEVICE_DISCONNECTED_C;
    bool  dsValid = false;

    if (bmeReady) {
        tBme  = bme.readTemperature();
        rhBme = bme.readHumidity();
        pHpa  = bme.readPressure() / 100.0f; // Па -> гПа (hPa)
    }

    if (ds18b20Ready) {
        tDs = ds18b20.getTempCByIndex(0);
        // Відсікаємо помилку відключення (-127) та стартове значення (85.0)
        dsValid = (tDs != DEVICE_DISCONNECTED_C && tDs > -55.0f && tDs < 125.0f);
        // Запускаємо наступне асинхронне вимірювання без блокування
        ds18b20.requestTemperatures();
    }

    renderScreen(tBme, rhBme, pHpa, tDs, dsValid);

    // Дублюємо в систему логування рівно ті самі значення, що пішли на екран
    if (ds18b20Ready && dsValid) {
        LOG_I("DISPLAY | T: %.1f C | RH: %.1f%% | P: %.1f hPa | T_DS: %.1f C",
              tBme, rhBme, pHpa, tDs);
    } else {
        LOG_I("DISPLAY | T: %.1f C | RH: %.1f%% | P: %.1f hPa | T_DS: N/A",
              tBme, rhBme, pHpa);
    }
}

void setup() {
    Serial.begin(115200);
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);

    LOG_I("=== Module 4.4: BME280 + OLED init ===");
    scanI2C();

    // 1. Ініціалізація OLED SSD1306
    oledReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
    if (oledReady) {
        LOG_I("OLED SSD1306 initialized at 0x%02X", OLED_ADDR);
        display.clearDisplay();
        display.setTextSize(1);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(0, 0);
        display.println("Initializing...");
        display.display();
    } else {
        LOG_E("OLED SSD1306 init failed at 0x%02X", OLED_ADDR);
    }

    // 2. Ініціалізація BME280 (автопошук 0x76 або 0x77)
    if (bme.begin(0x76, &Wire)) {
        bmeReady = true;
        LOG_I("BME280 found at 0x76 (Chip ID: 0x%02X)", bme.sensorID());
    } else if (bme.begin(0x77, &Wire)) {
        bmeReady = true;
        LOG_I("BME280 found at 0x77 (Chip ID: 0x%02X)", bme.sensorID());
    } else {
        LOG_E("BME280 not found! Check SDA/SCL and VIN=3.3V.");
    }

    if (bmeReady && bme.sensorID() != 0x60) {
        LOG_W("Chip ID is 0x%02X (not 0x60). Sensor may be BMP280 without humidity.", bme.sensorID());
    }

    // 3. Ініціалізація DS18B20 (неблокуючий режим)
    ds18b20.begin();
    if (ds18b20.getDeviceCount() > 0) {
        ds18b20Ready = true;
        ds18b20.setWaitForConversion(false);
        ds18b20.requestTemperatures();
        LOG_I("DS18B20 found on GPIO%u (count: %u)", DS18B20_PIN, ds18b20.getDeviceCount());
    } else {
        LOG_W("DS18B20 not detected on GPIO%u (continuing without it)", DS18B20_PIN);
    }

    lastUpdateMs = millis();
}

void loop() {
    uint32_t now = millis();
    if (now - lastUpdateMs >= UPDATE_MS) {
        lastUpdateMs = now;
        updateSensorsAndOutput();
    }
}