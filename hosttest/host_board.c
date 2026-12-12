// Host stand-in for tab5_board.c: RAM framebuffer, scripted touch, PPM dump.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tab5_pyxel.h"

static uint16_t fb[TAB5_PANEL_W * TAB5_PANEL_H];
static int frames;
static volatile int audio_done;
static int64_t fake_us;

int64_t esp_timer_get_time(void) { return fake_us; }
void vTaskDelay(uint32_t t) { fake_us += (int64_t)t * 1000; }

esp_err_t tab5_board_init(void) { return ESP_OK; }
tab5_panel_t tab5_board_panel(void) { return TAB5_PANEL_ST7123; }
const char *tab5_board_panel_name(void) { return "HOST"; }
uint16_t *tab5_board_framebuffer(void) { return fb; }
void tab5_board_backlight(int p) { (void)p; }

static void dump(const char *path)
{
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", TAB5_PANEL_W, TAB5_PANEL_H);
    for (int i = 0; i < TAB5_PANEL_W * TAB5_PANEL_H; i++) {
        uint16_t c = fb[i];
        unsigned char rgb[3] = {(c >> 11) << 3, ((c >> 5) & 63) << 2, (c & 31) << 3};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

// Environment (all optional):
//   SHOTS="60,200"      frames to dump as <OUT prefix>_<frame>.ppm (default: frame 90 to OUT)
//   END=400             frame to exit at (default: last shot)
//   TAPS="30:128:70,..." taps at frame:x:y in game-screen pixels (held 2 frames)
//   SCALE=5             game-screen scale on the logical display (for TAPS)
// Without TAPS: the old scripted touch on the demo's "-" button.
static bool want_shot(int f)
{
    const char *s = getenv("SHOTS");
    if (!s) return f == 90;
    while (*s) {
        if (atoi(s) == f) return true;
        while (*s && *s != ',') s++;
        if (*s) s++;
    }
    return false;
}

static int end_frame(void)
{
    if (getenv("END")) return atoi(getenv("END"));
    const char *s = getenv("SHOTS");
    int last = 90;
    while (s && *s) {
        last = atoi(s);
        while (*s && *s != ',') s++;
        if (*s) s++;
    }
    return last;
}

void tab5_board_framebuffer_flush(void *start, size_t bytes)
{
    (void)start;
    // Called once per present for the screen area (and once per layout change).
    // (With SHOTS, every flush counts: a full-panel game flushes the whole panel.)
    if (bytes != sizeof fb || getenv("SHOTS")) {
        frames++;
        if (want_shot(frames)) {
            char path[256];
            const char *out = getenv("OUT") ? getenv("OUT") : "out.ppm";
            if (getenv("SHOTS")) {
                snprintf(path, sizeof path, "%s_%d.ppm", out, frames);
            } else {
                snprintf(path, sizeof path, "%s", out);
            }
            dump(path);
        }
        if (frames >= end_frame() && (audio_done || getenv("SHOTS"))) exit(0);
    }
}

// Game-screen (gx, gy) -> native panel pixel, for landscape + 180 degrees.
static void game_to_panel(int gx, int gy, int *px, int *py)
{
    int scale = getenv("SCALE") ? atoi(getenv("SCALE")) : 5;
    int lx = gx * scale + scale / 2, ly = gy * scale + scale / 2;
    *px = ly;
    *py = TAB5_PANEL_H - 1 - lx;
}

bool tab5_board_touch(int *x, int *y)
{
    const char *s = getenv("TAPS");
    if (!s) {
        if (frames >= 40 && frames < 95) { *x = 615; *y = 468; return true; } // demo "-" button
        return false;
    }
    while (*s) {
        int f = 0, gx = 0, gy = 0;
        if (sscanf(s, "%d:%d:%d", &f, &gx, &gy) == 3 && frames >= f && frames < f + 2) {
            game_to_panel(gx, gy, x, y);
            return true;
        }
        while (*s && *s != ',') s++;
        if (*s) s++;
    }
    return false;
}

// ---- audio: record what the engine renders, as the codec would play it ----
#define WAV_SECONDS 12
static int16_t wav[22050 * WAV_SECONDS * 2];
static size_t wav_frames;


esp_err_t tab5_board_audio_init(uint32_t sr) { printf("host audio init %u\n", sr); return ESP_OK; }
static int host_vol = 85;
void tab5_board_audio_volume(int p) { host_vol = p < 0 ? 0 : p > 100 ? 100 : p; printf("volume -> %d\n", host_vol); }
int tab5_board_audio_get_volume(void) { return host_vol; }
const char *tab5_board_boot_info(void) { return "NOW ST7123/probe RST:WDT"; }
const char *tab5_board_prev_boot_info(void) { return "PREV ST7123 RST:WDT STG:6"; }
const char *tab5_board_power_info(void) { return "BAT none (1.01V)"; }
const char *tab5_board_prev_power_info(void) { return "BAT 7.62V MIN 7.41V@3"; }
int tab5_board_bus_mv(void) { return 4980; }
uint32_t tab5_board_get_u32(const char *key, uint32_t def) { (void)key; return def; }
void tab5_board_set_u32(const char *key, uint32_t value) { (void)key; (void)value; }
void tab5_board_mark_stage(tab5_boot_stage_t s) { (void)s; }
void tab5_board_audio_write(const int16_t *st, size_t frames)
{
    if (audio_done) { usleep(1000); return; }
    for (size_t i = 0; i < frames && wav_frames < 22050 * WAV_SECONDS; i++, wav_frames++) {
        wav[2 * wav_frames] = st[2 * i];
        wav[2 * wav_frames + 1] = st[2 * i + 1];
    }
    if (wav_frames >= 22050 * WAV_SECONDS) {
        FILE *f = fopen(getenv("WAV") ? getenv("WAV") : "out.wav", "wb");
        uint32_t data = wav_frames * 4, riff = 36 + data, sr = 22050, br = sr * 4, fmt = 16;
        uint16_t pcm = 1, ch = 2, ba = 4, bits = 16;
        fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmt, 4, 1, f);
        fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f);
        fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
        fwrite(wav, 4, wav_frames, f); fclose(f);
        audio_done = 1;
    }
}

struct targ { void (*fn)(void *); void *arg; };
static void *trampoline(void *p) { struct targ *t = p; t->fn(t->arg); return NULL; }
int xTaskCreatePinnedToCore(void (*fn)(void *), const char *name, uint32_t stack, void *arg, int prio,
                            TaskHandle_t *h, int core)
{
    (void)name; (void)stack; (void)prio; (void)core;
    static struct targ t; t.fn = fn; t.arg = arg;
    pthread_t th; pthread_create(&th, NULL, trampoline, &t); *h = (void *)th; return pdPASS;
}
void vTaskDelete(TaskHandle_t h) { (void)h; pthread_exit(NULL); }

// Multi-touch: the scripted touch above, plus PAD="frame0-frame1:gx:gy" extra
// points in logical display pixels (e.g. on the on-screen gamepad).
int tab5_board_touch_points(int *xs, int *ys, int max)
{
    int n = 0;
    if (max > 0 && tab5_board_touch(&xs[0], &ys[0])) n = 1;
    const char *s = getenv("PAD");
    while (s && *s && n < max) {
        int f0, f1, lx, ly;
        if (sscanf(s, "%d-%d:%d:%d", &f0, &f1, &lx, &ly) == 4 && frames >= f0 && frames < f1) {
            // logical -> panel (landscape, 180 degrees)
            xs[n] = ly;
            ys[n] = TAB5_PANEL_H - 1 - lx;
            n++;
        }
        while (*s && *s != ',') s++;
        if (*s) s++;
    }
    return n;
}
