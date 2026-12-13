# Module 4.4 — Meteo Monitor (BME280 + DS18B20 + OLED)

Домашнє завдання до **модуля 4, уроку 4** (курс Embedded Development): зчитування температури, вологості та атмосферного тиску з датчика **BME280**, паралельний вивід температури з **DS18B20** на OLED-дисплей **SSD1306** із неблокуючим оновленням (1 Гц, без `delay()`) та дублюванням усіх значень у систему логування через UART.

## Особливості реалізації

* **Плата:** Espressif ESP32-S3-DevKitC-1 (PlatformIO / Arduino Framework).
* **Інтерфейс BME280 (I2C замість SPI):** використана наявна апаратна ревізія модуля BME280 на 4 піни (`VIN`, `GND`, `SCL`, `SDA`) без виведених на гребінку контактів `CSB` та `SDO`. Датчик підключений по спільній шині I2C разом із дисплеєм SSD1306; усі функціональні вимоги ДЗ виконані в повному обсязі.
* **Неблокуючий цикл:** опитування датчиків, оновлення OLED і вивід у лог виконуються за міткою часу `millis()` раз на 1000 мс без використання `delay()`. Для DS18B20 активований асинхронний режим (`setWaitForConversion(false)`).
* **Логування:** кожне оновлення дисплея синхронно дублюється у Serial Monitor (115200 baud) із міткою часу та рівнем логування (`INFO`, `WARN`, `ERR`).

## Схема підключення (ESP32-S3)

| Модуль | Пін модуля | Пін ESP32-S3 | Примітка |
| :--- | :--- | :--- | :--- |
| **BME280** | `VIN` / `GND` | `3V3` / `GND` | Живлення 3.3V |
| **BME280** | `SDA` / `SCL` | `GPIO 8` / `GPIO 9` | I2C (`0x76` або `0x77`) |
| **OLED SSD1306** | `VCC` / `GND` | `3V3` / `GND` | Живлення 3.3V |
| **OLED SSD1306** | `SDA` / `SCL` | `GPIO 8` / `GPIO 9` | I2C (`0x3C`) |
| **DS18B20** | `VDD` / `GND` | `3V3` / `GND` | Живлення 3.3V |
| **DS18B20** | `DATA` | `GPIO 4` | 1-Wire, підтяжка ~5 кОм (2 × 10 кОм паралельно) до `3V3` |

## Приклад логів (Serial Monitor)

```text
[       102 ms][INFO] === Module 4.4: BME280 + OLED init ===
[       115 ms][INFO] Scanning I2C bus (SDA=GPIO8, SCL=GPIO9)...
[       118 ms][INFO]   -> Device found at 0x3C
[       121 ms][INFO]   -> Device found at 0x76
[       145 ms][INFO] OLED SSD1306 initialized at 0x3C
[       160 ms][INFO] BME280 found at 0x76 (Chip ID: 0x60)
[       175 ms][INFO] DS18B20 found on GPIO4 (count: 1)
[      1175 ms][INFO] DISPLAY | T: 24.3 C | RH: 48.5% | P: 990.2 hPa | T_DS: 24.1 C
[      2175 ms][INFO] DISPLAY | T: 24.4 C | RH: 48.6% | P: 990.2 hPa | T_DS: 24.1 C
```

## Збірка та прошивка

```bash
pio run --target upload
pio device monitor
```

## Демонстрація роботи

https://github.com/user-attachments/assets/0efeba5e-8c7b-4760-b855-fbc4a685a8c4
