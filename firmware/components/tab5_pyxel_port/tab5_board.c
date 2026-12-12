// M5Stack Tab5 board bring-up for the Pyxel port: I2C, IO expanders,
// MIPI-DSI panel (ILI9881C / ST7123 / ST7121, auto-detected), backlight and
// touch (GT911 / ST7123).
//
// The sequences and panel timings follow M5Stack's official BSP
// (github.com/m5stack/M5Tab5-UserDemo, components/m5stack_tab5, Apache-2.0),
// reduced to what Pyxel needs and without LVGL.

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_cache.h"
#include "esp_ldo_regulator.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_io_i2c.h"
#include "esp_lcd_ili9881c.h"
#include "esp_lcd_st7123.h"
#include "esp_lcd_st7121.h"
#include "esp_lcd_touch.h"
#include "esp_lcd_touch_gt911.h"
#include "esp_lcd_touch_st7123.h"
#include "driver/i2s_std.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "hal/wdt_hal.h"
#include "esp_rom_sys.h"
#include "tab5_pyxel.h"

static const char *TAG = "tab5_board";

#define I2C_PORT        0
#define I2C_SCL         32
#define I2C_SDA         31
#define I2C_TIMEOUT_MS  50
#define LCD_BACKLIGHT   22
#define TOUCH_INT_GPIO  23
#define DSI_PHY_LDO_CH  3
#define DSI_PHY_LDO_MV  2500

static i2c_master_bus_handle_t s_i2c;
static esp_lcd_panel_handle_t s_panel;
static esp_lcd_touch_handle_t s_touch;
static tab5_panel_t s_panel_type = TAB5_PANEL_UNKNOWN;
static uint16_t *s_fb;
static TickType_t s_display_on_tick;

#include "priv/ili9881_init_data.inc"
#include "priv/st7123_init_data.inc"

// ---------------------------------------------------------------------------
// IO expanders (PI4IOE5V6408 x2): LCD/touch reset, speaker amp, power rails
// ---------------------------------------------------------------------------

#define PI4IO_REG_CHIP_RESET 0x01
#define PI4IO_REG_IO_DIR     0x03
#define PI4IO_REG_OUT_SET    0x05
#define PI4IO_REG_OUT_H_IM   0x07
#define PI4IO_REG_IN_DEF_STA 0x09
#define PI4IO_REG_PULL_EN    0x0B
#define PI4IO_REG_PULL_SEL   0x0D
#define PI4IO_REG_INT_MASK   0x11

static i2c_master_dev_handle_t s_ioe1, s_ioe2;

static void ioe_write(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    i2c_master_transmit(dev, buf, 2, I2C_TIMEOUT_MS);
}

static uint8_t ioe_read(i2c_master_dev_handle_t dev, uint8_t reg)
{
    uint8_t v = 0;
    i2c_master_transmit_receive(dev, &reg, 1, &v, 1, I2C_TIMEOUT_MS);
    return v;
}

static esp_err_t io_expander_init(void)
{
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x43,
        .scl_speed_hz = 400000,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(s_i2c, &cfg, &s_ioe1), TAG, "ioe1");
    cfg.device_address = 0x44;
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(s_i2c, &cfg, &s_ioe2), TAG, "ioe2");

    // Expander 1 (0x43): P1 speaker amp, P2 ext 5V, P4 LCD reset, P5 touch reset, P6 camera reset.
    ioe_write(s_ioe1, PI4IO_REG_CHIP_RESET, 0xFF);
    (void)ioe_read(s_ioe1, PI4IO_REG_CHIP_RESET);
    ioe_write(s_ioe1, PI4IO_REG_PULL_SEL, 0b01111111);
    ioe_write(s_ioe1, PI4IO_REG_PULL_EN, 0b01111111);
    // Speaker amp (P1) stays OFF here: it is switched on only once the
    // display is up (tab5_board_audio_init), to keep the boot current low.
    ioe_write(s_ioe1, PI4IO_REG_OUT_SET, 0b01100100);
    ioe_write(s_ioe1, PI4IO_REG_OUT_H_IM, 0b00000000);
    ioe_write(s_ioe1, PI4IO_REG_IO_DIR, 0b01101111);  // P4 (LCD reset) input: released by pull-up

    // Expander 2 (0x44): P0 WLAN power, P3 USB 5V, P7 charge enable, ...
    ioe_write(s_ioe2, PI4IO_REG_CHIP_RESET, 0xFF);
    (void)ioe_read(s_ioe2, PI4IO_REG_CHIP_RESET);
    ioe_write(s_ioe2, PI4IO_REG_IO_DIR, 0b10111001);
    ioe_write(s_ioe2, PI4IO_REG_OUT_H_IM, 0b00000110);
    ioe_write(s_ioe2, PI4IO_REG_PULL_SEL, 0b10111001);
    ioe_write(s_ioe2, PI4IO_REG_PULL_EN, 0b11111001);
    ioe_write(s_ioe2, PI4IO_REG_IN_DEF_STA, 0b01000000);
    ioe_write(s_ioe2, PI4IO_REG_INT_MASK, 0b10111111);
    // The official BSP also sets P0 (WLAN/ESP32-C6 power) and P3 (USB-A 5V).
    // Neither is used here; leaving them off lowers the boot current spike
    // (a brownout reset was seen once at boot on USB power).
    ioe_write(s_ioe2, PI4IO_REG_OUT_SET, 0b00000000);
    return ESP_OK;
}

static void ioe1_bit(int reg, int bit, bool on)
{
    int v = ioe_read(s_ioe1, reg);
    if (v < 0) return;
    v = on ? (v | (1 << bit)) : (v & ~(1 << bit));
    ioe_write(s_ioe1, reg, (uint8_t)v);
}

static void speaker_amp(bool on)
{
    ioe1_bit(PI4IO_REG_OUT_SET, 1, on);
}

// The same reset as the official BSP (bsp_reset_tp): LCD reset (P4) and touch
// reset (P5) low together for 100 ms, then touch, then LCD released. The ST7123
// is a single display+touch chip, so both lines matter. LCD reset is released
// by switching P4 to input (pull-up) instead of driving 3.3 V.
static void lcd_touch_reset(void)
{
    ioe1_bit(PI4IO_REG_OUT_SET, 4, false);
    ioe1_bit(PI4IO_REG_OUT_SET, 5, false);
    ioe1_bit(PI4IO_REG_IO_DIR, 4, true);
    vTaskDelay(pdMS_TO_TICKS(100));
    ioe1_bit(PI4IO_REG_OUT_SET, 5, true);
    ioe1_bit(PI4IO_REG_IO_DIR, 4, false);
    vTaskDelay(pdMS_TO_TICKS(100));
}

// ---------------------------------------------------------------------------
// Panel detection (by touch controller, as the official BSP does)
// ---------------------------------------------------------------------------

// Small persistent settings (NVS namespace "pyxel_tab5").
static int settings_get(const char *key, int def)
{
    nvs_handle_t h;
    uint8_t v;
    if (nvs_open("pyxel_tab5", NVS_READONLY, &h) != ESP_OK) return def;
    esp_err_t err = nvs_get_u8(h, key, &v);
    nvs_close(h);
    return err == ESP_OK ? v : def;
}

static void settings_set(const char *key, int value)
{
    nvs_handle_t h;
    if (nvs_open("pyxel_tab5", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_u8(h, key, (uint8_t)value) == ESP_OK) nvs_commit(h);
    nvs_close(h);
}

uint32_t tab5_board_get_u32(const char *key, uint32_t def)
{
    nvs_handle_t h;
    uint32_t v = def;
    if (nvs_open("pyxel_tab5", NVS_READONLY, &h) != ESP_OK) return def;
    if (nvs_get_u32(h, key, &v) != ESP_OK) v = def;
    nvs_close(h);
    return v;
}

void tab5_board_set_u32(const char *key, uint32_t value)
{
    nvs_handle_t h;
    if (nvs_open("pyxel_tab5", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_u32(h, key, value) == ESP_OK) nvs_commit(h);
    nvs_close(h);
}

// ---------------------------------------------------------------------------
// Boot trail: how far each boot got, kept in NVS and shown on the next boot
// (the USB console drops on reset, so the screen is the only reliable log).
// ---------------------------------------------------------------------------

typedef struct {
    uint8_t reason;  // esp_reset_reason_t of that boot
    uint8_t stage;   // tab5_boot_stage_t reached
    uint8_t panel;   // tab5_panel_t
    uint8_t how;     // 0 ? / 1 probe / 2 retry / 3 saved / 4 default
    uint16_t vmin;   // lowest INA226 bus voltage seen during boot, mV (0 = no INA226)
    uint8_t vstage;  // boot stage when vmin was seen
    uint16_t vnow;   // last bus voltage sample, mV
} boot_trail_t;

static boot_trail_t s_trail, s_prev_trail;
static bool s_have_prev;

static void trail_save(void)
{
    nvs_handle_t h;
    if (nvs_open("pyxel_tab5", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, "trail", &s_trail, sizeof s_trail) == ESP_OK) nvs_commit(h);
    nvs_close(h);
}

static void trail_load_prev(void)
{
    nvs_handle_t h;
    size_t n = sizeof s_prev_trail;
    if (nvs_open("pyxel_tab5", NVS_READONLY, &h) != ESP_OK) return;
    s_have_prev = nvs_get_blob(h, "trail", &s_prev_trail, &n) == ESP_OK && n == sizeof s_prev_trail;
    nvs_close(h);
}

void tab5_board_mark_stage(tab5_boot_stage_t stage)
{
    if (stage > s_trail.stage) {
        s_trail.stage = stage;
        trail_save();
    }
}

static const char *reason_name(int r)
{
    static char num[8];
    switch (r) {
    case ESP_RST_POWERON: return "PWR";
    case ESP_RST_EXT: return "EXT";
    case ESP_RST_SW: return "SW";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "IWDT";
    case ESP_RST_TASK_WDT: return "TWDT";
    case ESP_RST_WDT: return "WDT";
    case ESP_RST_DEEPSLEEP: return "SLEEP";
    case ESP_RST_BROWNOUT: return "BOD";
    case ESP_RST_USB: return "USB";
    case ESP_RST_JTAG: return "JTAG";
    case ESP_RST_PWR_GLITCH: return "GLITCH";
    case ESP_RST_CPU_LOCKUP: return "LOCKUP";
    default:
        snprintf(num, sizeof num, "N%d", r);  // numeric, so it cannot be misread
        return num;
    }
}


// After a brownout, ESP-IDF restarts with a *software* system reset, which
// leaves the analog/LP side (LDOs, MIPI PHY power, ...) as it was. Do one
// full chip reset through the RTC watchdog instead, like the panic handler.
static void full_chip_reset(void)
{
    wdt_hal_context_t rtc_wdt = RWDT_HAL_CONTEXT_DEFAULT();
    wdt_hal_init(&rtc_wdt, WDT_RWDT, 0, false);
    wdt_hal_write_protect_disable(&rtc_wdt);
    wdt_hal_config_stage(&rtc_wdt, WDT_STAGE0, 5000, WDT_STAGE_ACTION_RESET_RTC);
    wdt_hal_enable(&rtc_wdt);
    wdt_hal_write_protect_enable(&rtc_wdt);
    while (true) {
        esp_rom_delay_us(1000);
    }
}

static uint8_t s_gt911_addr = ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP;
static const char *s_detect_how = "?";

static tab5_panel_t probe_panel(void)
{
    if (i2c_master_probe(s_i2c, ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP, 50) == ESP_OK) {
        s_gt911_addr = ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP;
        return TAB5_PANEL_ILI9881C;
    }
    if (i2c_master_probe(s_i2c, ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS, 50) == ESP_OK) {
        s_gt911_addr = ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS;
        return TAB5_PANEL_ILI9881C;
    }
    if (i2c_master_probe(s_i2c, ESP_LCD_TOUCH_IO_I2C_ST7123_ADDRESS, 50) == ESP_OK) {
        esp_lcd_panel_io_handle_t io = NULL;
        esp_lcd_panel_io_i2c_config_t io_cfg = ESP_LCD_TOUCH_IO_I2C_ST7123_CONFIG();
        tab5_panel_t type = TAB5_PANEL_ST7123;
        if (esp_lcd_new_panel_io_i2c(s_i2c, &io_cfg, &io) == ESP_OK) {
            uint8_t fw = 0;
            if (esp_lcd_panel_io_rx_param(io, 0x0000, &fw, 1) == ESP_OK && fw == 1) {
                type = TAB5_PANEL_ST7121;
            }
            esp_lcd_panel_io_del(io);
        }
        return type;
    }
    return TAB5_PANEL_UNKNOWN;
}

// The panel type is told by its touch controller. Right after power-up or a
// brownout reset the controller may not answer yet, so retry for ~1 s, then
// fall back to the panel found on an earlier boot (never guess blindly: the
// wrong panel driver leaves the screen black).
static tab5_panel_t detect_panel(void)
{
    for (int i = 0; i < 20; i++) {
        tab5_panel_t t = probe_panel();
        if (t != TAB5_PANEL_UNKNOWN) {
            s_detect_how = i == 0 ? "probe" : "retry";
            s_trail.how = i == 0 ? 1 : 2;
            if (settings_get("panel", 0) != t) settings_set("panel", t);
            if (i) ESP_LOGW(TAG, "touch controller answered after %d retries", i);
            return t;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    int saved = settings_get("panel", TAB5_PANEL_UNKNOWN);
    if (saved > TAB5_PANEL_UNKNOWN && saved <= TAB5_PANEL_ST7121) {
        ESP_LOGW(TAG, "no touch controller answered; using panel from an earlier boot");
        s_detect_how = "saved";
        s_trail.how = 3;
        return (tab5_panel_t)saved;
    }
    ESP_LOGW(TAG, "no touch controller answered; assuming ILI9881C");
    s_detect_how = "default";
    s_trail.how = 4;
    return TAB5_PANEL_ILI9881C;
}

// ---------------------------------------------------------------------------
// Power monitor (INA226 at 0x41, battery rail): voltage and its minimum during boot
// ---------------------------------------------------------------------------

static i2c_master_dev_handle_t s_ina;
static volatile uint16_t s_vmin = 0xFFFF;

static int ina_read_mv(void)
{
    uint8_t reg = 0x02, d[2];
    if (i2c_master_transmit_receive(s_ina, &reg, 1, d, 2, I2C_TIMEOUT_MS) != ESP_OK) return -1;
    return (((int)d[0] << 8 | d[1]) * 125) / 100;  // 1.25 mV / LSB
}

static void power_monitor_task(void *arg)
{
    TickType_t start = xTaskGetTickCount();
    while (true) {
        int mv = ina_read_mv();
        if (mv > 0) {
            s_trail.vnow = (uint16_t)mv;
            if (mv < s_vmin) {
                s_vmin = (uint16_t)mv;
                s_trail.vmin = (uint16_t)mv;
                s_trail.vstage = s_trail.stage;
            }
        }
        // Fast sampling (2 ms) for the first 15 s, slow afterwards.
        bool early = xTaskGetTickCount() - start < pdMS_TO_TICKS(15000);
        vTaskDelay(pdMS_TO_TICKS(early ? 2 : 200));
    }
}

static void power_monitor_init(void)
{
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x41,
        .scl_speed_hz = 400000,
    };
    if (i2c_master_probe(s_i2c, 0x41, 50) != ESP_OK) return;
    if (i2c_master_bus_add_device(s_i2c, &cfg, &s_ina) != ESP_OK) return;
    // No averaging, 1.1 ms conversions, shunt + bus continuous: short dips stay visible.
    uint8_t conf[3] = {0x00, 0x41, 0x27};
    if (i2c_master_transmit(s_ina, conf, 3, I2C_TIMEOUT_MS) != ESP_OK) return;
    vTaskDelay(pdMS_TO_TICKS(5));
    xTaskCreatePinnedToCore(power_monitor_task, "pwrmon", 3072, NULL, 2, NULL, 0);
}

int tab5_board_bus_mv(void)
{
    return s_trail.vnow;
}

// ---------------------------------------------------------------------------
// Backlight
// ---------------------------------------------------------------------------

static esp_err_t backlight_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_12_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "ledc timer");
    const ledc_channel_config_t ch = {
        .gpio_num = LCD_BACKLIGHT,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_1,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
    };
    return ledc_channel_config(&ch);
}

void tab5_board_backlight(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 4095 * percent / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);
}

// ---------------------------------------------------------------------------
// Display
// ---------------------------------------------------------------------------

static esp_err_t display_init(void)
{
    static esp_ldo_channel_handle_t phy_ldo;
    esp_ldo_channel_config_t ldo_cfg = {.chan_id = DSI_PHY_LDO_CH, .voltage_mv = DSI_PHY_LDO_MV};
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo_cfg, &phy_ldo), TAG, "DSI PHY LDO");

    const bool ili = (s_panel_type == TAB5_PANEL_ILI9881C);
    const bool st7121 = (s_panel_type == TAB5_PANEL_ST7121);

    esp_lcd_dsi_bus_handle_t dsi_bus = NULL;
    esp_lcd_dsi_bus_config_t bus_cfg = {
        .bus_id = 0,
        .num_data_lanes = 2,
        .phy_clk_src = MIPI_DSI_PHY_CLK_SRC_DEFAULT,
        .lane_bit_rate_mbps = ili ? 730 : 965,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_cfg, &dsi_bus), TAG, "DSI bus");

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_dbi_io_config_t dbi_cfg = {.virtual_channel = 0, .lcd_cmd_bits = 8, .lcd_param_bits = 8};
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(dsi_bus, &dbi_cfg, &io), TAG, "DBI io");

    esp_lcd_dpi_panel_config_t dpi_cfg = {
        .virtual_channel = 0,
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
        .dpi_clock_freq_mhz = ili ? 60 : 70,
        .pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565,
        .num_fbs = 1,
        .video_timing = {
            .h_size = TAB5_PANEL_W,
            .v_size = TAB5_PANEL_H,
        },
        .flags.use_dma2d = true,
    };
    if (ili) {
        dpi_cfg.video_timing.hsync_back_porch = 140;
        dpi_cfg.video_timing.hsync_pulse_width = 40;
        dpi_cfg.video_timing.hsync_front_porch = 40;
        dpi_cfg.video_timing.vsync_back_porch = 20;
        dpi_cfg.video_timing.vsync_pulse_width = 4;
        dpi_cfg.video_timing.vsync_front_porch = 20;
    } else {
        dpi_cfg.video_timing.hsync_pulse_width = 2;
        dpi_cfg.video_timing.hsync_back_porch = 40;
        dpi_cfg.video_timing.hsync_front_porch = 40;
        dpi_cfg.video_timing.vsync_pulse_width = st7121 ? 20 : 2;
        dpi_cfg.video_timing.vsync_back_porch = st7121 ? 24 : 8;
        dpi_cfg.video_timing.vsync_front_porch = st7121 ? 200 : 220;
    }

    if (ili) {
        ili9881c_vendor_config_t vendor = {
            .init_cmds = tab5_lcd_ili9881c_specific_init_code_default,
            .init_cmds_size = sizeof(tab5_lcd_ili9881c_specific_init_code_default) /
                              sizeof(tab5_lcd_ili9881c_specific_init_code_default[0]),
            .mipi_config = {.dsi_bus = dsi_bus, .dpi_config = &dpi_cfg, .lane_num = 2},
        };
        esp_lcd_panel_dev_config_t dev_cfg = {
            .bits_per_pixel = 16,
            .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
            .reset_gpio_num = -1,
            .vendor_config = &vendor,
        };
        ESP_RETURN_ON_ERROR(esp_lcd_new_panel_ili9881c(io, &dev_cfg, &s_panel), TAG, "ili9881c");
    } else if (st7121) {
        st7121_vendor_config_t vendor = {
            .mipi_config = {.dsi_bus = dsi_bus, .dpi_config = &dpi_cfg},
        };
        esp_lcd_panel_dev_config_t dev_cfg = {
            .reset_gpio_num = -1,
            .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
            .data_endian = LCD_RGB_DATA_ENDIAN_LITTLE,
            .bits_per_pixel = 24,
            .vendor_config = &vendor,
        };
        ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7121(io, &dev_cfg, &s_panel), TAG, "st7121");
    } else {
        st7123_vendor_config_t vendor = {
            .init_cmds = st7123_vendor_specific_init_default,
            .init_cmds_size = sizeof(st7123_vendor_specific_init_default) /
                              sizeof(st7123_vendor_specific_init_default[0]),
            .mipi_config = {.dsi_bus = dsi_bus, .dpi_config = &dpi_cfg, .lane_num = 2},
        };
        esp_lcd_panel_dev_config_t dev_cfg = {
            .reset_gpio_num = -1,
            .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
            .data_endian = LCD_RGB_DATA_ENDIAN_LITTLE,
            .bits_per_pixel = 24,
            .vendor_config = &vendor,
        };
        ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7123(io, &dev_cfg, &s_panel), TAG, "st7123");
    }

    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel), TAG, "panel reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel), TAG, "panel init");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(s_panel, true), TAG, "panel on");

    void *fb = NULL;
    ESP_RETURN_ON_ERROR(esp_lcd_dpi_panel_get_frame_buffer(s_panel, 1, &fb), TAG, "get fb");
    s_fb = fb;
    memset(s_fb, 0, TAB5_PANEL_W * TAB5_PANEL_H * 2);
    tab5_board_framebuffer_flush(s_fb, TAB5_PANEL_W * TAB5_PANEL_H * 2);
    return ESP_OK;
}

uint16_t *tab5_board_framebuffer(void)
{
    return s_fb;
}

void tab5_board_framebuffer_flush(void *start, size_t bytes)
{
    // The DPI controller reads the framebuffer from PSRAM by DMA: write back the cache.
    uintptr_t align = 128;  // >= L2 cache line
    uintptr_t s = (uintptr_t)start & ~(align - 1);
    uintptr_t e = ((uintptr_t)start + bytes + align - 1) & ~(align - 1);
    uintptr_t fb_end = (uintptr_t)s_fb + TAB5_PANEL_W * TAB5_PANEL_H * 2;
    if (e > fb_end) e = fb_end;
    esp_cache_msync((void *)s, e - s, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}

// ---------------------------------------------------------------------------
// Touch
// ---------------------------------------------------------------------------

static esp_err_t touch_init(void)
{
    const esp_lcd_touch_config_t tp_cfg = {
        .x_max = TAB5_PANEL_W,
        .y_max = TAB5_PANEL_H,
        .rst_gpio_num = -1,
        .int_gpio_num = TOUCH_INT_GPIO,
    };
    esp_lcd_panel_io_handle_t io = NULL;
    if (s_panel_type == TAB5_PANEL_ILI9881C) {
        esp_lcd_panel_io_i2c_config_t io_cfg = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();
        io_cfg.dev_addr = s_gt911_addr;
        io_cfg.scl_speed_hz = 100000;
        ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(s_i2c, &io_cfg, &io), TAG, "gt911 io");
        return esp_lcd_touch_new_i2c_gt911(io, &tp_cfg, &s_touch);
    }
    esp_lcd_panel_io_i2c_config_t io_cfg = ESP_LCD_TOUCH_IO_I2C_ST7123_CONFIG();
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(s_i2c, &io_cfg, &io), TAG, "st7123 touch io");
    return esp_lcd_touch_new_i2c_st7123(io, &tp_cfg, &s_touch);
}

bool tab5_board_touch(int *x, int *y)
{
    if (!s_touch) {
        return false;
    }
    if (esp_lcd_touch_read_data(s_touch) != ESP_OK) {
        return false;
    }
    esp_lcd_touch_point_data_t pt[1];
    uint8_t n = 0;
    if (esp_lcd_touch_get_data(s_touch, pt, &n, 1) != ESP_OK || n == 0) {
        return false;
    }
    *x = pt[0].x;
    *y = pt[0].y;
    return true;
}

int tab5_board_touch_points(int *xs, int *ys, int max)
{
    if (!s_touch || max <= 0) return 0;
    if (esp_lcd_touch_read_data(s_touch) != ESP_OK) return 0;
    esp_lcd_touch_point_data_t pt[5];
    uint8_t n = 0;
    if (max > 5) max = 5;
    if (esp_lcd_touch_get_data(s_touch, pt, &n, max) != ESP_OK) return 0;
    for (int i = 0; i < n; i++) {
        xs[i] = pt[i].x;
        ys[i] = pt[i].y;
    }
    return n;
}

// ---------------------------------------------------------------------------
// Audio: ES8388 DAC over I2S, speaker amp enabled by IO expander 1 P1
// (same wiring and codec driver as the official BSP; output only)
// ---------------------------------------------------------------------------

#define I2S_PORT  1
#define I2S_MCLK  30
#define I2S_BCLK  27
#define I2S_WS    29
#define I2S_DOUT  26

static i2s_chan_handle_t s_i2s_tx;
static esp_codec_dev_handle_t s_spk;
static int s_volume = 85;

esp_err_t tab5_board_audio_init(uint32_t sample_rate)
{
    if (s_spk) {
        return ESP_OK;
    }
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_PORT, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan_cfg, &s_i2s_tx, NULL), TAG, "i2s channel");
    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate),
        .slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_MCLK,
            .bclk = I2S_BCLK,
            .ws = I2S_WS,
            .dout = I2S_DOUT,
            .din = I2S_GPIO_UNUSED,
        },
    };
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_i2s_tx, &std_cfg), TAG, "i2s std");
    ESP_RETURN_ON_ERROR(i2s_channel_enable(s_i2s_tx), TAG, "i2s enable");

    audio_codec_i2s_cfg_t i2s_cfg = {.port = I2S_PORT, .tx_handle = s_i2s_tx, .rx_handle = NULL};
    const audio_codec_data_if_t *data_if = audio_codec_new_i2s_data(&i2s_cfg);
    audio_codec_i2c_cfg_t i2c_cfg = {.port = I2C_PORT, .addr = ES8388_CODEC_DEFAULT_ADDR, .bus_handle = s_i2c};
    const audio_codec_ctrl_if_t *ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();
    ESP_RETURN_ON_FALSE(data_if && ctrl_if && gpio_if, ESP_FAIL, TAG, "codec interfaces");
    es8388_codec_cfg_t es_cfg = {
        .ctrl_if = ctrl_if,
        .gpio_if = gpio_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .master_mode = false,
        .pa_pin = -1,  // amp is on IO expander 1 P1, switched on below
        .hw_gain = {.pa_voltage = 5.0, .codec_dac_voltage = 3.3},
    };
    const audio_codec_if_t *es = es8388_codec_new(&es_cfg);
    ESP_RETURN_ON_FALSE(es, ESP_FAIL, TAG, "es8388");
    esp_codec_dev_cfg_t dev_cfg = {.dev_type = ESP_CODEC_DEV_TYPE_OUT, .codec_if = es, .data_if = data_if};
    s_spk = esp_codec_dev_new(&dev_cfg);
    ESP_RETURN_ON_FALSE(s_spk, ESP_FAIL, TAG, "codec dev");
    esp_codec_dev_sample_info_t fs = {.sample_rate = sample_rate, .channel = 2, .bits_per_sample = 16};
    ESP_RETURN_ON_FALSE(esp_codec_dev_open(s_spk, &fs) == ESP_CODEC_DEV_OK, ESP_FAIL, TAG, "codec open");
    // Switch the speaker amp on only once the display has been on for 500 ms,
    // then raise the volume step by step (no inrush to the amp at once).
    esp_codec_dev_set_out_vol(s_spk, 0);
    TickType_t settle = pdMS_TO_TICKS(500);
    TickType_t since = xTaskGetTickCount() - s_display_on_tick;
    if (s_display_on_tick && since < settle) vTaskDelay(settle - since);
    speaker_amp(true);
    vTaskDelay(pdMS_TO_TICKS(50));
    esp_codec_dev_set_out_mute(s_spk, s_volume == 0);
    for (int v = 10; v < s_volume; v += 10) {
        esp_codec_dev_set_out_vol(s_spk, v);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    esp_codec_dev_set_out_vol(s_spk, s_volume);
    ESP_LOGI(TAG, "audio: ES8388 %u Hz stereo 16-bit", (unsigned)sample_rate);
    return ESP_OK;
}

void tab5_board_audio_volume(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    s_volume = percent;
    if (s_spk) {
        esp_codec_dev_set_out_mute(s_spk, percent == 0);
        esp_codec_dev_set_out_vol(s_spk, percent);
    }
    settings_set("vol", percent);
}

int tab5_board_audio_get_volume(void)
{
    return s_volume;
}

void tab5_board_audio_write(const int16_t *stereo, size_t frames)
{
    if (s_spk) {
        esp_codec_dev_write(s_spk, (void *)stereo, (int)(frames * 4));
    }
}

const char *tab5_board_boot_info(void)
{
    static char buf[40];
    snprintf(buf, sizeof buf, "NOW %s/%s RST:%s", tab5_board_panel_name(), s_detect_how,
             reason_name(esp_reset_reason()));
    return buf;
}

static void power_info(char *buf, size_t n, const boot_trail_t *t)
{
    // The INA226 sits on the battery rail (official demo: battery voltage), not
    // on USB 5V. Without a battery that rail only floats around 1 V.
    if (t->vnow == 0) {
        snprintf(buf, n, "BAT --");
    } else if (t->vnow < 2000) {
        snprintf(buf, n, "BAT none (%u.%02uV)", t->vnow / 1000, (t->vnow % 1000) / 10);
    } else {
        snprintf(buf, n, "BAT %u.%02uV MIN %u.%02uV@%u", t->vnow / 1000, (t->vnow % 1000) / 10,
                 t->vmin / 1000, (t->vmin % 1000) / 10, t->vstage);
    }
}

// Line 2: battery voltage (INA226 bus voltage), its minimum during boot and that stage.
const char *tab5_board_prev_power_info(void)
{
    static char buf[40];
    if (!s_have_prev) return "";
    power_info(buf, sizeof buf, &s_prev_trail);
    return buf;
}

const char *tab5_board_power_info(void)
{
    static char buf[40];
    power_info(buf, sizeof buf, &s_trail);
    return buf;
}

const char *tab5_board_prev_boot_info(void)
{
    static char buf[40];
    if (!s_have_prev) return "PREV none";
    static const char *panels[] = {"?", "ILI9881C", "ST7123", "ST7121"};
    snprintf(buf, sizeof buf, "PREV %s RST:%s STG:%u", panels[s_prev_trail.panel & 3],
             reason_name(s_prev_trail.reason), s_prev_trail.stage);
    return buf;
}

tab5_panel_t tab5_board_panel(void)
{
    return s_panel_type;
}

const char *tab5_board_panel_name(void)
{
    switch (s_panel_type) {
    case TAB5_PANEL_ILI9881C: return "ILI9881C";
    case TAB5_PANEL_ST7123: return "ST7123";
    case TAB5_PANEL_ST7121: return "ST7121";
    default: return "unknown";
    }
}

esp_err_t tab5_board_init(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .i2c_port = I2C_PORT,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t nvs = nvs_flash_init();
    if (nvs == ESP_ERR_NVS_NO_FREE_PAGES || nvs == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }
    s_volume = settings_get("vol", 85);
    trail_load_prev();
    s_trail = (boot_trail_t){.reason = (uint8_t)esp_reset_reason(), .stage = TAB5_STAGE_BOOT};
    trail_save();
    ESP_LOGI(TAG, "reset reason %d", (int)esp_reset_reason());
    // Only power-on, the reset pin and the RTC watchdog reset the whole chip.
    // After any other reset (esptool's reset over USB, a brownout, a panic,
    // esp_restart, ...) the MIPI-DSI side can be left in a state where the
    // panel stays black although frames are drawn, so reset everything once.
    // An NVS flag makes sure this happens at most once in a row.
    esp_reset_reason_t why = esp_reset_reason();
    bool full = why == ESP_RST_POWERON || why == ESP_RST_EXT || why == ESP_RST_WDT || why == ESP_RST_DEEPSLEEP;
    if (settings_get("fullrst", 0)) {
        settings_set("fullrst", 0);
    } else if (!full) {
        ESP_LOGW(TAG, "reset reason %d is not a full chip reset: resetting the whole chip once", (int)why);
        settings_set("fullrst", 1);
        full_chip_reset();
    }

    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_cfg, &s_i2c), TAG, "i2c");
    ESP_RETURN_ON_ERROR(io_expander_init(), TAG, "io expander");
    power_monitor_init();

    s_panel_type = detect_panel();
    ESP_LOGI(TAG, "panel: %s (%s)", tab5_board_panel_name(), s_detect_how);
    s_trail.panel = s_panel_type;
    tab5_board_mark_stage(TAB5_STAGE_PANEL);

    ESP_RETURN_ON_ERROR(backlight_init(), TAG, "backlight");
    lcd_touch_reset();
    ESP_RETURN_ON_ERROR(display_init(), TAG, "display");
    tab5_board_mark_stage(TAB5_STAGE_DISPLAY);
    // Ramp the backlight up instead of switching it on at once.
    for (int p = 5; p <= 80; p += 5) {
        tab5_board_backlight(p);
        vTaskDelay(pdMS_TO_TICKS(15));
    }
    s_display_on_tick = xTaskGetTickCount();

    if (touch_init() != ESP_OK) {
        ESP_LOGW(TAG, "touch init failed; continuing without touch");
        s_touch = NULL;
    }
    tab5_board_mark_stage(TAB5_STAGE_TOUCH);
    return ESP_OK;
}
