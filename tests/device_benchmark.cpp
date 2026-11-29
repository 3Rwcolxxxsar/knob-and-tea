#include "device_benchmark.hpp"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
constexpr unsigned perScene = 240, count = perScene * 3;
int64_t completedAt[count + 8]{};
int64_t renderedUs[count]{};
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
unsigned completed = 0, drawn = 0, first = 0;
volatile bool lastBand = false;
bool reported = false;
esp_lcd_panel_io_callbacks_t original{};
void *originalContext = nullptr;

bool IRAM_ATTR completedTransfer(esp_lcd_panel_io_handle_t io,
                               esp_lcd_panel_io_event_data_t *event, void *) {
    if (lastBand) {
        portENTER_CRITICAL_ISR(&lock);
        if (completed < count + 8) completedAt[completed] = esp_timer_get_time();
        ++completed;
        portEXIT_CRITICAL_ISR(&lock);
    }
    return original.on_color_trans_done ? original.on_color_trans_done(io,event,originalContext) : false;
}
unsigned completedCount() {
    portENTER_CRITICAL(&lock);
    const unsigned result = completed;
    portEXIT_CRITICAL(&lock);
    return result;
}
}

extern "C" esp_err_t __real_esp_lcd_panel_io_register_event_callbacks(
    esp_lcd_panel_io_handle_t, const esp_lcd_panel_io_callbacks_t *, void *);
extern "C" esp_err_t __wrap_esp_lcd_panel_io_register_event_callbacks(
    esp_lcd_panel_io_handle_t io, const esp_lcd_panel_io_callbacks_t *callbacks, void *context) {
    original = *callbacks;
    originalContext = context;
    auto observer = *callbacks;
    observer.on_color_trans_done = completedTransfer;
    return __real_esp_lcd_panel_io_register_event_callbacks(io,&observer,context);
}

extern "C" esp_err_t __real_esp_lcd_panel_draw_bitmap(
    esp_lcd_panel_handle_t, int, int, int, int, const void *);
extern "C" esp_err_t __wrap_esp_lcd_panel_draw_bitmap(
    esp_lcd_panel_handle_t panel, int x1, int y1, int x2, int y2, const void *pixels) {
    lastBand = y2 == 480;
    return __real_esp_lcd_panel_draw_bitmap(panel,x1,y1,x2,y2,pixels);
}

bool tea_benchmark_step(tea::State &state) {
    if (reported) return false;
    if (drawn == count) {
        if (completedCount() < first + count) return false;
        reported = true;
        ESP_LOGI("TEA_BENCH", "RESULT begin frames=%u first=%u completed=%u PSRAM=%u DMA=%u",
                 count,first,completedCount(),unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
                 unsigned(heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)));
        for (unsigned i=0;i<count;++i) {
            ESP_LOGI("TEA_BENCH", "FRAME %u %lld %lld",i,completedAt[first+i],renderedUs[i]);
            if (i%16==15) vTaskDelay(1);
        }
        ESP_LOGI("TEA_BENCH", "RESULT end");
        return false;
    }
    if (!drawn) {
        first = completedCount();
        ESP_LOGI("TEA_BENCH", "START 720 frames: serve, brew, knob-controlled highpour; dt=0.033 warmup=20/scene");
        ESP_LOGI("TEA_BENCH", "Rendering core=%d",xPortGetCoreID());
    }
    const unsigned frame = drawn % perScene;
    if (!frame) {
        state.start(drawn/perScene==1 ? tea::Phase::Brew : tea::Phase::Serve);
        state.lidProgress = 1;
    }
    if(drawn/perScene==2) {
        state.highPour.enabled=true;
        state.target=frame<40 ? .4f : frame<140 ? 1 : frame<190 ? .5f : 0;
    } else state.target = .72f + .27f * sinf(frame * .045f);
    state.camera.targetYaw = .6f * sinf(frame * .035f);
    state.camera.targetPitch = .55f + .32f * sinf(frame * .027f);
    state.advance(.033f);
    return true;
}

void tea_benchmark_rendered(int64_t microseconds) { renderedUs[drawn++] = microseconds; }
