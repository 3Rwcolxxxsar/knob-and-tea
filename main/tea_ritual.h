#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int width;
    int height;
    int encoder_a;
    int encoder_b;
    int encoder_push;
    int edges_per_click;
    bool reverse;
} tea_ritual_config_t;

// Call once after starting the LVGL adapter. The adapter owns all panel transfers.
esp_err_t tea_ritual_start(lv_display_t *display, const tea_ritual_config_t *config);

#ifdef __cplusplus
}
#endif
