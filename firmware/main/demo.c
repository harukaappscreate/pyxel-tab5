// The first demo (2D): Pyxel's real Rust core draws, the C side
// only shows its screen on the panel and feeds touch as the mouse.
#include <math.h>
#include <stdio.h>
#include "tab5_pyxel.h"
#include "cube_dash.h"


// A short original loop (melody + bass) and a tap sound, in Pyxel MML.
static const char *MML_MELODY = "T132 @1 V70 Q85 L8 O4 E G >C <B A G E4 D E F A G2 R4 "
                                "E G >C D E D C <A G E D C D2 R4";
static const char *MML_BASS = "T132 @0 V110 Q95 L4 O2 C G A E F C G G C G A E F G C C";
static const char *MML_TAP = "T240 @2 V90 L32 O6 C E G >C";

typedef struct {
    float bx, by, vx, vy;
    int taps;
} app_t;

// Volume buttons (Pyxel screen coordinates, 16x12 each).
#define VOL_MINUS_X 100
#define VOL_PLUS_X  140
#define VOL_Y       70
#define BTN_W       16
#define BTN_H       12

static bool in_rect(int x, int y, int rx, int ry)
{
    return x >= rx && x < rx + BTN_W && y >= ry && y < ry + BTN_H;
}

static void draw_button(int x, int y, const char *label, bool pressed)
{
    pyxel_c_rect(x, y, BTN_W, BTN_H, pressed ? 10 : 5);
    pyxel_c_rectb(x, y, BTN_W, BTN_H, 7);
    pyxel_c_text(x + 7, y + 4, label, 7);
}

static void update(void *ctx)
{
    app_t *a = ctx;
    a->bx += a->vx;
    a->by += a->vy;
    if (a->bx < 8 || a->bx > 152) a->vx = -a->vx;
    if (a->by < 24 || a->by > 112) a->vy = -a->vy;
    if (pyxel_c_btnp(pyxel_c_mouse_button_left())) {
        int mx = pyxel_c_mouse_x(), my = pyxel_c_mouse_y();
        int vol = tab5_board_audio_get_volume();
        if (in_rect(mx, my, VOL_MINUS_X, VOL_Y)) {
            tab5_board_audio_volume(vol - 10);
        } else if (in_rect(mx, my, VOL_PLUS_X, VOL_Y)) {
            tab5_board_audio_volume(vol + 10);
        } else {
            a->taps++;
        }
        pyxel_c_play_mml(3, MML_TAP, false);
    }
}

static void draw(void *ctx)
{
    app_t *a = ctx;
    uint32_t f = pyxel_c_frame_count();
    pyxel_c_cls(1);
    for (int i = 0; i < 16; i++) {
        pyxel_c_rect(4 + i * 9.5f, 4, 8, 8, i);
    }
    pyxel_c_text(36, 16, "Hello, Pyxel on Tab5!", 7);
    pyxel_c_text(56, 24, "SOUND ON", 10);
    pyxel_c_circ(a->bx, a->by, 7, 8 + (f / 15) % 8);
    pyxel_c_circb(a->bx, a->by, 9, 7);
    float t = f * 0.05f;
    pyxel_c_tri(80 + 20 * cosf(t), 80 + 20 * sinf(t), 80 + 20 * cosf(t + 2.094f), 80 + 20 * sinf(t + 2.094f),
                80 + 20 * cosf(t + 4.189f), 80 + 20 * sinf(t + 4.189f), 11);
    if (pyxel_c_btn(pyxel_c_mouse_button_left())) {
        pyxel_c_circb(pyxel_c_mouse_x(), pyxel_c_mouse_y(), 6, 10);
        pyxel_c_pset(pyxel_c_mouse_x(), pyxel_c_mouse_y(), 10);
    }
    char buf[48];
    bool down = pyxel_c_btn(pyxel_c_mouse_button_left());
    int mx = pyxel_c_mouse_x(), my = pyxel_c_mouse_y();
    pyxel_c_text(VOL_MINUS_X + 20, VOL_Y - 8, "VOL", 7);
    draw_button(VOL_MINUS_X, VOL_Y, "-", down && in_rect(mx, my, VOL_MINUS_X, VOL_Y));
    draw_button(VOL_PLUS_X, VOL_Y, "+", down && in_rect(mx, my, VOL_PLUS_X, VOL_Y));
    snprintf(buf, sizeof buf, "%3d", tab5_board_audio_get_volume());
    pyxel_c_text(VOL_MINUS_X + 20, VOL_Y + 4, buf, 10);
    snprintf(buf, sizeof buf, "TAP:%d X:%ld Y:%ld", a->taps, (long)mx, (long)my);
    pyxel_c_text(4, 80, buf, 6);
    pyxel_c_text(4, 88, tab5_board_prev_boot_info(), 13);
    pyxel_c_text(12, 96, tab5_board_prev_power_info(), 13);
    pyxel_c_text(4, 104, tab5_board_boot_info(), 5);
    pyxel_c_text(12, 112, tab5_board_power_info(), 5);
}

void demo_main(void)
{
    if (!pyxel_c_init(160, 120, "Pyxel on Tab5", 30)) {
        return;
    }
    pyxel_c_play_mml(0, MML_MELODY, true);
    pyxel_c_play_mml(1, MML_BASS, true);
    static app_t app = {.bx = 40, .by = 60, .vx = 1.5f, .vy = 1.0f};
    pyxel_c_run(update, draw, &app);
}
