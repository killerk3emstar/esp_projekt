#pragma once
// Warstwa radiowa pilota: WiFi (STA, bez power-save) + ESP-NOW.
// Wysyla komendy do autka i odbiera od niego telemetrie.
#include <stdbool.h>
#include "protocol.h"

void comms_init(void);
void comms_send_control(const control_packet_t *pkt);

// Kopiuje ostatnio odebrana telemetrie. Zwraca false dopoki nic nie przyszlo.
bool comms_get_telemetry(telemetry_packet_t *out);
