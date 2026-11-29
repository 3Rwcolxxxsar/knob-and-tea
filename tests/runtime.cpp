#include "sdk_stubs.hpp"
#include "tea_ritual.h"
#include "tea_scene.hpp"
#include <algorithm>
#include <cstring>
#include <vector>

esp_err_t tea_capture_start(const uint16_t *,int,int,const tea::State *) { return ESP_OK; }

namespace {
constexpr int width=480,height=480;
std::vector<uint16_t> screen(width*height),drawBuffer(width*height);
bool touchDown=false;
lv_point_t touchPoint{220,270};
void flush(lv_display_t *display,const lv_area_t *area,uint8_t *data) {
    const auto *pixels=reinterpret_cast<const uint16_t *>(data);
    const int stride=lv_area_get_width(area);
    for(int y=area->y1;y<=area->y2;++y)
        std::copy_n(pixels+(y-area->y1)*stride,stride,screen.begin()+y*width+area->x1);
    ++sdk::flushes;
    lv_display_flush_ready(display);
}
void advance(lv_display_t *display,unsigned ticks=1) {
    for(unsigned i=0;i<ticks;++i) { sdk::now+=33000; lv_tick_inc(33); lv_timer_handler(); lv_refr_now(display); }
}
void click(lv_obj_t *canvas) {
    lv_obj_send_event(canvas,LV_EVENT_PRESSED,nullptr);
    lv_obj_send_event(canvas,LV_EVENT_RELEASED,nullptr);
    lv_obj_send_event(canvas,LV_EVENT_SHORT_CLICKED,nullptr);
}
void reset(lv_obj_t *canvas) {
    lv_obj_send_event(canvas,LV_EVENT_PRESSED,nullptr);
    lv_obj_send_event(canvas,LV_EVENT_LONG_PRESSED,nullptr);
    lv_obj_send_event(canvas,LV_EVENT_RELEASED,nullptr);
}
void saveImage(const char *filename) {
    FILE *file=std::fopen(filename,"wb"); assert(file);
    std::fprintf(file,"P6\n480 480\n255\n");
    for(uint16_t color:screen) {
        const uint8_t rgb[]={uint8_t(((color>>11)&31)*255/31),uint8_t(((color>>5)&63)*255/63),uint8_t((color&31)*255/31)};
        std::fwrite(rgb,1,3,file);
    }
    std::fclose(file);
}
}
int main(int argc,char **argv) {
    assert(argc>=2); const char *mode=argv[1];
    if(!std::strcmp(mode,"pcnt")) { assert(argc==3); sdk::failAt=std::atoi(argv[2]); }
    if(!std::strcmp(mode,"gpio_a")) sdk::failGpio=48;
    if(!std::strcmp(mode,"gpio_b")) sdk::failGpio=21;
    if(!std::strcmp(mode,"button")) sdk::failGpio=45;
    sdk::noPsram=!std::strcmp(mode,"no_psram");
    lv_init();
    lv_display_t *display=lv_display_create(width,height);
    lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display,drawBuffer.data(),nullptr,drawBuffer.size()*2,LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display,flush);
    const tea_ritual_config_t config{width,height,48,21,45,4,false};
    const int error=tea_ritual_start(display,&config);
    if(sdk::noPsram) { assert(error==ESP_ERR_NO_MEM && sdk::calls==0); return 0; }
    assert(error==ESP_OK && sdk::flushes>0);
    assert(std::count_if(screen.begin(),screen.end(),[](uint16_t p){return p!=0;})>1000);
    const auto initial=screen;
    if(sdk::failAt || sdk::failGpio==48 || sdk::failGpio==21) assert(sdk::units==0 && sdk::channels==0);
    if(!std::strcmp(mode,"healthy")) saveImage("tea-first-frame.ppm");
    lv_obj_t *canvas=lv_obj_get_child(lv_display_get_screen_active(display),0);
    assert(std::equal(screen.begin(),screen.end(),static_cast<const uint16_t *>(lv_canvas_get_buf(canvas))));
    click(canvas); advance(display,2); assert(screen!=initial);
    reset(canvas); advance(display,2);
    const auto emptyBrew=screen;
    if(!sdk::failAt && sdk::failGpio!=48 && sdk::failGpio!=21) {
        sdk::count=60; advance(display,70); assert(screen!=emptyBrew);
    }
    if(!std::strcmp(mode,"read_error")) {
        sdk::readError=true; advance(display); const int calls=sdk::readCalls;
        advance(display,3); assert(sdk::readCalls==calls);
    }
    if(!std::strcmp(mode,"healthy")) saveImage("tea-pouring.ppm");
    reset(canvas); advance(display,2); assert(screen==emptyBrew);
    // A drag changes the view, survives a long hold, and does not click or reset.
    lv_indev_t *pointer=lv_indev_create();
    lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER); lv_indev_set_display(pointer,display);
    lv_indev_set_read_cb(pointer,[](lv_indev_t *,lv_indev_data_t *data) {
        data->point=touchPoint; data->state=touchDown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });
    touchDown=true; advance(display,2);
    for(unsigned i=0;i<12;++i) { touchPoint.x+=6; touchPoint.y-=4; advance(display); }
    advance(display,30); assert(screen!=emptyBrew);
    touchDown=false; advance(display,3);
    reset(canvas); advance(display,2); assert(screen==emptyBrew);
    lv_indev_delete(pointer);
    if(sdk::failGpio!=45) {
        sdk::button=0; advance(display,3); sdk::button=1; advance(display,3);
        assert(screen!=emptyBrew);
        // Keep holding through the automatic closing motion before checking release.
        sdk::button=0; advance(display,60); const auto held=screen;
        sdk::button=1; advance(display,3); assert(screen==held);
    }
    std::printf("PASS: %s, PCNT step=%d; first frame, real Canvas, camera drag and input recovery\n",mode,sdk::failAt);
}
