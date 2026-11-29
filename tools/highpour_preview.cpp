#include "../main/tea_scene.hpp"
#include <cstdio>
#include <vector>

// Replays a declared knob trace for visual inspection; does not drive real input.
int main() {
    tea::State state;state.lidProgress=1;state.highPour.enabled=true;
    std::vector<uint16_t> pixels(480*480),depth(pixels.size());
    FILE *trace=std::fopen("knob-trace.csv","w");if(!trace) return 1;
    std::fprintf(trace,"frame,seconds,knob,lean,lift,offset_x,offset_y,pot,cup,stage\n");
    for(unsigned frame=0;frame<72;++frame) {
        const float seconds=frame/8.f;
        state.target=seconds<.75f ? 0 : seconds<1.75f ? .4f : seconds<2.75f ? tea::mix(.4f,1,seconds-1.75f) :
                     seconds<4.75f ? 1 : seconds<5.75f ? tea::mix(1,.4f,seconds-4.75f) :
                     seconds<6.75f ? .4f : seconds<7.5f ? .4f*(1-(seconds-6.75f)/.75f) : 0;
        for(unsigned step=0;step<13;++step) state.advance(.125f/13);
        tea::Renderer renderer(pixels.data(),depth.data(),480,480,state.camera);tea::draw(renderer,state);
        char name[40];std::snprintf(name,sizeof(name),"frame-%03u.ppm",frame);
        FILE *image=std::fopen(name,"wb");if(!image) return 1;
        std::fprintf(image,"P6\n480 480\n255\n");
        for(uint16_t color:pixels) {
            const uint8_t rgb[]={uint8_t(((color>>11)&31)*255/31),uint8_t(((color>>5)&63)*255/63),uint8_t((color&31)*255/31)};
            std::fwrite(rgb,1,3,image);
        }
        std::fclose(image);
        std::fprintf(trace,"%u,%.3f,%.3f,%.4f,%.4f,%.3f,%.3f,%.5f,%.5f,%s\n",frame,seconds,state.target,state.lean,
                     state.highPour.lift,state.highPour.offset.x,state.highPour.offset.y,state.pot,state.cup,
                     tea::highPourStageName(state.highPour.stage));
    }
    std::fclose(trace);
}
