#pragma once
#include "tea_shapes.hpp"

namespace tea {
enum class HighPourStage { Idle, Tilt, Stabilize, Rise, Hover, Lower, Straighten, Tail };
inline const char *highPourStageName(HighPourStage stage) {
    constexpr const char *names[]={"idle","tilt","stabilize","rise","hover","lower","straighten","tail"};
    return names[unsigned(stage)];
}
struct HighPourParameters {
    float liftPx=80,retreatPx=30;
    float approachPx=40,dipPx=28;
    float lowLean=.65f,maxLean=.95f,raiseStart=.5f;
    float tiltSeconds=.4f,moveSeconds=.6f,stabilizeSeconds=.25f;
    float hoverPx=.7f,hoverHz=.8f;
    float jetSpeed=320,flowRate=.045f,gravity=1200,splashStrength=1.25f;
};
struct HighPour {
    HighPourParameters parameters;
    HighPourStage stage=HighPourStage::Idle;
    bool enabled=false,stable=false;
    float stableFor=0,lean=0,lift=0,leanVelocity=0,liftVelocity=0;
    float elapsed=0,heldFor=0,previousInput=0;
    Vec3 offset;
    static float smooth(float t) {t=clamp(t);return t*t*(3-2*t);}
    // Analytic critically damped response retains velocity when the knob reverses.
    static void follow(float &value,float &velocity,float target,float dt,float seconds) {
        const float omega=4/seconds,difference=value-target,k=velocity+omega*difference,decay=expf(-omega*dt);
        value=target+(difference+k*dt)*decay;
        velocity=(velocity-omega*k*dt)*decay;
        value=clamp(value);
        if(fabsf(value-target)<.0001f && fabsf(velocity)<.001f) {value=target;velocity=0;}
    }
    bool moving() const {return fabsf(leanVelocity)>.001f || fabsf(liftVelocity)>.001f;}
    void reset() {const auto settings=parameters;*this=HighPour{};parameters=settings;}
    void advance(float dt,float input,bool flowing,bool inFlight) {
        if(!enabled) return;
        elapsed+=dt;
        if(fabsf(input-previousInput)>.00001f) heldFor=0;
        else heldFor+=dt;
        previousInput=input;
        if(input<=parameters.raiseStart) {stable=false;stableFor=0;}
        else if(!stable && lean>=parameters.lowLean*.9f) {
            stableFor+=dt;
            stable=stableFor>=parameters.stabilizeSeconds && (flowing || stableFor>=parameters.stabilizeSeconds+.35f);
        }
        const float goalLift=stable ? smooth((input-parameters.raiseStart)/(1-parameters.raiseStart)) : 0;
        follow(lift,liftVelocity,goalLift,dt,parameters.moveSeconds);
        const float goalLean=parameters.lowLean*smooth(input/parameters.raiseStart)+(parameters.maxLean-parameters.lowLean)*lift;
        follow(lean,leanVelocity,goalLean,dt,parameters.tiltSeconds);
        if(input==0 && !moving()) stage=inFlight ? HighPourStage::Tail : HighPourStage::Idle;
        else if(liftVelocity>.001f) stage=HighPourStage::Rise;
        else if(liftVelocity<-.001f) stage=HighPourStage::Lower;
        else if(leanVelocity<-.001f) stage=HighPourStage::Straighten;
        else if(input>parameters.raiseStart && !stable) stage=HighPourStage::Stabilize;
        else if(lift>.01f) stage=HighPourStage::Hover;
        else stage=HighPourStage::Tilt;
        // Nominal pixel distances use the incumbent 480px view and default pitch.
        const float unit=460.f/480;
        const float nearCup=smooth(lean/parameters.lowLean)*(1-lift);
        offset.x=(parameters.retreatPx*lift-parameters.approachPx*nearCup)*unit;
        offset.y=(parameters.liftPx*lift-parameters.dipPx*nearCup)*unit/.90896575f;
        if(stage==HighPourStage::Hover && heldFor>.35f) {
            const float bob=parameters.hoverPx*unit*smooth((heldFor-.35f)/.5f)*sinf(elapsed*2*pi*parameters.hoverHz);
            offset.y+=bob;
        }
    }
};
} // namespace tea
