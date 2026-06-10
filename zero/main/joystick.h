#pragma once
// Joystick analogowy (2x ADC + przycisk) na pilocie.
// Po kalibracji srodka zwraca gotowy pakiet sterujacy.
#include "protocol.h"

void joystick_init(void);
void joystick_calibrate(void);                 // usrednia srodek przy starcie
void joystick_read(control_packet_t *pkt);     // wypelnia throttle/steer/btn
