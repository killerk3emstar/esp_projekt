#include "oled.h"
#include <string.h>
#include "driver/i2c_master.h"
#include "esp_log.h"

// ---- piny / adres (zmien tutaj jesli podpiete inaczej) ----
#define OLED_SDA      GPIO_NUM_6
#define OLED_SCL      GPIO_NUM_7
#define OLED_ADDR     0x3C
#define OLED_HZ       100000

#define OLED_W        128
#define OLED_H        64
#define OLED_PAGES    (OLED_H / 8)
// SH1106 ma 132 kolumny RAM, widoczne 128 jest wysrodkowane -> offset 2.
#define COL_OFFSET    2

static const char *TAG = "OLED";

static i2c_master_dev_handle_t s_dev;
static uint8_t s_fb[OLED_W * OLED_PAGES];   // 1 bit/piksel, ukladane stronami

static void oled_cmd(uint8_t c)
{
    uint8_t b[2] = { 0x00, c };   // 0x00 = control: nastepny bajt to komenda
    esp_err_t e = i2c_master_transmit(s_dev, b, sizeof(b), 100);
    if (e != ESP_OK) ESP_LOGW(TAG, "cmd 0x%02X blad: %s", c, esp_err_to_name(e));
}

void oled_init(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = OLED_SDA,
        .scl_io_num = OLED_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));

    // Probe: sprawdzamy czy cokolwiek odpowiada na adresie OLED.
    // ESP_OK = ekran ACK-uje (piny/adres OK). Blad = sprawdz piny/adres/zasilanie.
    esp_err_t probe = i2c_master_probe(bus, OLED_ADDR, 200);
    ESP_LOGI(TAG, "probe 0x%02X: %s", OLED_ADDR, esp_err_to_name(probe));

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = OLED_ADDR,
        .scl_speed_hz    = OLED_HZ,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &dev_cfg, &s_dev));

    // Sekwencja inicjalizacji. Wysylamy OBIE wersje charge-pump:
    // 0xAD/0x8B (SH1106) ORAZ 0x8D/0x14 (SSD1306) - rozne moduly "SH1106"
    // ozywaja na rozne komendy; wyslanie obu nie szkodzi.
    static const uint8_t init_seq[] = {
        0xAE,             // display off
        0xD5, 0x80,       // clock div
        0xA8, 0x3F,       // multiplex = 63 (64 wiersze)
        0xD3, 0x00,       // display offset 0
        0x40,             // start line 0
        0xAD, 0x8B,       // DC-DC ON (SH1106)
        0x8D, 0x14,       // charge pump ON (SSD1306) - na wszelki wypadek
        0xA1,             // segment remap (lustro X)
        0xC8,             // COM scan dec (lustro Y)
        0xDA, 0x12,       // COM pins
        0x81, 0x80,       // kontrast
        0xD9, 0x22,       // pre-charge
        0xDB, 0x35,       // VCOMH
        0xA4,             // wyswietlaj zawartosc RAM
        0xA6,             // tryb normalny (nie inwersja)
        0xAF,             // display on
    };
    for (size_t i = 0; i < sizeof(init_seq); i++) oled_cmd(init_seq[i]);

    oled_clear();
    oled_flush();
    ESP_LOGI(TAG, "SH1106 init done (SDA=%d SCL=%d addr=0x%02X)", OLED_SDA, OLED_SCL, OLED_ADDR);
}

void oled_clear(void)
{
    memset(s_fb, 0, sizeof(s_fb));
}

static inline void px(int x, int y, bool on)
{
    if (x < 0 || x >= OLED_W || y < 0 || y >= OLED_H) return;
    uint8_t *p = &s_fb[x + (y / 8) * OLED_W];
    uint8_t  m = 1 << (y & 7);
    if (on) *p |= m; else *p &= ~m;
}

void oled_fill_rect(int x, int y, int w, int h, bool on)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            px(x + i, y + j, on);
}

// ---- font 5x7, kolumnowo (bit0 = gora). Tylko potrzebne znaki. ----
static const char  FONT_CHARS[] = "0123456789cmLR -";
static const uint8_t FONT[][5] = {
    {0x3E,0x51,0x49,0x45,0x3E}, // 0
    {0x00,0x42,0x7F,0x40,0x00}, // 1
    {0x42,0x61,0x51,0x49,0x46}, // 2
    {0x21,0x41,0x45,0x4B,0x31}, // 3
    {0x18,0x14,0x12,0x7F,0x10}, // 4
    {0x27,0x45,0x45,0x45,0x39}, // 5
    {0x3C,0x4A,0x49,0x49,0x30}, // 6
    {0x01,0x71,0x09,0x05,0x03}, // 7
    {0x36,0x49,0x49,0x49,0x36}, // 8
    {0x06,0x49,0x49,0x29,0x1E}, // 9
    {0x38,0x44,0x44,0x44,0x20}, // c
    {0x7C,0x04,0x18,0x04,0x78}, // m
    {0x7F,0x40,0x40,0x40,0x40}, // L
    {0x7F,0x09,0x19,0x29,0x46}, // R
    {0x00,0x00,0x00,0x00,0x00}, // (spacja)
    {0x08,0x08,0x08,0x08,0x08}, // -
};

static void draw_char(int x, int y, char ch, int scale)
{
    const char *pos = strchr(FONT_CHARS, ch);
    int idx = pos ? (int)(pos - FONT_CHARS) : 14;   // brak znaku -> spacja
    for (int col = 0; col < 5; col++) {
        uint8_t bits = FONT[idx][col];
        for (int row = 0; row < 7; row++) {
            if (bits & (1 << row))
                oled_fill_rect(x + col * scale, y + row * scale, scale, scale, true);
        }
    }
}

void oled_draw_text(int x, int y, const char *s, int scale)
{
    if (scale < 1) scale = 1;
    int cx = x;
    for (; *s; s++) {
        draw_char(cx, y, *s, scale);
        cx += 6 * scale;   // 5 px znak + 1 px odstep
    }
}

void oled_flush(void)
{
    uint8_t line[1 + OLED_W];
    line[0] = 0x40;   // 0x40 = control: nastepne bajty to dane GDDRAM
    for (int page = 0; page < OLED_PAGES; page++) {
        oled_cmd(0xB0 | page);                      // wybor strony
        oled_cmd(0x00 | (COL_OFFSET & 0x0F));       // dolne 4 bity kolumny
        oled_cmd(0x10 | (COL_OFFSET >> 4));         // gorne bity kolumny
        memcpy(&line[1], &s_fb[page * OLED_W], OLED_W);
        i2c_master_transmit(s_dev, line, sizeof(line), 100);
    }
}
