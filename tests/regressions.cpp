#include "tea_scene.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc,char **argv) {
    using namespace tea;
    assert(argc==2);
    if(!std::strcmp(argv[1],"sieve")) {
        const float rim=pose(Phase::Brew,0,Vessel::Strainer).origin.y+shape(Vessel::Strainer).height();
        const float mouth=pose(Phase::Brew,0,Vessel::Pot).origin.y+shape(Vessel::Pot).height();
        std::printf("Sieve rim=%.1f, pot mouth=%.1f\n",rim,mouth);
        return fabsf(rim-mouth)<.001f ? 0 : 1;
    }
    if(!std::strcmp(argv[1],"spill")) {
        State s;s.pot=.21f;s.cup=.26f;s.ground=.12f;s.runoff=.02f;
        s.spawn({-106,20,0},{0,-20,0},.01f,Destination::Ground,WaterKind::Runoff);
        s.changePhase();
        std::printf("After switch: ground=%.3f runoff=%.3f particles=%u pot=%.3f cup=%.3f\n",s.ground,s.runoff,s.particleCount(),s.pot,s.cup);
        if(s.ground!=0 || s.runoff!=0 || s.particleCount()!=0 || fabsf(s.pot-.21f)>.000001f || fabsf(s.cup-.26f)>.000001f) return 1;
        s.addGround(.04f,{-70,0,0});
        s.changePhase();
        std::printf("After return: ground=%.3f, expected previous cup spill=0.150\n",s.ground);
        if(fabsf(s.ground-.15f)>.000001f) return 1;
        s.changePhase();
        return fabsf(s.ground-.04f)<.000001f ? 0 : 1;
    }
    if(!std::strcmp(argv[1],"sieve_visible")) {
        std::vector<uint16_t> image(480*480),depth(480*480);
        for(float pitch:{.13f,.43f}) {
            State s;s.start(Phase::Brew);s.pot=.82f;s.camera.pitch=pitch;s.camera.yaw=0;
            Renderer renderer(image.data(),depth.data(),480,480,s.camera);draw(renderer,s);
            const Point sample=renderer.project(pose(Phase::Brew,0,Vessel::Strainer).at({0,14,14}));
            const int x=int(sample.x*480/460),y=int(sample.y*480/460);
            unsigned dark=0;
            for(int yy=y-4;yy<=y+4;++yy) for(int xx=x-5;xx<=x+5;++xx)
                dark+=image[yy*480+xx]==black || image[yy*480+xx]==dim;
            std::printf("Sieve visible through full pot: pitch=%.2f, basket pixels=%u\n",pitch,dark);
            if(dark<10) return 1;
        }
        return 0;
    }
    if(!std::strcmp(argv[1],"overflow")) {
        State s;s.pot=s.kettle=0;s.cup=.26f;s.runoff=2.5f;
        const float total=s.totalWater();bool sectors[8]{};unsigned emitted=0;
        for(unsigned i=0;i<650;++i) {
            s.advance(.01f);
            for(const auto &p:s.particles) if(p.active && p.kind==WaterKind::Runoff && p.age<.001f) {
                const Vec3 radial=p.position-pose(Phase::Serve,0,Vessel::Cup).origin;
                float angle=atan2f(radial.z,radial.x);if(angle<0) angle+=2*pi;
                sectors[std::min(7u,unsigned(angle/(2*pi)*8))]=true;++emitted;
                assert(radial.x*p.velocity.x+radial.z*p.velocity.z>0 && p.velocity.y<=0);
            }
            assert(fabsf(s.totalWater()-total)<.0002f);
        }
        const auto covered=std::count(sectors,sectors+8,true);
        std::printf("Overflow rim sectors=%ld/8, parcels=%u\n",static_cast<long>(covered),emitted);
        return covered==8 ? 0 : 1;
    }
    if(!std::strcmp(argv[1],"occlusion")) {
        std::vector<uint16_t> image(480*480),depth(480*480);
        Raster raster(image.data(),depth.data(),480,480);raster.clear();
        raster.triangle({{100,100},20},{{300,100},20},{{100,300},20},black,true);
        raster.line({{130,150},5},{{210,150},5},contour,1.2f);
        assert(std::count_if(image.begin(),image.end(),[](uint16_t p){return p!=0;})==0);
        raster.line({{130,150},25},{{210,150},25},contour,1.2f);
        assert(std::count_if(image.begin(),image.end(),[](uint16_t p){return p!=0;})>30);
        raster.clear();
        raster.triangle({{100,100},20},{{300,100},20},{{100,300},20},black,true,1);
        raster.line({{130,150},5},{{210,150},5},contour,1.2f,true,1);
        assert(std::count_if(image.begin(),image.end(),[](uint16_t p){return p!=0;})>30);
        raster.triangle({{100,100},30},{{300,100},30},{{100,300},30},black,true,2);
        raster.line({{130,150},5},{{210,150},5},contour,1.2f,true,1);
        assert(std::count_if(image.begin(),image.end(),[](uint16_t p){return p!=0;})==0);
        std::puts("PASS: front/rear visibility and transparent self reveal preserve other occluders");return 0;
    }
    if(!std::strcmp(argv[1],"silhouette")) {
        std::vector<uint16_t> image(480*480),depth(480*480);
        for(float yaw:{-.65f,0.f,.65f}) for(float pitch:{.13f,.7f,1.02f}) for(float lean:{0.f,.6f,.95f}) {
            State s;s.lidProgress=1;s.pot=0;s.lean=s.target=lean;s.camera.yaw=yaw;s.camera.pitch=pitch;
            Renderer renderer(image.data(),depth.data(),480,480,s.camera);draw(renderer,s);
            Point extremes[4]={{10000,0},{-10000,0},{0,10000},{0,-10000}};
            const Shape body=shape(Vessel::Pot);const auto transform=pose(s.phase,s.lean,Vessel::Pot);
            const auto add=[&](Vec3 world) {
                const Point p=renderer.project(world);
                if(p.x<extremes[0].x) extremes[0]=p;
                if(p.x>extremes[1].x) extremes[1]=p;
                if(p.y<extremes[2].y) extremes[2]=p;
                if(p.y>extremes[3].y) extremes[3]=p;
            };
            for(unsigned row=0;row<body.count;++row) for(unsigned i=0;i<72;++i) {
                const float a=i*2*pi/72;const auto section=body.sections[row];
                add(transform.at({section.radius*cosf(a),section.y,section.radius*sinf(a)}));
            }
            // The thicker closed lid can legitimately cover the body's upper rim.
            // Check the visible assembly, retaining all four extreme directions.
            const auto cover=lidPose(s.phase,s.lean,s.lidProgress);
            for(const auto section:lidSections(0,37)) for(unsigned i=0;i<72;++i) {
                const float a=i*2*pi/72;
                add(cover.at({section.radius*cosf(a),section.y,section.radius*sinf(a)}));
            }
            for(unsigned row=0;row<=24;++row) for(unsigned side=0;side<24;++side) {
                const float a=row*pi/24,b=side*2*pi/24;
                add(cover.at(lidKnob(0,{cosf(a),sinf(a)},{cosf(b),sinf(b)})));
            }
            for(unsigned edge=0;edge<4;++edge) {
                const int x=int(extremes[edge].x*480/460),y=int(extremes[edge].y*480/460);
                bool found=false;
                for(int yy=std::max(0,y-3);yy<=std::min(479,y+3);++yy)
                    for(int xx=std::max(0,x-3);xx<=std::min(479,x+3);++xx) found|=image[yy*480+xx]!=0;
                if(!found) {std::printf("Missing outer contour: yaw=%.2f pitch=%.2f lean=%.2f edge=%u pixel=%d,%d\n",yaw,pitch,lean,edge,x,y);return 1;}
            }
        }
        std::puts("PASS: continuous body/lid assembly contour through the supported camera range");return 0;
    }
    return 2;
}
