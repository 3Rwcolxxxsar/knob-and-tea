#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace tea {
constexpr float pi = 3.14159265f;
inline float clamp(float v, float low = 0, float high = 1) { return std::max(low, std::min(high, v)); }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float ease(float a, float b, float dt, float speed) { return mix(a, b, 1 - expf(-dt * speed)); }
struct Point { float x, y; };
struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(Vec3 b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec3 operator-(Vec3 b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec3 operator*(float k) const { return {x*k,y*k,z*k}; }
};
inline Vec3 rotateZ(Vec3 p, float angle) {
    const float c = cosf(angle), s = sinf(angle);
    return {p.x*c-p.y*s,p.x*s+p.y*c,p.z};
}
enum class Phase { Brew, Serve };
inline const char *phaseName(Phase phase) {
    return phase==Phase::Brew ? "brew" : "serve";
}
enum class Vessel { Pot, Kettle, Cup, Strainer };
struct Section { float y, radius; };
inline std::array<Section,4> lidSections(float y,float radius) {
    return {{{y,radius},{y+1.8f,radius*.96f},{y+5,radius*.62f},{y+5.5f,radius*.24f}}};
}
inline Vec3 lidKnob(float y,Point arc,Point tube) {
    const float radius=6.8f+tube.x*1.4f;
    return {arc.x*radius,y+5+arc.y*radius,tube.y*1.4f};
}
inline constexpr Section potSections[] = {{0,28},{2,36},{5,43},{10,50},{17,57},{25,61},{34,62},{42,61},{49,58},{56,53},{62,46},{68,38},{72,36}};
inline constexpr Section kettleSections[] = {{0,31},{7,38},{78,34},{90,31}};
inline constexpr Section cupSections[] = {{0,12},{2,15},{6,19},{13,23},{20,23},{27,22},{34,20},{41,19},{46,20},{49,22}};
inline constexpr Section sieveSections[] = {{0,12},{5,17},{32,24}};
struct Shape {
    const Section *sections;
    unsigned count;
    float capacity;
    float height() const { return sections[count-1].y; }
    float radius(float y) const {
        for (unsigned i=1;i<count;++i) if (y<=sections[i].y)
            return mix(sections[i-1].radius,sections[i].radius,clamp((y-sections[i-1].y)/(sections[i].y-sections[i-1].y)));
        return sections[count-1].radius;
    }
};
inline Shape shape(Vessel vessel) {
    switch(vessel) {
        case Vessel::Pot: return {potSections,13,.82f};
        case Vessel::Kettle: return {kettleSections,4,1.12f};
        case Vessel::Cup: return {cupSections,10,.26f};
        case Vessel::Strainer: return {sieveSections,3,.055f};
    }
    return {potSections,13,.82f};
}
struct BodyPose {
    Vec3 origin;
    float tilt = 0, pivot = 0, sine = 0, cosine = 1;
    BodyPose(Vec3 position={},float angle=0,float center=0):origin(position),tilt(angle),pivot(center),sine(sinf(angle)),cosine(cosf(angle)) {}
    Vec3 at(Vec3 p) const {
        p.y-=pivot;
        return origin+Vec3{p.x*cosine-p.y*sine,p.x*sine+p.y*cosine+pivot,p.z};
    }
};
inline BodyPose pose(Phase phase, float lean, Vessel vessel) {
    if(vessel==Vessel::Kettle) return {{112,140+lean*50,0},lean*.95f,45};
    if(vessel==Vessel::Cup) return {{-106,0,0},0,0};
    if(vessel==Vessel::Strainer) return {{-70,40,0},0,0};
    return phase==Phase::Brew ? BodyPose{{-70,0,0},0,0} : BodyPose{{91,115+lean*70,0},lean*1.15f,35};
}
struct SpoutSection { float x,y,radius; };
inline constexpr SpoutSection potSpout[]={{-47,28,8},{-66,36,7.5f},{-81,52,7},{-97,73,6},{-109,86,5.5f}};
inline constexpr SpoutSection kettleSpout[]={{-30,22,7.5f},{-60,37,6.5f},{-79,58,6},{-96,82,5.5f},{-108,100,5}};
struct Spout {
    const SpoutSection *sections;
    unsigned count;
    Vec3 normal(unsigned row) const {
        const auto a=sections[row ? row-1 : 0],b=sections[std::min(row+1,count-1)];
        const float x=b.x-a.x,y=b.y-a.y,scale=1/sqrtf(x*x+y*y);
        return {y*scale,-x*scale,0};
    }
};
inline Spout spoutShape(Vessel id) { return id==Vessel::Kettle ? Spout{kettleSpout,5} : Spout{potSpout,5}; }
inline Vec3 nozzle(Vessel id,const BodyPose &transform) {
    const auto spout=spoutShape(id);const auto tip=spout.sections[spout.count-1];
    return transform.at({tip.x,tip.y,0});
}
inline Vec3 nozzle(Phase phase,float lean) {
    const Vessel id=phase==Phase::Brew ? Vessel::Kettle : Vessel::Pot;
    return nozzle(id,pose(phase,lean,id));
}
inline float outletFloor(Vessel id,const BodyPose &transform) {
    const auto spout=spoutShape(id);
    const Vec3 normal=spout.normal(spout.count-1);
    return nozzle(id,transform).y-spout.sections[spout.count-1].radius*fabsf(normal.x*transform.sine+normal.y*transform.cosine);
}
inline float outletFloor(Phase phase,float lean) {
    const Vessel id=phase==Phase::Brew ? Vessel::Kettle : Vessel::Pot;
    return outletFloor(id,pose(phase,lean,id));
}
inline BodyPose lidPose(Phase phase,float lean,float progress) {
    if(phase==Phase::Brew) return {{-162,112,-5},.6f,0};
    const auto pot=pose(phase,lean,Vessel::Pot);
    const float t=clamp(progress),closed=t*t*(3-2*t);
    return {pot.at({18*(1-closed),73+75*(1-closed),0}),pot.tilt-.55f*(1-closed),0};
}
// Integrate circular cross sections. A world-horizontal plane is solved for volume,
// including when a vessel is tilted; rendering and collision heights share this model.
inline float fillPlane(Shape body, const BodyPose &transform, float volume) {
    constexpr unsigned slices=18;
    float y[slices],radius[slices],weight[slices],total=0,lo=1e6f,hi=-1e6f;
    const float step=body.height()/slices, tiltSin=fabsf(transform.sine);
    for(unsigned i=0;i<slices;++i) {
        const float localY=(i+.5f)*step;
        y[i]=transform.at({0,localY,0}).y;
        radius[i]=body.radius(localY);
        weight[i]=radius[i]*radius[i]*step;
        total+=weight[i];
        lo=std::min(lo,y[i]-tiltSin*radius[i]-step);
        hi=std::max(hi,y[i]+tiltSin*radius[i]+step);
    }
    const float fraction=clamp(volume/body.capacity);
    if(fraction<=0) return lo-1;
    for(unsigned iteration=0;iteration<12;++iteration) {
        const float level=(lo+hi)*.5f;
        float below=0;
        for(unsigned i=0;i<slices;++i) {
            float part;
            if(tiltSin<.0001f) part=clamp((level-y[i])/step+.5f);
            else {
                const float cut=clamp((level-y[i])/(tiltSin*radius[i]),-1,1);
                part=.5f+(asinf(cut)+cut*sqrtf(std::max(0.f,1-cut*cut)))/pi;
            }
            below+=weight[i]*part;
        }
        if(below<total*fraction) lo=level; else hi=level;
    }
    return (lo+hi)*.5f;
}
struct Camera {
    float yaw=-.12f,pitch=.43f,targetYaw=-.12f,targetPitch=.43f;
    void drag(float dx,float dy) {
        targetYaw=clamp(targetYaw+dx*.0045f,-.65f,.65f);
        targetPitch=clamp(targetPitch-dy*.0045f,.13f,1.02f);
    }
    void advance(float dt) {
        yaw=ease(yaw,targetYaw,dt,16); pitch=ease(pitch,targetPitch,dt,16);
    }
    bool moving() const { return fabsf(yaw-targetYaw)+fabsf(pitch-targetPitch)>.0005f; }
};
} // namespace tea
