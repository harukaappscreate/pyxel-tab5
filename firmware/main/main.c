// Pyxel on M5Stack Tab5: board start-up, then one app (menuconfig: Pyxel Tab5 app).
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"
#include "tab5_pyxel.h"
#include "cube_dash.h"

static const char *TAG = "main";

void app_main(void)
{
    ESP_ERROR_CHECK(tab5_board_init());
    ESP_LOGI(TAG, "free PSRAM %u, internal %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
#if CONFIG_PYXEL_TAB5_APP_CUBE_DASH
    cube_dash_main();
#else
    demo_main();
#endif
    ESP_LOGE(TAG, "app returned");
}
