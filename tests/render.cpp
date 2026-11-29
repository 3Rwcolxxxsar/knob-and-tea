#include "tea_scene.hpp"
#include <cstdio>
#include <vector>
void save(const char *name,const tea::State &state) {
    std::vector<uint16_t> pixels(480*480),depth(480*480);
    tea::Renderer renderer(pixels.data(),depth.data(),480,480,state.camera);
    tea::draw(renderer,state);
    FILE *file=std::fopen(name,"wb");
    std::fprintf(file,"P6\n480 480\n255\n");
    for(uint16_t color:pixels) {
        const unsigned char p[]={static_cast<unsigned char>(((color>>11)&31)*255/31),static_cast<unsigned char>(((color>>5)&63)*255/63),static_cast<unsigned char>((color&31)*255/31)};
        std::fwrite(p,1,3,file);
    }
    std::fclose(file);
}
int main() {
    tea::State state; save("serve-initial.ppm",state);
    for(int i=0;i<35;++i) state.advance(.01f);
    save("lid-closing.ppm",state);
    for(int i=0;i<100;++i) state.advance(.01f);
    save("lid-closed.ppm",state);
    tea::State closing;
    for(unsigned frame=0;frame<40;++frame) {
        char name[64];std::snprintf(name,sizeof(name),"closing-%03u.ppm",frame);
        save(name,closing);closing.advance(.03f);
    }
    state.pot=.23334f;state.cup=.26f;state.lean=state.target=.9f;
    save("document-pouring.ppm",state);
    state.start(tea::Phase::Serve);state.lidProgress=1;state.camera.yaw=-.3265f;state.camera.pitch=.13f;
    save("document-spout.ppm",state);
    state.camera.yaw=-.65f;state.camera.pitch=1.02f;state.pot=0;state.lidProgress=0;
    save("silhouette-open.ppm",state);
    state.lidProgress=1;save("silhouette-closed.ppm",state);
    state.pot=0;state.lean=state.target=.6f;state.camera.yaw=-.65f;state.camera.pitch=.13f;
    save("occlusion-side.ppm",state);
    state.lean=state.target=.95f;state.camera.yaw=.65f;state.camera.pitch=1.02f;
    save("occlusion-top.ppm",state);

    state.start(tea::Phase::Brew);state.pot=.82f;state.camera.yaw=0;state.camera.pitch=.13f;
    save("brew-full-side.ppm",state);
    state.camera.pitch=.43f;
    save("brew-full-front.ppm",state);
    state.pot=.78f;state.camera.yaw=.155f;state.camera.pitch=.139f;state.lean=state.target=.15f;
    save("document-lid.ppm",state);

    state.start(tea::Phase::Serve);state.pot=.21f;state.cup=.26f;state.ground=.15f;
    save("serve-puddle-before.ppm",state);
    state.changePhase();save("brew-puddle-hidden.ppm",state);
    state.changePhase();save("serve-puddle-restored.ppm",state);

    state.start(tea::Phase::Brew); state.target=.85f;
    for(int i=0;i<110;++i) state.advance(.01f);
    save("brew-dripping.ppm",state);
    state.camera.drag(25,-95);
    for(int i=0;i<45;++i) state.advance(.01f);
    save("brew-top.ppm",state);
    state.target=0; for(int i=0;i<140;++i) state.advance(.01f);
    save("brew-tail.ppm",state);
    state.changePhase(); state.target=.95f; state.camera.targetPitch=.5f;
    for(int i=0;i<240;++i) state.advance(.01f);
    save("serve-splash.ppm",state);
    state.start(tea::Phase::Brew); state.target=.85f;
    for(int frame=0;frame<110;++frame) {
        if(frame==55) state.camera.drag(35,-90);
        if(frame==80) state.target=0;
        state.advance(.04f);
        char name[64]; std::snprintf(name,sizeof(name),"animation-%03d.ppm",frame);
        save(name,state);
    }
}
