#pragma once
// Publikacja telemetrii autka na broker MQTT (HiveMQ) jako JSON.
// Wymaga dzialajacego polaczenia WiFi (STA) - patrz comms.c.
// Klient laczy sie w tle i sam wznawia polaczenie po zerwaniu.
#include "protocol.h"

void mqtt_telem_init(void);

// Buduje JSON z telemetrii i publikuje na MQTT_TOPIC.
// No-op dopoki klient nie jest polaczony z brokerem.
void mqtt_telem_publish(const telemetry_packet_t *t);
