// pyxel_port_* : the hardware side of pyxel-core's ESP32-P4 platform
// (engine/pyxel-core/src/platform/esp.rs).
//
// Presentation: Pyxel's indexed screen + palette -> RGB565, nearest-neighbour
// scaled into the panel framebuffer. On the ESP32-P4 the scaling and rotation
// are done by the PPA (pixel processing accelerator) by DMA, in parallel with
// the next frame; the CPU path below is the fallback (and the host test path). With CONFIG_PYXEL_TAB5_LANDSCAPE the
// logical display is 1280x720 and is rotated in software onto the 720x1280
// portrait panel.

#include <string.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"
#include "tab5_pyxel.h"
#if CONFIG_SOC_PPA_SUPPORTED
#include "driver/ppa.h"
#endif

static const char *TAG = "pyxel_port";

#if CONFIG_PYXEL_TAB5_LANDSCAPE
#define LOGICAL_W TAB5_PANEL_H
#define LOGICAL_H TAB5_PANEL_W
#else
#define LOGICAL_W TAB5_PANEL_W
#define LOGICAL_H TAB5_PANEL_H
#endif

#ifndef CONFIG_PYXEL_TAB5_ROTATE_180
#define CONFIG_PYXEL_TAB5_ROTATE_180 0
#endif

// Panel pixel (px, py) -> logical pixel (lx, ly).
static inline void panel_to_logical(int px, int py, int *lx, int *ly)
{
#if CONFIG_PYXEL_TAB5_LANDSCAPE
    int x = py, y = TAB5_PANEL_W - 1 - px;
#else
    int x = px, y = py;
#endif
#if CONFIG_PYXEL_TAB5_ROTATE_180
    x = LOGICAL_W - 1 - x;
    y = LOGICAL_H - 1 - y;
#endif
    *lx = x;
    *ly = y;
}

uint32_t pyxel_port_ticks_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

void pyxel_port_delay_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms ? ms : 1));
}

void pyxel_port_display_size(uint32_t *width, uint32_t *height)
{
    *width = LOGICAL_W;
    *height = LOGICAL_H;
}

void pyxel_port_set_title(const char *title)
{
    ESP_LOGI(TAG, "title: %s", title);
}

// ---------------------------------------------------------------------------
// Present
// ---------------------------------------------------------------------------

static int32_t *s_row_base;  // per panel row: index offset, or -1 (border)
static int32_t *s_col_off;   // per panel column: index offset, or -1 (border)
static uint16_t s_lut[256];
static struct {
    uint32_t w, h;
    int32_t sx, sy;
    float scale;
} s_layout;
static bool s_layout_valid;

static inline uint16_t rgb24_to_565(uint32_t c)
{
    return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}

static int src_coord(int l, int origin, float scale, int size)
{
    int d = l - origin;
    if (d < 0) return -1;
    int s = (int)floorf((float)d / scale);
    return s < size ? s : -1;
}

static void vpad_layout(int sx, int bw);

static void build_layout(uint32_t w, uint32_t h, int32_t sx, int32_t sy, float scale)
{
    if (!s_row_base) {
        s_row_base = heap_caps_malloc(sizeof(int32_t) * TAB5_PANEL_H, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        s_col_off = heap_caps_malloc(sizeof(int32_t) * TAB5_PANEL_W, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    }
    // In landscape, a panel row is a logical column and a panel column a logical row.
    for (int py = 0; py < TAB5_PANEL_H; py++) {
        int lx, ly;
        panel_to_logical(0, py, &lx, &ly);
#if CONFIG_PYXEL_TAB5_LANDSCAPE
        int s = src_coord(lx, sx, scale, w);
        s_row_base[py] = s;
#else
        int s = src_coord(ly, sy, scale, h);
        s_row_base[py] = s < 0 ? -1 : s * (int)w;
#endif
    }
    for (int px = 0; px < TAB5_PANEL_W; px++) {
        int lx, ly;
        panel_to_logical(px, 0, &lx, &ly);
#if CONFIG_PYXEL_TAB5_LANDSCAPE
        int s = src_coord(ly, sy, scale, h);
        s_col_off[px] = s < 0 ? -1 : s * (int)w;
#else
        int s = src_coord(lx, sx, scale, w);
        s_col_off[px] = s;
#endif
    }
    s_layout.w = w;
    s_layout.h = h;
    s_layout.sx = sx;
    s_layout.sy = sy;
    s_layout.scale = scale;
    s_layout_valid = true;
    vpad_layout(sx, (int)(w * scale));

    // Borders: clear the whole panel once per layout change.
    uint16_t *fb = tab5_board_framebuffer();
    memset(fb, 0, TAB5_PANEL_W * TAB5_PANEL_H * 2);
    tab5_board_framebuffer_flush(fb, TAB5_PANEL_W * TAB5_PANEL_H * 2);
}

static void count_present(void)
{
    static uint32_t presented;
    presented++;
    if (presented == 1) tab5_board_mark_stage(TAB5_STAGE_FRAME);
    if (presented == 300) tab5_board_mark_stage(TAB5_STAGE_RUNNING);
}

// Logical pixel -> panel pixel (inverse of panel_to_logical).
static void logical_to_panel(int lx, int ly, int *px, int *py)
{
#if CONFIG_PYXEL_TAB5_ROTATE_180
    lx = LOGICAL_W - 1 - lx;
    ly = LOGICAL_H - 1 - ly;
#endif
#if CONFIG_PYXEL_TAB5_LANDSCAPE
    *px = TAB5_PANEL_W - 1 - ly;
    *py = lx;
#else
    *px = lx;
    *py = ly;
#endif
}

#if CONFIG_SOC_PPA_SUPPORTED
static ppa_client_handle_t s_ppa;
static SemaphoreHandle_t s_ppa_done;
static uint16_t *s_ppa_in[2];
static size_t s_ppa_in_size;
static int s_ppa_cur;
static bool s_ppa_busy, s_ppa_failed;
static ppa_srm_rotation_angle_t s_ppa_angle;
static bool s_ppa_mirror_x, s_ppa_mirror_y;

static bool IRAM_ATTR ppa_done_cb(ppa_client_handle_t c, ppa_event_data_t *e, void *user)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_ppa_done, &woken);
    return woken == pdTRUE;
}

// Which PPA rotation turns the logical image into the panel's orientation?
// The driver says "counter-clockwise", which depends on the y direction, so
// find out with an 8x8 test picture: mark logical (0,0) and see where it lands.
static bool ppa_find_rotation(void)
{
    // Where logical top-left and top-right must go on the panel (in an 8x8 square).
    int tl_x, tl_y, tr_x, tr_y;
    logical_to_panel(0, 0, &tl_x, &tl_y);
    logical_to_panel(LOGICAL_W - 1, 0, &tr_x, &tr_y);
    bool want_tl_right = tl_x > TAB5_PANEL_W / 2, want_tl_bottom = tl_y > TAB5_PANEL_H / 2;
    bool want_tr_right = tr_x > TAB5_PANEL_W / 2, want_tr_bottom = tr_y > TAB5_PANEL_H / 2;

    uint16_t *in = heap_caps_aligned_calloc(128, 1, 128, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    uint16_t *out = heap_caps_aligned_calloc(128, 1, 128, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!in || !out) {
        free(in);
        free(out);
        return false;
    }
    bool found = false;
    const ppa_srm_rotation_angle_t angles[] = {PPA_SRM_ROTATION_ANGLE_0, PPA_SRM_ROTATION_ANGLE_90,
                                               PPA_SRM_ROTATION_ANGLE_180, PPA_SRM_ROTATION_ANGLE_270};
    for (int a = 0; a < 4 && !found; a++) {
        memset(in, 0, 128);
        in[0] = 0xF800;      // top-left
        in[7] = 0x07E0;      // top-right
        memset(out, 0, 128);
        ppa_srm_oper_config_t op = {
            .in = {.buffer = in, .pic_w = 8, .pic_h = 8, .block_w = 8, .block_h = 8,
                   .srm_cm = PPA_SRM_COLOR_MODE_RGB565},
            .out = {.buffer = out, .buffer_size = 128, .pic_w = 8, .pic_h = 8,
                    .srm_cm = PPA_SRM_COLOR_MODE_RGB565},
            .rotation_angle = angles[a],
            .scale_x = 1.0f,
            .scale_y = 1.0f,
            .mode = PPA_TRANS_MODE_BLOCKING,
        };
        if (ppa_do_scale_rotate_mirror(s_ppa, &op) != ESP_OK) break;
        int tl = -1, tr = -1;
        for (int i = 0; i < 64; i++) {
            if (out[i] == 0xF800) tl = i;
            if (out[i] == 0x07E0) tr = i;
        }
        if (tl < 0 || tr < 0) continue;
        bool tl_right = tl % 8 >= 4, tl_bottom = tl / 8 >= 4;
        bool tr_right = tr % 8 >= 4, tr_bottom = tr / 8 >= 4;
        if (tl_right == want_tl_right && tl_bottom == want_tl_bottom && tr_right == want_tr_right &&
            tr_bottom == want_tr_bottom) {
            s_ppa_angle = angles[a];
            found = true;
        }
    }
    free(in);
    free(out);
    ESP_LOGI(TAG, "PPA rotation: %s (angle index %d)", found ? "found" : "NOT found", (int)s_ppa_angle);
    return found;
}

static bool ppa_init(uint32_t w, uint32_t h)
{
    if (s_ppa_failed) return false;
    if (!s_ppa) {
        ppa_client_config_t cfg = {.oper_type = PPA_OPERATION_SRM, .max_pending_trans_num = 1};
        if (ppa_register_client(&cfg, &s_ppa) != ESP_OK) goto fail;
        ppa_event_callbacks_t cbs = {.on_trans_done = ppa_done_cb};
        if (ppa_client_register_event_callbacks(s_ppa, &cbs) != ESP_OK) goto fail;
        s_ppa_done = xSemaphoreCreateBinary();
        if (!s_ppa_done || !ppa_find_rotation()) goto fail;
    }
    size_t need = (w * h * 2 + 127) & ~(size_t)127;
    if (need > s_ppa_in_size) {
        for (int i = 0; i < 2; i++) {
            free(s_ppa_in[i]);
            s_ppa_in[i] = heap_caps_aligned_alloc(128, need, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
            if (!s_ppa_in[i]) s_ppa_in[i] = heap_caps_aligned_alloc(128, need, MALLOC_CAP_SPIRAM);
            if (!s_ppa_in[i]) goto fail;
        }
        s_ppa_in_size = need;
    }
    return true;
fail:
    ESP_LOGW(TAG, "PPA not available: scaling on the CPU");
    s_ppa_failed = true;
    return false;
}

static void ppa_wait(void)
{
    if (s_ppa_busy) {
        xSemaphoreTake(s_ppa_done, portMAX_DELAY);
        s_ppa_busy = false;
    }
}

static bool ppa_present(const uint8_t *indices, uint32_t w, uint32_t h)
{
    float scale = s_layout.scale;
    int bw = (int)(w * scale), bh = (int)(h * scale);
    // The PPA scales in 1/16 steps; keep the CPU path for anything else and
    // for screens that do not fit in the panel.
    if (scale * 16 != floorf(scale * 16) || scale >= 16 || s_layout.sx < 0 || s_layout.sy < 0 ||
        s_layout.sx + bw > LOGICAL_W || s_layout.sy + bh > LOGICAL_H || !ppa_init(w, h)) {
        return false;
    }
    // Wait for the previous frame's transfer: its input buffer is free again.
    ppa_wait();
    uint16_t *in = s_ppa_in[s_ppa_cur];
    s_ppa_cur ^= 1;
    for (uint32_t i = 0, n = w * h; i < n; i++) {
        in[i] = s_lut[indices[i]];
    }
    int ax, ay, bx, by;
    logical_to_panel(s_layout.sx, s_layout.sy, &ax, &ay);
    logical_to_panel(s_layout.sx + bw - 1, s_layout.sy + bh - 1, &bx, &by);
    ppa_srm_oper_config_t op = {
        .in = {.buffer = in, .pic_w = w, .pic_h = h, .block_w = w, .block_h = h,
               .srm_cm = PPA_SRM_COLOR_MODE_RGB565},
        .out = {.buffer = tab5_board_framebuffer(), .buffer_size = TAB5_PANEL_W * TAB5_PANEL_H * 2,
                .pic_w = TAB5_PANEL_W, .pic_h = TAB5_PANEL_H,
                .block_offset_x = ax < bx ? ax : bx, .block_offset_y = ay < by ? ay : by,
                .srm_cm = PPA_SRM_COLOR_MODE_RGB565},
        .rotation_angle = s_ppa_angle,
        .scale_x = scale,
        .scale_y = scale,
        .mirror_x = s_ppa_mirror_x,
        .mirror_y = s_ppa_mirror_y,
        .mode = PPA_TRANS_MODE_NON_BLOCKING,
    };
    if (ppa_do_scale_rotate_mirror(s_ppa, &op) != ESP_OK) {
        ESP_LOGW(TAG, "PPA transfer failed: scaling on the CPU from now on");
        s_ppa_failed = true;
        return false;
    }
    s_ppa_busy = true;
    return true;
}
#else
static void ppa_wait(void) {}
static bool ppa_present(const uint8_t *indices, uint32_t w, uint32_t h)
{
    return false;
}
#endif

// 'H': the last frame was scaled by the PPA hardware, 'C': on the CPU.
static char s_present_mode = '-';
char pyxel_port_present_mode(void)
{
    return s_present_mode;
}

void pyxel_port_present(const uint8_t *indices, uint32_t width, uint32_t height,
                        const uint32_t *palette, uint32_t num_colors,
                        int32_t screen_x, int32_t screen_y, float screen_scale)
{
    uint16_t *fb = tab5_board_framebuffer();
    if (!fb) return;
    if (!s_layout_valid || s_layout.w != width || s_layout.h != height || s_layout.sx != screen_x ||
        s_layout.sy != screen_y || s_layout.scale != screen_scale) {
        ppa_wait();  // no PPA transfer into the framebuffer while it is cleared
        build_layout(width, height, screen_x, screen_y, screen_scale);
    }
    for (uint32_t i = 0; i < 256; i++) {
        s_lut[i] = rgb24_to_565(i < num_colors ? palette[i] : 0);
    }

    if (ppa_present(indices, width, height)) {
        s_present_mode = 'H';
        count_present();
        return;
    }
    s_present_mode = 'C';

    int first = -1, last = -1;
    const uint16_t *prev_row = NULL;
    int32_t prev_base = -2;
    for (int py = 0; py < TAB5_PANEL_H; py++) {
        int32_t base = s_row_base[py];
        if (base < 0) continue;
        if (first < 0) first = py;
        last = py;
        uint16_t *row = fb + py * TAB5_PANEL_W;
        if (base == prev_base) {
            // Scaled up: this panel row shows the same source line as the last one.
            memcpy(row, prev_row, TAB5_PANEL_W * 2);
            continue;
        }
        for (int px = 0; px < TAB5_PANEL_W; px++) {
            int32_t off = s_col_off[px];
            if (off >= 0) {
                row[px] = s_lut[indices[base + off]];
            }
        }
        prev_row = row;
        prev_base = base;
    }
    count_present();
    if (first >= 0) {
        tab5_board_framebuffer_flush(fb + first * TAB5_PANEL_W, (size_t)(last - first + 1) * TAB5_PANEL_W * 2);
    }
}

// ---------------------------------------------------------------------------
// Touch -> logical coordinates
// ---------------------------------------------------------------------------

// Touch: the panel reports up to 5 points. Points on the game screen become
// the mouse (the first one); points in the side borders drive the on-screen
// gamepad when there is room for it (landscape, game narrower than 1280).
//
// On-screen gamepad (keys as Pyxel's own key codes, see platform/key.rs):
//   left border : D-pad  -> KEY_UP/DOWN/LEFT/RIGHT + GAMEPAD1_BUTTON_DPAD_*
//   right border: A      -> KEY_Z, KEY_SPACE, KEY_RETURN, GAMEPAD1_BUTTON_A
//                 B      -> KEY_X, GAMEPAD1_BUTTON_B
//                 HOME (top, hold 1 s) -> pyxel_port_exit_requested()
// Without borders, holding the top-left corner of the screen for 2 s is HOME.
// ---------------------------------------------------------------------------

#define K_RETURN 0x0Du
#define K_SPACE  0x20u
#define K_X      0x78u
#define K_Z      0x7Au
#define K_RIGHT  0x4000004Fu
#define K_LEFT   0x40000050u
#define K_DOWN   0x40000051u
#define K_UP     0x40000052u
#define GP1      0x50000200u
#define GP_A     (GP1 + 6)
#define GP_B     (GP1 + 7)
#define GP_UP    (GP1 + 17)
#define GP_DOWN  (GP1 + 18)
#define GP_LEFT  (GP1 + 19)
#define GP_RIGHT (GP1 + 20)

enum { PAD_UP = 1, PAD_DOWN = 2, PAD_LEFT = 4, PAD_RIGHT = 8, PAD_A = 16, PAD_B = 32, PAD_HOME = 64 };

#define MAX_TOUCH 5

static int s_vpad_mode = 1;  // 0 off, 1 when there is room
static bool s_vpad_on;
static int s_pad_state, s_pad_drawn = -1;
static volatile bool s_exit_req;
static uint32_t s_home_since;
static struct {
    float dx, dy, dr;          // D-pad centre and radius (logical px)
    float ax, ay, bx, by, br;  // A / B centres and radius
    int hx, hy, hw, hh;        // HOME button rectangle
    int lw, rx;                // left border width, right border start
} s_pad;

void pyxel_port_set_vpad(int mode)
{
    s_vpad_mode = mode;
    s_pad_drawn = -1;
}

bool pyxel_port_exit_requested(void)
{
    return s_exit_req;
}

void pyxel_port_clear_exit(void)
{
    s_exit_req = false;
}

// Called from build_layout (logical layout of the game screen is known).
static void vpad_layout(int sx, int bw)
{
#if CONFIG_PYXEL_TAB5_LANDSCAPE
    int left = sx, right = LOGICAL_W - (sx + bw);
    s_vpad_on = s_vpad_mode && left >= 120 && right >= 120;
#else
    s_vpad_on = false;
#endif
    if (!s_vpad_on) return;
    s_pad.lw = left;
    s_pad.rx = sx + bw;
    s_pad.dx = left / 2.0f;
    s_pad.dy = LOGICAL_H * 0.62f;
    s_pad.dr = fminf(left * 0.42f, 110);
    float rc = s_pad.rx + right / 2.0f;
    s_pad.br = fminf(right * 0.2f, 52);
    s_pad.ax = rc + right * 0.18f;
    s_pad.ay = LOGICAL_H * 0.66f;
    s_pad.bx = rc - right * 0.18f;
    s_pad.by = LOGICAL_H * 0.50f;
    s_pad.hw = 96 < right - 20 ? 96 : right - 20;
    s_pad.hh = 44;
    s_pad.hx = (int)rc - s_pad.hw / 2;
    s_pad.hy = 24;
    s_pad_drawn = -1;
}

static int pad_hit(int lx, int ly)
{
    if (!s_vpad_on) return 0;
    if (lx < s_pad.lw) {
        float dx = lx - s_pad.dx, dy = ly - s_pad.dy;
        float d = sqrtf(dx * dx + dy * dy);
        if (d < s_pad.dr * 0.2f || d > s_pad.dr * 1.6f) return 0;
        int st = 0;
        if (dx / d > 0.38f) st |= PAD_RIGHT;
        if (dx / d < -0.38f) st |= PAD_LEFT;
        if (dy / d > 0.38f) st |= PAD_DOWN;
        if (dy / d < -0.38f) st |= PAD_UP;
        return st;
    }
    if (lx >= s_pad.rx) {
        if (lx >= s_pad.hx && lx < s_pad.hx + s_pad.hw && ly >= s_pad.hy && ly < s_pad.hy + s_pad.hh) return PAD_HOME;
        float da = hypotf(lx - s_pad.ax, ly - s_pad.ay), db = hypotf(lx - s_pad.bx, ly - s_pad.by);
        if (da < s_pad.br * 1.5f && da <= db) return PAD_A;
        if (db < s_pad.br * 1.5f) return PAD_B;
    }
    return 0;
}

static inline void fb_put(uint16_t *fb, int lx, int ly, uint16_t c)
{
    int px, py;
    logical_to_panel(lx, ly, &px, &py);
    fb[py * TAB5_PANEL_W + px] = c;
}

// Write back the cache for a logical rectangle (whole panel rows/columns it covers).
static void flush_logical_box(int x0, int y0, int x1, int y1)
{
    uint16_t *fb = tab5_board_framebuffer();
    int ax, ay, bx, by;
    logical_to_panel(x0, y0, &ax, &ay);
    logical_to_panel(x1 - 1, y1 - 1, &bx, &by);
    int r0 = ay < by ? ay : by, r1 = ay < by ? by : ay;
    tab5_board_framebuffer_flush(fb + r0 * TAB5_PANEL_W, (size_t)(r1 - r0 + 1) * TAB5_PANEL_W * 2);
}

// Pixel colour of the gamepad at logical (lx, ly) for pad state st.
static uint16_t pad_pixel(int lx, int ly, int st)
{
    const uint16_t bg = 0x0000, base = 0x4A69, lit = 0xFFFF, edge = 0x8410;
    if (lx < s_pad.lw) {
        float r = s_pad.dr, arm = r * 0.36f;
        float dx = lx - s_pad.dx, dy = ly - s_pad.dy;
        bool h = fabsf(dy) <= arm && fabsf(dx) <= r, v = fabsf(dx) <= arm && fabsf(dy) <= r;
        if (!h && !v) return bg;
        bool on = (dx > arm && (st & PAD_RIGHT)) || (dx < -arm && (st & PAD_LEFT)) ||
                  (dy > arm && (st & PAD_DOWN)) || (dy < -arm && (st & PAD_UP));
        bool rim = (h && fabsf(dy) > arm - 3 && fabsf(dx) > arm) || (v && fabsf(dx) > arm - 3 && fabsf(dy) > arm) ||
                   (h && fabsf(dx) > r - 3) || (v && fabsf(dy) > r - 3);
        return on ? lit : rim ? edge : base;
    }
    float da = hypotf(lx - s_pad.ax, ly - s_pad.ay), db = hypotf(lx - s_pad.bx, ly - s_pad.by);
    if (da <= s_pad.br) return da > s_pad.br - 3 ? edge : (st & PAD_A) ? 0xFE79 : 0xF9E7;
    if (db <= s_pad.br) return db > s_pad.br - 3 ? edge : (st & PAD_B) ? 0xFFB6 : 0xFEA0;
    if (lx >= s_pad.hx && lx < s_pad.hx + s_pad.hw && ly >= s_pad.hy && ly < s_pad.hy + s_pad.hh) {
        int x = lx - s_pad.hx, y = ly - s_pad.hy;
        if (x < 2 || y < 2 || x >= s_pad.hw - 2 || y >= s_pad.hh - 2) return edge;
        int ix = x - s_pad.hw / 2, iy = y - 8;  // a small house icon
        bool roof = iy >= 0 && iy < 12 && abs(ix) <= iy + 1;
        bool body = iy >= 12 && iy < 28 && abs(ix) <= 9 && !(iy >= 18 && abs(ix) <= 3);
        bool held = st & PAD_HOME;
        return (roof || body) ? (held ? 0xFFE0 : lit) : (held ? 0x4208 : 0x2104);
    }
    return bg;
}

static void draw_pad_box(uint16_t *fb, int x0, int y0, int x1, int y1, int st)
{
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > LOGICAL_W) x1 = LOGICAL_W;
    if (y1 > LOGICAL_H) y1 = LOGICAL_H;
    if (x0 >= x1 || y0 >= y1) return;
    for (int ly = y0; ly < y1; ly++) {
        for (int lx = x0; lx < x1; lx++) fb_put(fb, lx, ly, pad_pixel(lx, ly, st));
    }
    flush_logical_box(x0, y0, x1, y1);
}

// Draws the gamepad into the side borders of the panel framebuffer (only the
// boxes around the D-pad, A, B and HOME; the borders are black already).
static void vpad_draw(void)
{
    uint16_t *fb = tab5_board_framebuffer();
    if (!fb || !s_vpad_on || s_pad_drawn == s_pad_state) return;
    ppa_wait();
    int st = s_pad_state;
    int r = (int)s_pad.dr + 1, br = (int)s_pad.br + 1;
    draw_pad_box(fb, (int)s_pad.dx - r, (int)s_pad.dy - r, (int)s_pad.dx + r + 1, (int)s_pad.dy + r + 1, st);
    draw_pad_box(fb, (int)s_pad.ax - br, (int)s_pad.ay - br, (int)s_pad.ax + br + 1, (int)s_pad.ay + br + 1, st);
    draw_pad_box(fb, (int)s_pad.bx - br, (int)s_pad.by - br, (int)s_pad.bx + br + 1, (int)s_pad.by + br + 1, st);
    draw_pad_box(fb, s_pad.hx, s_pad.hy, s_pad.hx + s_pad.hw, s_pad.hy + s_pad.hh, st);
    s_pad_drawn = st;
}

static pyxel_port_touch_t s_mouse;

static void poll_touch(void)
{
    static uint32_t last_ms;
    uint32_t now = pyxel_port_ticks_ms();
    if (now - last_ms < 10) return;  // at most every 10 ms (I2C)
    last_ms = now;

    int xs[MAX_TOUCH], ys[MAX_TOUCH];
    int n = tab5_board_touch_points(xs, ys, MAX_TOUCH);
    int st = 0;
    bool mouse = false;
    for (int i = 0; i < n; i++) {
        int lx, ly;
        panel_to_logical(xs[i], ys[i], &lx, &ly);
        int hit = pad_hit(lx, ly);
        bool in_border = s_vpad_on && (lx < s_pad.lw || lx >= s_pad.rx);
        if (in_border) {
            st |= hit;
        } else if (!mouse) {
            mouse = true;
            s_mouse.x = lx;
            s_mouse.y = ly;
        }
    }
    s_mouse.pressed = mouse;

    // HOME: the button held 1 s, or (no gamepad) the top-left corner held 2 s.
    bool home = (st & PAD_HOME) || (!s_vpad_on && mouse && s_mouse.x < 64 && s_mouse.y < 64 &&
                                    s_layout_valid);
    uint32_t hold_ms = s_vpad_on ? 1000 : 2000;
    if (home) {
        if (!s_home_since) s_home_since = now ? now : 1;
        if (now - s_home_since >= hold_ms) s_exit_req = true;
    } else {
        s_home_since = 0;
    }
    s_pad_state = st;
}

bool pyxel_port_read_touch(pyxel_port_touch_t *touch)
{
    poll_touch();
    *touch = s_mouse;
    return true;
}

uint32_t pyxel_port_read_keys(uint32_t *keys, uint32_t max)
{
    poll_touch();
    vpad_draw();
    uint32_t n = 0;
#define ADD(k)                    \
    do {                          \
        if (n < max) keys[n++] = (k); \
    } while (0)
    int st = s_pad_state;
    if (st & PAD_UP) { ADD(K_UP); ADD(GP_UP); }
    if (st & PAD_DOWN) { ADD(K_DOWN); ADD(GP_DOWN); }
    if (st & PAD_LEFT) { ADD(K_LEFT); ADD(GP_LEFT); }
    if (st & PAD_RIGHT) { ADD(K_RIGHT); ADD(GP_RIGHT); }
    if (st & PAD_A) { ADD(K_Z); ADD(K_SPACE); ADD(K_RETURN); ADD(GP_A); }
    if (st & PAD_B) { ADD(K_X); ADD(GP_B); }
#undef ADD
    return n;
}

// ---------------------------------------------------------------------------
// Audio (pull model, like SDL): a task asks the engine for mono i16 samples
// (pyxel_port_audio_fill, with the audio lock held), duplicates them to
// stereo and writes them to the ES8388 over I2S. The blocking I2S write paces
// the task at the sample rate.
// ---------------------------------------------------------------------------

#define AUDIO_TASK_STACK 16384
#define AUDIO_TASK_PRIO  (configMAX_PRIORITIES - 4)
#define AUDIO_TASK_CORE  1

static SemaphoreHandle_t s_audio_mutex;
static TaskHandle_t s_audio_task;
static volatile bool s_audio_paused = true;
static volatile bool s_audio_running;
static uint32_t s_audio_chunk;

static void ensure_audio_mutex(void)
{
    if (!s_audio_mutex) {
        s_audio_mutex = xSemaphoreCreateRecursiveMutex();
    }
}

void pyxel_port_audio_lock(void)
{
    ensure_audio_mutex();
    xSemaphoreTakeRecursive(s_audio_mutex, portMAX_DELAY);
}

void pyxel_port_audio_unlock(void)
{
    xSemaphoreGiveRecursive(s_audio_mutex);
}

static void audio_task(void *arg)
{
    (void)arg;
    const uint32_t n = s_audio_chunk;
    int16_t *mono = heap_caps_malloc(n * sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    int16_t *stereo = heap_caps_malloc(n * 2 * sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!mono || !stereo) {
        ESP_LOGE(TAG, "audio: out of memory");
        vTaskDelete(NULL);
        return;
    }
    while (true) {
        if (s_audio_running && !s_audio_paused) {
            pyxel_port_audio_lock();
            pyxel_port_audio_fill(mono, n);
            pyxel_port_audio_unlock();
        } else {
            memset(mono, 0, n * sizeof(int16_t));
        }
        for (uint32_t i = 0; i < n; i++) {
            stereo[2 * i] = mono[i];
            stereo[2 * i + 1] = mono[i];
        }
        tab5_board_audio_write(stereo, n);
    }
}

bool pyxel_port_audio_start(uint32_t sample_rate, uint32_t buffer_size)
{
    ensure_audio_mutex();
    if (!s_audio_task) {
        if (tab5_board_audio_init(sample_rate) != ESP_OK) {
            return false;
        }
        // Pyxel asks for 512 samples (23 ms); render in halves to keep latency low.
        s_audio_chunk = buffer_size > 256 ? buffer_size / 2 : (buffer_size ? buffer_size : 256);
        if (xTaskCreatePinnedToCore(audio_task, "pyxel_audio", AUDIO_TASK_STACK, NULL, AUDIO_TASK_PRIO,
                                    &s_audio_task, AUDIO_TASK_CORE) != pdPASS) {
            return false;
        }
        ESP_LOGI(TAG, "audio: %u Hz, %u-sample chunks", (unsigned)sample_rate, (unsigned)s_audio_chunk);
    }
    s_audio_running = true;
    s_audio_paused = false;
    return true;
}

void pyxel_port_audio_pause(bool paused)
{
    s_audio_paused = paused;
}

void pyxel_port_audio_stop(void)
{
    // Keep the task and the codec; only stop pulling from the engine.
    s_audio_running = false;
}
