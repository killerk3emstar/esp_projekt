#pragma once
// TF-Luna (LIDAR) na UART. Parser ramki dziala w osobnym tasku,
// ostatni odczyt udostepniany przez lidar_get_cm().

void lidar_init(void);   // konfiguracja UART
void lidar_start(void);  // uruchamia task czytajacy ramki
int  lidar_get_cm(void); // ostatni dystans [cm] (duza wartosc = brak/poza zasiegiem)
