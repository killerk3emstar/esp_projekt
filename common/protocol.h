#pragma once
// =============================================================
//  Wspolny protokol ESP-NOW dla autka (c6) i pilota (zero).
//  JEDNO zrodlo prawdy - dolaczane w obu projektach przez
//  INCLUDE_DIRS "../../common" w main/CMakeLists.txt.
//  Zmiana tutaj = zmiana w obu urzadzeniach naraz.
// =============================================================
#include <stdint.h>

// Staly kanal radiowy ESP-NOW (1..13). Pinowany po obu stronach,
// zeby polaczenie nie zalezalo od domyslnego kanalu po starcie.
#define ESPNOW_CHANNEL   1

// ---- pilot -> autko : komenda sterujaca ----
typedef struct __attribute__((packed)) {
    int16_t throttle;  // -100..100, + = do przodu (orientacja ustawiona w pilocie)
    int16_t steer;     // -100..100, + = w prawo
    uint8_t btn;       // 0 = wcisniety, 1 = puszczony
} control_packet_t;

// ---- autko -> pilot : telemetria (ekranik / MQTT dokladamy pozniej) ----
typedef struct __attribute__((packed)) {
    int16_t lidar_cm;  // dystans z TF-Luna [cm]
    int16_t speed_l;   // aktualne duty silnika L (+/-, zakres +/-1023)
    int16_t speed_r;   // aktualne duty silnika R
    uint8_t flags;     // patrz TELEM_FLAG_*
} telemetry_packet_t;

#define TELEM_FLAG_LIDAR     0x01   // blokada jazdy do przodu (przeszkoda)
#define TELEM_FLAG_FAILSAFE  0x02   // brak komend - silniki zatrzymane
