#include "tea_ritual.h"
#include "tea_scene.hpp"
#include "tea_capture.hpp"

#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lv_adapter.h"
#include "esp_timer.h"

#ifdef TEA_BENCHMARK
#include "../tests/device_benchmark.hpp"
#endif

namespace {
constexpr char tag[] = "tea_canvas";
constexpr int counterLimit = 30000;
constexpr int framePeriodMs = 33;
constexpr int64_t buttonDebounceUs = 35000;
constexpr int64_t resetHoldUs = 800000;

struct App {
    tea_ritual_config_t config{};
    uint16_t *pixels = nullptr;
    lv_obj_t *canvas = nullptr;
    tea::State state;
    pcnt_unit_handle_t encoder = nullptr;
    bool encoderReadFailed = false;
    bool buttonReady = false;
    bool touchHeld = false;
    bool touchDragging = false;
    lv_point_t touchStart{},touchPrevious{};
    int previousCount = 0;
    int edgeRemainder = 0;
    bool rawPressed = false;
    bool stablePressed = false;
    bool held = false;
    int64_t rawChanged = 0;
    int64_t pressStarted = 0;
    int64_t previousFrame = 0;
    int64_t statsStarted = 0;
    unsigned frames = 0;
    int64_t renderUs = 0;
    bool redraw = false;
} app;

esp_err_t configureInput(int pin) {
    if (!GPIO_IS_VALID_GPIO(pin)) return ESP_ERR_INVALID_ARG;
    gpio_config_t config{};
    config.pin_bit_mask = 1ULL << pin;
    config.mode = GPIO_MODE_INPUT;
    config.pull_up_en = GPIO_PULLUP_ENABLE;
    return gpio_config(&config);
}

esp_err_t setupEncoder(int a, int b, pcnt_unit_handle_t *out) {
    esp_err_t ret = ESP_OK;
    pcnt_unit_handle_t unit = nullptr;
    pcnt_channel_handle_t first = nullptr;
    pcnt_channel_handle_t second = nullptr;
    bool enabled = false;
    pcnt_unit_config_t config{};
    config.low_limit = -counterLimit;
    config.high_limit = counterLimit;
    config.flags.accum_count = 1;
    pcnt_glitch_filter_config_t filter{};
    filter.max_glitch_ns = 1000;
    pcnt_chan_config_t pins{};
    if (a == b) return ESP_ERR_INVALID_ARG;
    ESP_GOTO_ON_ERROR(configureInput(a), fail, tag, "Encoder A GPIO%d", a);
    ESP_GOTO_ON_ERROR(configureInput(b), fail, tag, "Encoder B GPIO%d", b);
    ESP_GOTO_ON_ERROR(pcnt_new_unit(&config, &unit), fail, tag, "PCNT unit");
    ESP_GOTO_ON_ERROR(pcnt_unit_set_glitch_filter(unit, &filter), fail, tag, "PCNT filter");
    pins.edge_gpio_num = a;
    pins.level_gpio_num = b;
    ESP_GOTO_ON_ERROR(pcnt_new_channel(unit, &pins, &first), fail, tag, "PCNT channel A");
    pins.edge_gpio_num = b;
    pins.level_gpio_num = a;
    ESP_GOTO_ON_ERROR(pcnt_new_channel(unit, &pins, &second), fail, tag, "PCNT channel B");
    ESP_GOTO_ON_ERROR(pcnt_channel_set_edge_action(first, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE), fail, tag, "PCNT edges A");
    ESP_GOTO_ON_ERROR(pcnt_channel_set_edge_action(second, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE), fail, tag, "PCNT edges B");
    ESP_GOTO_ON_ERROR(pcnt_channel_set_level_action(first, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE), fail, tag, "PCNT level A");
    ESP_GOTO_ON_ERROR(pcnt_channel_set_level_action(second, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE), fail, tag, "PCNT level B");
    ESP_GOTO_ON_ERROR(pcnt_unit_add_watch_point(unit, -counterLimit), fail, tag, "PCNT low limit");
    ESP_GOTO_ON_ERROR(pcnt_unit_add_watch_point(unit, counterLimit), fail, tag, "PCNT high limit");
    ESP_GOTO_ON_ERROR(pcnt_unit_enable(unit), fail, tag, "PCNT enable");
    enabled = true;
    ESP_GOTO_ON_ERROR(pcnt_unit_clear_count(unit), fail, tag, "PCNT clear");
    ESP_GOTO_ON_ERROR(pcnt_unit_start(unit), fail, tag, "PCNT start");
    *out = unit;
    return ESP_OK;
fail:
    if (enabled) pcnt_unit_disable(unit);
    if (second) pcnt_del_channel(second);
    if (first) pcnt_del_channel(first);
    if (unit) pcnt_del_unit(unit);
    return ret;
}

void touchEvent(lv_event_t *event) {
    const auto code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESSED) {
        app.touchHeld = app.touchDragging = false;
        if (lv_indev_t *input = lv_indev_active()) {
            lv_indev_get_point(input, &app.touchStart);
            app.touchPrevious = app.touchStart;
        }
    } else if (code == LV_EVENT_SHORT_CLICKED) {
        if (app.touchDragging || app.touchHeld) return;
        app.state.changePhase();
        app.redraw = true;
        ESP_LOGI(tag, "Touch: phase=%s, pot=%.3f cup=%.3f (water preserved)",
                 app.state.phase == tea::Phase::Brew ? "brew" : "serve", app.state.pot, app.state.cup);
    } else if (code == LV_EVENT_LONG_PRESSED) {
        if (app.touchDragging) return;
        app.touchHeld = true;
        app.state.start(app.state.phase);
        app.redraw = true;
        ESP_LOGI(tag, "Touch: reset scene and view");
    } else if (code == LV_EVENT_PRESSING) {
        if (app.touchHeld) return;
        lv_indev_t *input = lv_indev_active();
        if (!input) return;
        lv_point_t point;
        lv_indev_get_point(input, &point);
        if (std::abs(point.x-app.touchStart.x)+std::abs(point.y-app.touchStart.y)>8)
            app.touchDragging = true;
        if (app.touchDragging) {
            app.state.camera.drag(point.x-app.touchPrevious.x,point.y-app.touchPrevious.y);
            app.redraw = true;
        }
        app.touchPrevious = point;
    }
}

void readInputs(int64_t now) {
    if (app.encoder && !app.encoderReadFailed) {
        int count = 0;
        const esp_err_t err = pcnt_unit_get_count(app.encoder, &count);
        if (err == ESP_OK) {
            app.edgeRemainder += (count - app.previousCount) * (app.config.reverse ? -1 : 1);
            app.previousCount = count;
            if (std::abs(app.edgeRemainder) >= app.config.edges_per_click) {
                app.state.turn(app.edgeRemainder / app.config.edges_per_click);
                app.edgeRemainder %= app.config.edges_per_click;
                app.redraw = true;
            }
        } else {
            ESP_LOGW(tag, "Encoder read failed (%s); animation continues", esp_err_to_name(err));
            pcnt_unit_stop(app.encoder);
            pcnt_unit_disable(app.encoder);
            app.encoderReadFailed = true;
        }
    }
    if (!app.buttonReady) return;
    const bool raw = gpio_get_level(static_cast<gpio_num_t>(app.config.encoder_push)) == 0;
    if (raw != app.rawPressed) {
        app.rawPressed = raw;
        app.rawChanged = now;
    }
    if (app.rawPressed != app.stablePressed && now - app.rawChanged >= buttonDebounceUs) {
        app.stablePressed = app.rawPressed;
        if (app.stablePressed) {
            app.pressStarted = now;
            app.held = false;
        } else if (!app.held) {
            app.state.changePhase();
            app.redraw = true;
            ESP_LOGI(tag, "Button: phase=%s", app.state.phase == tea::Phase::Brew ? "brew" : "serve");
        }
    }
    if (app.stablePressed && app.rawPressed && !app.held && now - app.pressStarted >= resetHoldUs) {
        app.state.start(app.state.phase);
        app.held = true;
        app.redraw = true;
        ESP_LOGI(tag, "Button: reset");
    }
}

void drawFrame() {
    tea::Renderer renderer(app.pixels, app.pixels+app.config.width*app.config.height, app.config.width, app.config.height, app.state.camera);
    tea::draw(renderer, app.state);
    // Keep native RGB565 here; the adapter swaps bytes in its own transfer buffer.
    lv_obj_invalidate(app.canvas);
}

void update(lv_timer_t *) {
#ifdef TEA_BENCHMARK
    if (!tea_benchmark_step(app.state)) return;
    const int64_t start = esp_timer_get_time();
    drawFrame();
    tea_benchmark_rendered(esp_timer_get_time() - start);
#else
    const int64_t now = esp_timer_get_time();
    readInputs(now);
    const float dt = tea::clamp((now - app.previousFrame) / 1000000.f, .0001f, app.state.highPourEngaged() ? .25f : .065f);
    app.previousFrame = now;
    const bool moving = app.state.active();
    const float lid_before = app.state.lidProgress;
    const auto high_before = app.state.highPour.stage;
    app.state.advance(dt);
    if(app.state.highPourEngaged() && high_before!=app.state.highPour.stage) {
        const auto tip=app.state.spoutPosition();
        ESP_LOGI(tag,"HighPour: %s knob=%.2f lean=%.2f lift=%.2f nozzle=(%.1f,%.1f,%.1f)",
                 tea::highPourStageName(app.state.highPour.stage),app.state.target,app.state.lean,
                 app.state.highPour.lift,tip.x,tip.y,tip.z);
    }
    if (app.state.phase == tea::Phase::Serve && lid_before < 1 && app.state.lidProgress >= 1)
        ESP_LOGI(tag, "Lid closed automatically");
    if (app.redraw || moving || app.state.active()) {
        const int64_t start = esp_timer_get_time();
        drawFrame();
        app.renderUs += esp_timer_get_time() - start;
        ++app.frames;
        app.redraw = false;
    }
    if (now - app.statsStarted >= 5000000) {
        ESP_LOGI(tag, "Canvas updates=%.1f/s, render avg=%.1fms, free PSRAM=%u, DMA=%u",
                 app.frames * 1000000.0 / (now - app.statsStarted),
                 app.frames ? app.renderUs / (1000.0 * app.frames) : 0.0,
                 unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
                 unsigned(heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)));
        app.frames = 0;
        app.renderUs = 0;
        app.statsStarted = now;
    }
#endif
}
} // namespace

extern "C" esp_err_t tea_ritual_start(lv_display_t *display, const tea_ritual_config_t *config) {
    if (!display || !config || config->width < 2 || config->height < 2 ||
        config->width > 800 || config->height > 800 || config->width % 2 || config->edges_per_click <= 0)
        return ESP_ERR_INVALID_ARG;
    app.config = *config;
    const size_t bytes = config->width * config->height * sizeof(uint16_t);
    app.pixels = static_cast<uint16_t *>(heap_caps_malloc(bytes*2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!app.pixels) {
        ESP_LOGE(tag, "Canvas and depth need %u PSRAM bytes; largest block=%u", unsigned(bytes*2),
                 unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)));
        return ESP_ERR_NO_MEM;
    }
    esp_err_t err = esp_lv_adapter_lock(-1);
    if (err != ESP_OK) {
        heap_caps_free(app.pixels);
        return err;
    }
    lv_obj_t *screen = lv_display_get_screen_active(display);
    lv_obj_remove_style_all(screen);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    app.canvas = lv_canvas_create(screen);
    if (!app.canvas) {
        esp_lv_adapter_unlock();
        heap_caps_free(app.pixels);
        return ESP_ERR_NO_MEM;
    }
    lv_canvas_set_buffer(app.canvas, app.pixels, config->width, config->height, LV_COLOR_FORMAT_RGB565);
    lv_obj_center(app.canvas);
    lv_obj_add_flag(app.canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(app.canvas, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(app.canvas, touchEvent, LV_EVENT_ALL, nullptr);
    drawFrame();
    esp_lv_adapter_unlock();
    ESP_RETURN_ON_ERROR(esp_lv_adapter_refresh_now(display), tag, "First Canvas refresh");
    ESP_LOGI(tag, "First Canvas frame submitted: %dx%d RGB565, %u PSRAM bytes",
             config->width, config->height, unsigned(bytes));

    // Peripheral errors must never abort before the first frame reaches LVGL.
    err = setupEncoder(config->encoder_a, config->encoder_b, &app.encoder);
    if (err != ESP_OK) ESP_LOGW(tag, "Encoder unavailable (%s); touch and display continue", esp_err_to_name(err));
    else ESP_LOGI(tag, "Encoder ready: A=%d B=%d, %d edges/click", config->encoder_a, config->encoder_b, config->edges_per_click);
    err = (config->encoder_push == config->encoder_a || config->encoder_push == config->encoder_b)
        ? ESP_ERR_INVALID_ARG : configureInput(config->encoder_push);
    app.buttonReady = err == ESP_OK;
    if (!app.buttonReady) ESP_LOGW(tag, "Button GPIO%d unavailable (%s); display continues", config->encoder_push, esp_err_to_name(err));
    else ESP_LOGI(tag, "Button ready: GPIO%d", config->encoder_push);

    ESP_RETURN_ON_ERROR(esp_lv_adapter_lock(-1), tag, "Animation lock");
    app.previousFrame = app.statsStarted = esp_timer_get_time();
    lv_timer_t *timer = lv_timer_create(update, framePeriodMs, nullptr);
    esp_lv_adapter_unlock();
    if (!timer) return ESP_ERR_NO_MEM;
    ESP_LOGI(tag, "Animation timer ready: target %dms (actual rate is logged every 5s)", framePeriodMs);
    const esp_err_t capture_error=tea_capture_start(app.pixels,app.config.width,app.config.height,&app.state);
    if(capture_error!=ESP_OK) ESP_LOGW(tag,"Screenshot export unavailable: %s",esp_err_to_name(capture_error));
    return ESP_OK;
}
