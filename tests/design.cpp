#include "tea_scene.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
using namespace tea;
void settle(State &state) { for(unsigned i=0;i<200;++i) state.advance(.01f); }
struct Frame {
    std::vector<uint16_t> image=std::vector<uint16_t>(480*480),depth=std::vector<uint16_t>(480*480);
    Renderer renderer;
    explicit Frame(const State &s):renderer(image.data(),depth.data(),480,480,s.camera) {draw(renderer,s);}
    Point pixel(Vec3 p) const { const Point projected=renderer.project(p);return {projected.x*480/designSize,projected.y*480/designSize}; }
    template<class Predicate> unsigned near(Vec3 p,int radius,Predicate match) const {
        const Point at=pixel(p);unsigned count=0;
        for(int y=std::max(0,int(at.y)-radius);y<=std::min(479,int(at.y)+radius);++y)
            for(int x=std::max(0,int(at.x)-radius);x<=std::min(479,int(at.x)+radius);++x) count+=match(image[y*480+x]);
        return count;
    }
};
bool dimWire(uint16_t p) {
    const int r=(p>>11)*255/31,g=((p>>5)&63)*255/63,b=(p&31)*255/31;
    return g>25 && g<170 && abs(r-g)<45 && b*2>g;
}
bool green(uint16_t p) {
    const int r=(p>>11)*255/31,g=((p>>5)&63)*255/63,b=(p&31)*255/31;
    return g>40 && g-r>12 && g-b>40;
}
}
int main(int argc,char **argv) {
    using namespace tea;
    assert(argc==2);
    if(!std::strcmp(argv[1],"transparent_base")) {
        State s;settle(s);s.lean=s.target=.9f;s.pot=.23334f;s.cup=.26f;
        const Frame frame(s);const auto transform=pose(s.phase,s.lean,Vessel::Pot);
        unsigned visible=0;
        for(unsigned i=0;i<48;++i) {
            const float angle=i*2*pi/48;
            visible+=frame.near(transform.at({28*cosf(angle),0,28*sinf(angle)}),2,dimWire)>0;
        }
        std::printf("Transparent pot base rim visible samples: %u/48\n",visible);
        return visible>=40 ? 0 : 1;
    }
    if(!std::strcmp(argv[1],"spout_liquid")) {
        State s;settle(s);s.camera.yaw=-.3265f;s.camera.pitch=.13f;
        const Frame frame(s);const auto transform=pose(s.phase,0,Vessel::Pot);
        const unsigned wet=frame.near(transform.at({-80,50,0}),3,green);
        const float level=fillPlane(shape(Vessel::Pot),transform,s.pot);
        std::printf("Visible tea in connected spout: %u pixels; liquid plane=%.2f outlet=%.2f\n",wet,level,nozzle(s.phase,0).y);
        if(wet<3 || nozzle(s.phase,0).y<=level) return 1;
        for(float yaw:{.4f,.65f}) {
            s.pot=.5f;s.lean=s.target=.9f;s.camera.yaw=yaw;
            const Frame pouring(s);const unsigned mouth=pouring.near(nozzle(s.phase,s.lean),2,green);
            std::printf("Wet outlet cross-section at yaw %.2f: %u pixels\n",yaw,mouth);
            if(mouth<2) return 1;
        }
        s.pot=0;
        const Frame empty(s);const unsigned phantom=empty.near(nozzle(s.phase,s.lean),2,green);
        std::printf("Empty tilted spout contains colored liquid pixels: %u\n",phantom);
        return phantom==0 ? 0 : 1;
    }
    if(!std::strcmp(argv[1],"lid_tilt")) {
        for(float pitch:{.139f,.43f}) {
            State s;s.start(Phase::Brew);s.camera.yaw=.155f;s.camera.pitch=pitch;
            const Frame frame(s);const auto center=frame.pixel({-162,112,-5});
            double n=0,x=0,y=0,xy=0;
            for(int yy=int(center.y)-42;yy<=int(center.y)+42;++yy) for(int xx=int(center.x)-42;xx<=int(center.x)+42;++xx) {
                if(xx<0 || xx>=480 || yy<0 || yy>=480 || !frame.image[yy*480+xx]) continue;
                ++n;x+=xx;y+=yy;xy+=xx*yy;
            }
            const double covariance=xy/n-x*y/(n*n);
            std::printf("Floating lid image slope covariance: %.2f at pitch %.3f\n",covariance,pitch);
            if(n<30 || covariance>=-10) return 1;
        }
        return 0;
    }
    if(!std::strcmp(argv[1],"lid_close")) {
        State s;const float water=s.totalWater();const Frame initial(s);
        const bool startsMoving=s.active();
        for(unsigned i=0;i<35;++i) s.advance(.01f);
        const Frame middle(s);settle(s);const Frame closed(s);
        std::printf("Automatic closing: active=%d, first/middle differ=%d, middle/closed differ=%d\n",startsMoving,initial.image!=middle.image,middle.image!=closed.image);
        if(!startsMoving || initial.image==middle.image || middle.image==closed.image || s.active()) return 1;
        assert(fabsf(s.totalWater()-water)<.00001f && s.target==0 && s.lean==0);
        s.changePhase();settle(s);s.changePhase();
        const Frame returned(s);settle(s);const Frame returnedClosed(s);
        return returned.image!=returnedClosed.image && !s.active() ? 0 : 1;
    }
    if(!std::strcmp(argv[1],"glass_wall")) {
        State s;settle(s);s.pot=0;s.camera.yaw=0;s.camera.pitch=.13f;
        const Frame frame(s);const auto at=frame.pixel(pose(s.phase,0,Vessel::Pot).at({62,34,0}));
        unsigned groups=0;bool previous=false;
        for(int x=int(at.x)-9;x<=int(at.x)+3;++x) {
            const bool wire=frame.image[int(at.y)*480+x]!=black;
            groups+=wire && !previous;previous=wire;
        }
        std::printf("Glass wall outer/inner contour groups: %u\n",groups);
        return groups>=2 ? 0 : 1;
    }
    if(!std::strcmp(argv[1],"knob_arch")) {
        State s;settle(s);s.camera.yaw=0;s.camera.pitch=.13f;
        const Frame frame(s);const auto transform=pose(s.phase,0,Vessel::Pot);
        const unsigned apex=frame.near(transform.at({0,87,0}),2,[](uint16_t color){return color!=0;});
        std::printf("Semicircular knob apex pixels: %u\n",apex);
        return apex>0 ? 0 : 1;
    }
    if(!std::strcmp(argv[1],"handle_profile")) {
        State s;settle(s);s.pot=0;s.camera.yaw=0;s.camera.pitch=.13f;
        const Frame frame(s);const auto transform=pose(s.phase,0,Vessel::Pot);
        const Point limit=frame.pixel(transform.at({88,40,0}));unsigned excess=0;
        for(int y=0;y<480;++y) for(int x=int(limit.x)+3;x<480;++x) excess+=frame.image[y*480+x]!=black;
        std::printf("Handle pixels beyond compact arc envelope: %u\n",excess);
        return excess==0 ? 0 : 1;
    }
    return 2;
}
