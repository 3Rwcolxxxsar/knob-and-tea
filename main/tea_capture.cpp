#include "tea_capture.hpp"
#include <cstdio>
#include <cstring>
#include "driver/uart.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_lv_adapter.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
struct Source { const uint16_t *pixels;int width,height;const tea::State *state; } source;
void capture() {
    const unsigned count=source.width*source.height;
    auto *copy=static_cast<uint16_t *>(heap_caps_malloc(count*sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!copy) {std::printf("\nTEA_SCREEN_ERROR memory\n");return;}
    // Let the waiting copy take the mutex before the next animation frame.
    // Export at the original low priority after releasing the drawing lock.
    const UBaseType_t priority=uxTaskPriorityGet(nullptr);
    vTaskPrioritySet(nullptr,ESP_LV_ADAPTER_DEFAULT_TASK_PRIORITY+1);
    if(esp_lv_adapter_lock(1000)!=ESP_OK) {
        vTaskPrioritySet(nullptr,priority);
        heap_caps_free(copy);std::printf("\nTEA_SCREEN_ERROR busy\n");return;
    }
    std::memcpy(copy,source.pixels,count*sizeof(uint16_t));
    const auto phase=source.state->phase;
    const long long uptime=esp_timer_get_time()/1000;
    const float yaw=source.state->camera.yaw,pitch=source.state->camera.pitch,lean=source.state->lean;
    const float pot=source.state->pot,cup=source.state->cup,sieve=source.state->sieve,ground=source.state->ground;
    const float otherGround=source.state->otherGround;
    const float kettle=source.state->kettle,lid=source.state->lidProgress;
    const float knob=source.state->target,lift=source.state->highPour.lift;
    const auto highStage=source.state->highPour.stage;
    const auto tip=source.state->spoutPosition();
    esp_lv_adapter_unlock();
    vTaskPrioritySet(nullptr,priority);
    std::printf("\nTEA_SCREEN_BEGIN %d %d\n",source.width,source.height);
    std::printf("TEA_SCREEN_STATE uptime_ms=%lld phase=%s yaw=%.5f pitch=%.5f lean=%.5f pot=%.5f cup=%.5f sieve=%.5f ground=%.5f other_ground=%.5f kettle=%.5f lid_progress=%.5f knob=%.5f highpour=%s lift=%.5f nozzle_x=%.5f nozzle_y=%.5f nozzle_z=%.5f\n",
                uptime,tea::phaseName(phase),yaw,pitch,lean,pot,cup,sieve,ground,otherGround,kettle,lid,knob,tea::highPourStageName(highStage),lift,tip.x,tip.y,tip.z);
    char line[257];unsigned used=0;
    for(unsigned offset=0;offset<count;) {
        const uint16_t color=copy[offset];unsigned run=1;
        while(offset+run<count && run<65535 && copy[offset+run]==color) ++run;
        std::snprintf(line+used,sizeof(line)-used,"%04X%04X",run,color);
        used+=8;offset+=run;
        if(used==256 || offset==count) {
            std::printf("TEA_SCREEN_DATA %s\n",line);used=0;
            vTaskDelay(1);
        }
    }
    std::printf("TEA_SCREEN_END %u\n",count);
    heap_caps_free(copy);
}
void task(void *) {
    char command[16]{};unsigned used=0;
    for(;;) {
        uint8_t byte=0;
        if(uart_read_bytes(UART_NUM_0,&byte,1,pdMS_TO_TICKS(100))<=0) continue;
        if(byte=='\n' || byte=='\r') {
            command[used]=0;
            if(!std::strcmp(command,"shot")) capture();
            used=0;
        } else if(used+1<sizeof(command)) command[used++]=static_cast<char>(byte);
        else used=0;
    }
}
}
esp_err_t tea_capture_start(const uint16_t *pixels,int width,int height,const tea::State *state) {
    source={pixels,width,height,state};
    if(!uart_is_driver_installed(UART_NUM_0)) {
        const auto error=uart_driver_install(UART_NUM_0,1024,0,0,nullptr,0);
        if(error!=ESP_OK) return error;
    }
    if(xTaskCreate(task,"tea_capture",5120,nullptr,2,nullptr)!=pdPASS) return ESP_ERR_NO_MEM;
    ESP_LOGI("tea_capture","Ready: send shot on UART0 for a lossless Canvas frame");
    return ESP_OK;
}
