#pragma once
// Sterowanie dwoma silnikami DC (L298N) w ukladzie diff-drive.
// throttle/steer podawane w zakresie -100..100; skalowanie do PWM
// oraz korekcja silnikow odbywaja sie wewnatrz modulu.

void motors_init(void);

// Miks diff-drive + clamp + korekcja L/R, ustawia PWM obu silnikow.
// throttle: -100 (tyl) .. +100 (przod), steer: -100 (lewo) .. +100 (prawo).
void motors_drive(int throttle, int steer);

// Natychmiastowe zatrzymanie (failsafe).
void motors_stop(void);

// Ostatnio ustawione duty silnikow (+/-1023) - do telemetrii.
void motors_get_speeds(int *left, int *right);
