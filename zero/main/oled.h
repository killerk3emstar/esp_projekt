#pragma once
// Maly sterownik OLED 128x64 (SH1106) na I2C + prymitywy do rysowania.
// Rysujemy do bufora w RAM, oled_flush() przepycha go na ekran.
#include <stdbool.h>

void oled_init(void);
void oled_clear(void);                                   // czysci bufor (nie ekran)
void oled_fill_rect(int x, int y, int w, int h, bool on);
void oled_draw_text(int x, int y, const char *s, int scale);  // font 5x7, scale 1/2/...
void oled_flush(void);                                   // bufor -> ekran
