#pragma once
// Only ESP-IDF peripherals are simulated. Canvas, events and timers use real LVGL 9.4.
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include "lvgl.h"

using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_ERR_NO_MEM = 1, ESP_ERR_INVALID_ARG = 2;
namespace sdk {
inline int failAt = 0, calls = 0, failGpio = -1, count = 0, button = 1;
inline int units = 0, channels = 0, flushes = 0, readCalls = 0;
inline bool noPsram = false, readError = false;
inline int64_t now = 1000000;
inline int operation() { return ++calls == failAt ? ESP_ERR_NO_MEM : ESP_OK; }
}
inline const char *esp_err_to_name(int error) { return error ? "INJECTED_ERROR" : "ESP_OK"; }
inline void test_log(const char *tag, const char *format, ...) {
    std::printf("%s: ", tag);
    va_list args;
    va_start(args, format);
    std::vprintf(format, args);
    va_end(args);
    std::puts("");
}
#define ESP_LOGI(...) test_log(__VA_ARGS__)
#define ESP_LOGW(...) test_log(__VA_ARGS__)
#define ESP_LOGE(...) test_log(__VA_ARGS__)
#define ESP_RETURN_ON_ERROR(expr, tag, ...) do { const int error = (expr); if (error) return error; } while (0)
#define ESP_GOTO_ON_ERROR(expr, label, tag, ...) do { ret = (expr); if (ret) goto label; } while (0)

using gpio_num_t = int;
constexpr int GPIO_MODE_INPUT = 0, GPIO_PULLUP_ENABLE = 1;
#define GPIO_IS_VALID_GPIO(pin) ((pin) >= 0 && (pin) < 49)
struct gpio_config_t { uint64_t pin_bit_mask; int mode, pull_up_en; };
inline int gpio_config(const gpio_config_t *config) {
    return sdk::failGpio >= 0 && (config->pin_bit_mask & (1ULL << sdk::failGpio)) ? ESP_ERR_INVALID_ARG : ESP_OK;
}
inline int gpio_get_level(int) { return sdk::button; }
using pcnt_unit_handle_t = void *;
using pcnt_channel_handle_t = void *;
struct pcnt_unit_config_t { int low_limit, high_limit; struct { int accum_count; } flags; };
struct pcnt_glitch_filter_config_t { int max_glitch_ns; };
struct pcnt_chan_config_t { int edge_gpio_num, level_gpio_num; };
constexpr int PCNT_CHANNEL_EDGE_ACTION_DECREASE = 0, PCNT_CHANNEL_EDGE_ACTION_INCREASE = 1;
constexpr int PCNT_CHANNEL_LEVEL_ACTION_KEEP = 0, PCNT_CHANNEL_LEVEL_ACTION_INVERSE = 1;
inline int pcnt_new_unit(const pcnt_unit_config_t *, void **out) {
    assert(sdk::flushes > 0); // Regresses the original abort-before-first-frame ordering.
    const int error = sdk::operation();
    if (!error) { *out = new int; ++sdk::units; }
    return error;
}
inline int pcnt_new_channel(void *, const pcnt_chan_config_t *, void **out) {
    const int error = sdk::operation();
    if (!error) { *out = new int; ++sdk::channels; }
    return error;
}
inline int pcnt_del_unit(void *unit) { delete static_cast<int *>(unit); --sdk::units; return 0; }
inline int pcnt_del_channel(void *channel) { delete static_cast<int *>(channel); --sdk::channels; return 0; }
inline int pcnt_unit_set_glitch_filter(void *, const pcnt_glitch_filter_config_t *) { return sdk::operation(); }
inline int pcnt_channel_set_edge_action(void *, int, int) { return sdk::operation(); }
inline int pcnt_channel_set_level_action(void *, int, int) { return sdk::operation(); }
inline int pcnt_unit_add_watch_point(void *, int) { return sdk::operation(); }
inline int pcnt_unit_enable(void *) { return sdk::operation(); }
inline int pcnt_unit_clear_count(void *) { return sdk::operation(); }
inline int pcnt_unit_start(void *) { return sdk::operation(); }
inline int pcnt_unit_disable(void *) { return 0; }
inline int pcnt_unit_stop(void *) { return 0; }
inline int pcnt_unit_get_count(void *, int *count) {
    ++sdk::readCalls;
    *count = sdk::count;
    return sdk::readError ? ESP_ERR_INVALID_ARG : ESP_OK;
}
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2, MALLOC_CAP_DMA = 4, MALLOC_CAP_INTERNAL = 8;
inline void *heap_caps_malloc(size_t bytes, int) { return sdk::noPsram ? nullptr : std::malloc(bytes); }
inline void heap_caps_free(void *buffer) { std::free(buffer); }
inline size_t heap_caps_get_free_size(int) { return sdk::noPsram ? 0 : 4000000; }
inline size_t heap_caps_get_largest_free_block(int caps) { return heap_caps_get_free_size(caps); }
inline int64_t esp_timer_get_time() { return sdk::now; }
inline int esp_lv_adapter_lock(int) { return 0; }
inline void esp_lv_adapter_unlock() {}
inline int esp_lv_adapter_refresh_now(lv_display_t *display) { lv_refr_now(display); return 0; }
