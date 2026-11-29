#include <stddef.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_app_desc.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7801.h"
#include "esp_lcd_touch_cst9220.h"
#include "esp_log.h"
#include "esp_lv_adapter.h"
#include "esp_psram.h"
#include "sdkconfig.h"

#include "st7801_init_cmds.h"
#include "tea_ritual.h"

enum { LCD_WIDTH = 480, LCD_HEIGHT = 480 };
static const char *TAG = "tea_boot";

static esp_err_t start_touch(lv_display_t *display)
{
    esp_err_t ret = ESP_OK;
    i2c_master_bus_handle_t bus = NULL;
    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_touch_handle_t touch = NULL;
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_39,
        .scl_io_num = GPIO_NUM_40,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .flags.enable_internal_pullup = true,
    };
    esp_lcd_panel_io_i2c_config_t io_config = ESP_LCD_TOUCH_IO_I2C_CST9220_CONFIG();
    io_config.scl_speed_hz = 400000;
    const esp_lcd_touch_config_t touch_config = {
        .x_max = LCD_WIDTH,
        .y_max = LCD_HEIGHT,
        .rst_gpio_num = GPIO_NUM_41,
        .int_gpio_num = GPIO_NUM_42,
        .levels = {.reset = 0, .interrupt = 0},
        .flags = {.swap_xy = 0, .mirror_x = 0, .mirror_y = 0},
    };
    ESP_GOTO_ON_ERROR(i2c_new_master_bus(&bus_config, &bus), fail, TAG, "Touch I2C bus");
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_io_i2c(bus, &io_config, &io), fail, TAG, "Touch I2C IO");
    ESP_GOTO_ON_ERROR(esp_lcd_touch_new_i2c_cst9220(io, &touch_config, &touch), fail, TAG, "CST9220");
    esp_lv_adapter_touch_config_t config = ESP_LV_ADAPTER_TOUCH_DEFAULT_CONFIG(display, touch);
    if (!esp_lv_adapter_register_touch(&config)) {
        ret = ESP_ERR_NO_MEM;
        goto fail;
    }
    ESP_LOGI(TAG, "CST9220 ready: SDA=39 SCL=40 RST=41 INT=42, 400kHz");
    return ESP_OK;
fail:
    if (touch) esp_lcd_touch_del(touch);
    if (io) esp_lcd_panel_io_del(io);
    if (bus) i2c_del_master_bus(bus);
    return ret;
}

void app_main(void)
{
    const esp_app_desc_t *description = esp_app_get_description();
    ESP_LOGI(TAG, "Tea Ritual LVGL Canvas %s, IDF %s", description->version, description->idf_ver);
    ESP_LOGI(TAG, "Build config: Flash QIO 80MHz 16MB, PSRAM OCT 80MHz + XIP; boot=0x0 app=0x10000");
    uint32_t flash_size = 0;
    const esp_err_t flash_err = esp_flash_get_physical_size(NULL, &flash_size);
    if (flash_err == ESP_OK) ESP_LOGI(TAG, "Detected physical Flash: %lu bytes", (unsigned long)flash_size);
    else ESP_LOGW(TAG, "Cannot read physical Flash size: %s", esp_err_to_name(flash_err));
    if (!esp_psram_is_initialized()) {
        ESP_LOGE(TAG, "PSRAM unavailable; this 480x480 LVGL configuration requires PSRAM");
        return;
    }
    ESP_LOGI(TAG, "PSRAM detected=%u free=%u largest=%u; internal DMA free=%u",
             (unsigned)esp_psram_get_size(),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    const spi_bus_config_t bus = {
        .sclk_io_num = GPIO_NUM_12,
        .data0_io_num = GPIO_NUM_13,
        .data1_io_num = GPIO_NUM_14,
        .data2_io_num = GPIO_NUM_15,
        .data3_io_num = GPIO_NUM_16,
        .data4_io_num = -1,
        .data5_io_num = -1,
        .data6_io_num = -1,
        .data7_io_num = -1,
        .max_transfer_sz = LCD_WIDTH * LCD_HEIGHT * sizeof(uint16_t),
        .flags = SPICOMMON_BUSFLAG_QUAD,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

    const esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = GPIO_NUM_9,
        .dc_gpio_num = -1,
        .spi_mode = 0,
        .pclk_hz = 60 * 1000 * 1000,
        .trans_queue_depth = 1,
        .lcd_cmd_bits = 32,
        .lcd_param_bits = 8,
        .flags.quad_mode = true,
    };
    esp_lcd_panel_io_handle_t io = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_config, &io));

    st7801_vendor_config_t vendor = {
        .init_cmds = lcd_init_cmds,
        .init_cmds_size = lcd_init_cmds_size,
        .flags.use_qspi_interface = 1,
    };
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = GPIO_NUM_10,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor,
    };
    esp_lcd_panel_handle_t panel = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7801(io, &panel_config, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel, 0, 0));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_st7801_set_brightness(panel, 80));
    ESP_LOGI(TAG, "ST7801N ready: 480x480 QSPI 60MHz, CS=9 SCLK=12 D0..3=13..16 RST=10 TE=11");

    esp_lv_adapter_config_t adapter_config = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    adapter_config.task_stack_size = 12 * 1024;
    adapter_config.task_core_id = 1;
    ESP_ERROR_CHECK(esp_lv_adapter_init(&adapter_config));
    const esp_lv_adapter_display_config_t display_config =
        ESP_LV_ADAPTER_DISPLAY_SPI_WITH_PSRAM_TE_HIGH_PERFORMANCE_CONFIG(
            panel, io, LCD_WIDTH, LCD_HEIGHT, ESP_LV_ADAPTER_ROTATE_0, GPIO_NUM_11,
            60000000, 4, 16);
    lv_display_t *display = esp_lv_adapter_register_display(&display_config);
    if (!display) {
        ESP_LOGE(TAG, "LVGL display registration failed; free PSRAM=%u DMA=%u",
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
        return;
    }
    ESP_ERROR_CHECK(esp_lv_adapter_start());
    ESP_LOGI(TAG, "LVGL on core 1; async full-frame TE with staging and DMA bounce buffers");

    const tea_ritual_config_t tea = {
        .width = LCD_WIDTH,
        .height = LCD_HEIGHT,
        .encoder_a = GPIO_NUM_48,
        .encoder_b = GPIO_NUM_21,
#ifdef CONFIG_TEA_ENCODER_PUSH_GPIO46
        .encoder_push = GPIO_NUM_46,
#else
        .encoder_push = GPIO_NUM_45,
#endif
        .edges_per_click = 4,
        .reverse = false,
    };
    const esp_err_t animation_err = tea_ritual_start(display, &tea);
    if (animation_err != ESP_OK) {
        ESP_LOGE(TAG, "Tea Canvas start failed: %s", esp_err_to_name(animation_err));
        return;
    }
#ifndef TEA_BENCHMARK
    const esp_err_t touch_err = start_touch(display);
    if (touch_err != ESP_OK) ESP_LOGW(TAG, "Touch unavailable (%s); encoder and display continue", esp_err_to_name(touch_err));
#endif
    ESP_LOGI(TAG, "Startup complete; rotate to tilt, short press to switch, hold 0.8s to reset");
}
