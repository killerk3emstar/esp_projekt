# esp_projekt — zdalnie sterowane autko (ESP-NOW) + telemetria MQTT

Projekt na dwa mikrokontrolery ESP32 komunikujące się przez **ESP-NOW**:

- **`c6/`** — autko (ESP32-C6). Diff-drive na dwóch silnikach (L298N), czujnik
  odległości **TF-Luna (LiDAR)** na UART, failsafe przy utracie łącza. Pełni też
  rolę **bramki MQTT** — publikuje telemetrię jako JSON.
- **`zero/`** — pilot (ESP32-C3). Joystick analogowy (ADC) + przycisk, wysyła
  komendy sterujące. Wyświetlacz **OLED 128×64 (SH1106)** na I2C pokazuje
  telemetrię: dwa paski mocy silników i odległość od przeszkody.
- **`common/protocol.h`** — wspólny protokół ESP-NOW (jedno źródło prawdy dla obu
  urządzeń).
- **`test/`** — projekt pomocniczy do testów.

## Telemetria

- **ESP-NOW**: autko → pilot (na ekran), 10 Hz.
- **MQTT**: autko → broker `broker.hivemq.com`, topic **`PK/Auto`**, JSON:
  ```json
  {"lidar_cm":123,"speed_l":-200,"speed_r":200,"flags":1,"obstacle":true,"failsafe":false}
  ```

## Podłączenie OLED (pilot, ESP32-C3)

| OLED | ESP32-C3 |
|------|----------|
| SDA  | GPIO6    |
| SCL  | GPIO7    |
| VCC  | 3V3      |
| GND  | GND      |

Adres I2C zwykle `0x3C` (zmienisz w `zero/main/oled.c`).

## Konfiguracja przed buildem

Dane WiFi nie są w repozytorium. W **obu** projektach skopiuj szablon i uzupełnij:

```sh
cp c6/main/wifi_config.h.example   c6/main/wifi_config.h
cp zero/main/wifi_config.h.example zero/main/wifi_config.h
```

> **Uwaga (kanał WiFi):** ESP-NOW i połączenie z WiFi działają na tym samym
> kanale. Pilot łączy się z tym samym hotspotem co autko, więc **SSID i hasło
> muszą być identyczne po obu stronach**.

## Build

ESP-IDF v5.5.x. Build/flash przez rozszerzenie ESP-IDF w VS Code (lub `idf.py`):

```sh
cd c6   && idf.py set-target esp32c6 && idf.py build flash monitor
cd zero && idf.py set-target esp32c3 && idf.py build flash monitor
```
