#pragma once
#include "tea_highpour.hpp"
#include <array>
#include <cstdint>

namespace tea {
enum class Destination { Sieve, Pot, Cup, Ground };
enum class WaterKind { Jet, Drip, Splash, Runoff };
enum class CupContact { None, Approaching, Inside };
struct Particle {
    Vec3 position,velocity;
    float volume=0,age=0,force=0;
    Destination destination=Destination::Ground;
    WaterKind kind=WaterKind::Splash;
    bool active=false;
    float gravity=1200,splashStrength=1;
    float jetWidth=0,emissionSpeed=0;
    CupContact cupContact=CupContact::None;
};
struct Ripple {
    float energy=0,phase=0;
    void advance(float dt) { energy*=expf(-dt*2.8f); phase+=dt*7; }
    void hit(float amount) { energy=std::min(2.4f,energy+amount); }
};
struct State {
    Phase phase=Phase::Serve;
    Camera camera;
    HighPour highPour;
    float lidProgress=0;
    float target=0,lean=0,leanVelocity=0,slosh=0,sloshVelocity=0;
    float kettle=.96f,pot=.78f,cup=0,sieve=0,runoff=0,ground=0;
    float otherGround=0;
    float flow=0,time=0,dripClock=0,runoffClock=0,splashCooldown=0;
    bool jetOpen=false;
    Vec3 puddleCenter{-106,-1,0};
    Vec3 otherPuddleCenter{-70,-1,0};
    Ripple potRipple,cupRipple;
    std::array<Particle,112> particles{};
    uint32_t randomState=0x9217801u;
    unsigned dripSequence=0;

    float random() {
        randomState^=randomState<<13; randomState^=randomState>>17; randomState^=randomState<<5;
        return (randomState&65535)/65535.f;
    }
    unsigned particleCount() const {
        unsigned count=0; for(const auto &p:particles) count+=p.active; return count;
    }
    float totalWater() const {
        float result=kettle+pot+cup+sieve+runoff+ground+otherGround;
        for(const auto &p:particles) if(p.active) result+=p.volume;
        return result;
    }
    void start(Phase next) {
        const auto parameters=highPour.parameters;
        *this=State{};highPour.parameters=parameters;phase=next;pot=next==Phase::Brew ? 0 : .78f;
        lidProgress=next==Phase::Brew ? 1 : 0;
    }
    bool highPourEngaged() const {return phase==Phase::Serve && highPour.enabled;}
    BodyPose bodyPose(Vessel vessel) const {
        auto result=pose(phase,lean,vessel);
        if(highPourEngaged() && vessel==Vessel::Pot) result.origin=Vec3{91,115,0}+highPour.offset;
        return result;
    }
    Vec3 spoutPosition() const {
        const auto vessel=phase==Phase::Brew ? Vessel::Kettle : Vessel::Pot;
        return nozzle(vessel,bodyPose(vessel));
    }
    BodyPose coverPose() const {
        if(!highPourEngaged()) return lidPose(phase,lean,lidProgress);
        const auto potPose=bodyPose(Vessel::Pot);
        return {potPose.at({0,73,0}),potPose.tilt,0};
    }
    void addGround(float amount,Vec3 where) {
        if(amount<=0) return;
        puddleCenter=(puddleCenter*ground+Vec3{where.x,-1,where.z}*amount)*(1/(ground+amount));
        ground+=amount;
    }
    void deposit(Destination destination,float amount,Vec3 where) {
        if(destination==Destination::Ground) { addGround(amount,where); return; }
        float &storage=destination==Destination::Sieve ? sieve : destination==Destination::Pot ? pot : cup;
        const float capacity=destination==Destination::Sieve ? .055f : destination==Destination::Pot ? .82f : .26f;
        const float accepted=std::min(amount,std::max(0.f,capacity-storage));
        storage+=accepted;
        if(amount>accepted) {
            if(destination==Destination::Sieve) deposit(Destination::Pot,amount-accepted,where);
            else if(destination==Destination::Cup) runoff+=amount-accepted;
            else addGround(amount-accepted,where);
        }
    }
    void changePhase() {
        const Phase next=phase==Phase::Brew ? Phase::Serve : Phase::Brew;
        // Settle water already in transit when changing the scene, without refilling.
        for(auto &p:particles) if(p.active) { p.active=false; deposit(p.destination,p.volume,p.position); }
        deposit(Destination::Pot,sieve,pose(Phase::Brew,0,Vessel::Pot).origin); sieve=0;
        // Each layout owns its spill. Hide it while away and restore it on return.
        addGround(runoff,pose(Phase::Serve,0,Vessel::Cup).origin);runoff=0;
        std::swap(ground,otherGround);
        std::swap(puddleCenter,otherPuddleCenter);
        phase=next;
        lidProgress=phase==Phase::Serve ? 0 : 1;
        highPour.reset();
        target=lean=leanVelocity=slosh=sloshVelocity=flow=0;
        jetOpen=false;
        dripClock=runoffClock=0;
    }
    void turn(int ticks) {
        if(phase==Phase::Serve) {
            highPour.enabled=true;lidProgress=1;
            target=clamp(target+ticks*.05f);
            return;
        }
        target=clamp(target+ticks*.05f);
    }
    bool spawn(Vec3 position,Vec3 velocity,float volume,Destination destination,WaterKind kind,float force=0,
               float gravity=1200,float splashStrength=1,CupContact contact=CupContact::None) {
        for(auto &p:particles) if(!p.active) {
            p={position,velocity,volume,0,force,destination,kind,true};
            p.gravity=gravity;p.splashStrength=splashStrength;p.cupContact=contact;
            if(kind==WaterKind::Jet && highPourEngaged()) {
                p.jetWidth=1.2f+2.2f*sqrtf(clamp(highPour.parameters.flowRate*clamp(force)/.06f));
                p.emissionSpeed=sqrtf(velocity.x*velocity.x+velocity.y*velocity.y+velocity.z*velocity.z);
            }
            return true;
        }
        return false; // Leave water in its source if the bounded pool is full.
    }
    float targetHeight(Destination destination) const {
        if(destination==Destination::Sieve) return pose(Phase::Brew,0,Vessel::Strainer).origin.y+shape(Vessel::Strainer).height();
        if(destination==Destination::Ground) return 0;
        const Vessel vessel=destination==Destination::Cup ? Vessel::Cup : Vessel::Pot;
        const auto transform=bodyPose(vessel);
        return std::max(transform.origin.y+1,fillPlane(shape(vessel),transform,destination==Destination::Cup ? cup : pot));
    }
    void impact(Particle &particle) {
        const auto p=particle; particle.active=false;
        float splashed=0;
        const float impactScale=p.cupContact==CupContact::Inside ?
            p.splashStrength*clamp(sqrtf(p.velocity.x*p.velocity.x+p.velocity.y*p.velocity.y+p.velocity.z*p.velocity.z)/350,.5f,2.5f) : 1;
        if(p.destination==Destination::Cup && p.kind==WaterKind::Jet && splashCooldown<=0 && p.force>.18f) {
            splashCooldown=.09f;
            const float each=std::min(p.volume*.018f*impactScale,.00015f);
            for(unsigned i=0;i<3;++i) {
                const float angle=random()*2*pi;
                const float speed=(55+random()*55+p.force*30)*sqrtf(impactScale);
                const Vec3 velocity{cosf(angle)*speed,(105+random()*85)*sqrtf(impactScale),sinf(angle)*speed};
                const auto destination=i==0 ? Destination::Cup : Destination::Ground;
                if(spawn(p.position+Vec3{0,1,0},velocity,each,destination,WaterKind::Splash,0,p.gravity)) splashed+=each;
            }
        }
        deposit(p.destination,p.volume-splashed,p.position);
        if(p.destination==Destination::Pot) potRipple.hit(p.volume*95);
        if(p.destination==Destination::Cup) cupRipple.hit(p.volume*110*impactScale);
    }
    void step(float dt,float sourceLevel,float sourceOriginY) {
        time=fmodf(time+dt,180);
        splashCooldown=std::max(0.f,splashCooldown-dt);
        const float oldVelocity=leanVelocity,oldLean=lean;
        if(highPourEngaged()) {
            highPour.advance(dt,target,flow>.01f,particleCount()!=0);
            lean=highPour.lean;
        } else lean=ease(lean,target,dt,12);
        leanVelocity=(lean-oldLean)/dt;
        sloshVelocity+=(-30*slosh-7*sloshVelocity-(leanVelocity-oldVelocity)/dt*.16f)*dt;
        slosh=clamp(slosh+sloshVelocity*dt,-3.5f,3.5f);
        potRipple.advance(dt); cupRipple.advance(dt);
        const float potHeight=phase==Phase::Brew ? targetHeight(Destination::Pot) : 0;
        const float cupHeight=phase!=Phase::Brew ? targetHeight(Destination::Cup) : 0;
        const auto cupPose=pose(Phase::Serve,0,Vessel::Cup);
        const float cupRim=cupPose.origin.y+shape(Vessel::Cup).height();
        for(auto &p:particles) if(p.active) {
            const Vec3 previous=p.position;
            const float previousY=p.position.y;
            p.age+=dt;
            p.position=p.position+p.velocity*dt+Vec3{0,-.5f*p.gravity*dt*dt,0};
            p.velocity.y-=p.gravity*dt;
            if(p.cupContact==CupContact::Approaching && previousY>=cupRim && p.position.y<=cupRim && p.velocity.y<0) {
                const auto at=previous+(p.position-previous)*((previousY-cupRim)/(previousY-p.position.y));
                const auto radial=at-cupPose.origin;
                const float opening=shape(Vessel::Cup).radius(shape(Vessel::Cup).height())-1;
                if(radial.x*radial.x+radial.z*radial.z>opening*opening) p.destination=Destination::Ground;
                else p.cupContact=CupContact::Inside;
            }
            if(p.cupContact==CupContact::Inside && p.position.y<cupRim) {
                const auto radial=p.position-cupPose.origin;
                const float radius=shape(Vessel::Cup).radius(std::max(0.f,radial.y))-1;
                const float distance=sqrtf(radial.x*radial.x+radial.z*radial.z);
                if(distance>radius) {
                    p.position.x=cupPose.origin.x+radial.x*radius/distance;
                    p.position.z=cupPose.origin.z+radial.z*radius/distance;
                    p.velocity.x=p.velocity.z=0;
                }
            }
            if(p.destination==Destination::Cup && p.kind==WaterKind::Splash && p.velocity.y<0 && p.position.y<=cupHeight) {
                const auto radial=p.position-cupPose.origin;
                const float radius=shape(Vessel::Cup).radius(cupHeight-cupPose.origin.y)-1;
                if(radial.x*radial.x+radial.z*radial.z>radius*radius) p.destination=Destination::Ground;
            }
            const float level=p.destination==Destination::Sieve ? targetHeight(Destination::Sieve) : p.destination==Destination::Ground ? 0 :
                p.destination==Destination::Pot ? potHeight : cupHeight;
            if((p.velocity.y<0 && p.position.y<=level && (previousY>=level || p.kind!=WaterKind::Splash)) || p.age>2.5f)
                impact(p);
        }
        float &source=phase==Phase::Brew ? kettle : pot;
        const Vessel sourceVessel=phase==Phase::Brew ? Vessel::Kettle : Vessel::Pot;
        const auto sourcePose=bodyPose(sourceVessel);
        const float level=sourceLevel+(highPourEngaged() ? sourcePose.origin.y-sourceOriginY : 0);
        const float head=std::max(0.f,level-outletFloor(sourceVessel,sourcePose));
        const float power=clamp(sqrtf(head/38));
        const auto &parameters=highPour.parameters;
        const float rate=highPourEngaged() ? parameters.flowRate : phase==Phase::Brew ? .32f : .29f;
        const float requested=std::min(source,power*rate*dt);
        float emitted=0;
        if(requested>0) {
            const Vec3 from=spoutPosition();
            const Destination destination=phase==Phase::Brew ? Destination::Sieve : Destination::Cup;
            auto to=phase==Phase::Brew ? Vec3{-70,targetHeight(Destination::Sieve),0} : Vec3{-106,targetHeight(destination),0};
            if(highPourEngaged()) to.y=cupRim;
            const float gravity=highPourEngaged() ? parameters.gravity : 1200;
            const Vec3 horizontal{to.x-from.x,0,to.z-from.z};
            float flight=sqrtf(2*std::max(10.f,from.y-to.y)/gravity);
            if(highPourEngaged()) {
                // Low-arc solution at the configured launch speed; aim through the
                // mouth, then collide with the cup interior before adding its water.
                const float dy=to.y-from.y,distance2=horizontal.x*horizontal.x+horizontal.z*horizontal.z;
                const float length2=distance2+dy*dy;
                const float speed2=std::max(parameters.jetSpeed*parameters.jetSpeed,gravity*(sqrtf(length2)+dy)*1.01f);
                const float a=speed2-gravity*dy;
                flight=sqrtf(2*length2/(a+sqrtf(std::max(0.f,a*a-gravity*gravity*length2))));
            }
            Vec3 velocity=(to-from)*(1/flight);
            velocity.y+=.5f*gravity*flight;
            if(spawn(from,velocity,requested,destination,WaterKind::Jet,power+fabsf(leanVelocity)*.3f,gravity,
                     highPourEngaged() ? parameters.splashStrength : 1,
                     highPourEngaged() ? CupContact::Approaching : CupContact::None)) {
                source-=requested; emitted=requested;
            }
        }
        flow=ease(flow,emitted/(dt*.32f),dt,18);
        jetOpen=emitted>0;
        // The sieve drains independently of the upper jet, including its last drops.
        dripClock+=dt;
        const float saturation=clamp(sieve/.055f);
        const float interval=mix(.12f,.035f,saturation);
        if(sieve>.0000001f && dripClock>=interval) {
            const float amount=sieve<.00002f ? sieve : std::min(sieve,(2.8f*sieve+.32f*saturation*saturation)*interval);
            const Vec3 from=pose(Phase::Brew,0,Vessel::Strainer).origin+Vec3{(int(dripSequence%3)-1)*7.f,-1,3};
            if(spawn(from,{0,-20,0},amount,Destination::Pot,WaterKind::Drip)) { sieve-=amount; dripClock=0; ++dripSequence; }
        }
        runoffClock+=dt;
        if(runoff>.0000001f && runoffClock>.035f) {
            const float angle=random()*2*pi,c=cosf(angle),s=sinf(angle),speed=5+random()*7;
            const auto body=shape(Vessel::Cup);
            const Vec3 from=pose(Phase::Serve,0,Vessel::Cup).at({c*body.radius(body.height()),body.height(),s*body.radius(body.height())});
            const float amount=std::min(runoff,.022f);
            if(spawn(from,{c*speed,-18-random()*12,s*speed},amount,Destination::Ground,WaterKind::Runoff,0,
                     highPourEngaged() ? highPour.parameters.gravity : 1200)) { runoff-=amount; runoffClock=0; }
        }
    }
    void advance(float dt) {
        dt=clamp(dt,.0001f,highPourEngaged() ? .25f : .08f);
        camera.advance(dt);
        if(phase==Phase::Serve) lidProgress=std::min(1.f,lidProgress+dt/.85f);
        const Vessel source=phase==Phase::Brew ? Vessel::Kettle : Vessel::Pot;
        const auto transform=bodyPose(source);
        const float level=fillPlane(shape(source),transform,phase==Phase::Brew ? kettle : pot);
        const unsigned steps=std::max(1u,static_cast<unsigned>(ceilf(dt/.012f)));
        for(unsigned i=0;i<steps;++i) step(dt/steps,level,transform.origin.y);
    }
    bool active() const {
        const bool moving=highPourEngaged() ? highPour.moving() || (target>highPour.parameters.raiseStart && !highPour.stable) || highPour.stage==HighPourStage::Hover :
            fabsf(lean-target)>.0004f || fabsf(leanVelocity)>.005f;
        return moving || (phase==Phase::Serve && lidProgress<1) || flow>.0005f ||
               sieve>.0000001f || runoff>.0000001f || particleCount() ||
               fabsf(slosh)>.015f || fabsf(sloshVelocity)>.05f ||
               potRipple.energy>.015f || cupRipple.energy>.015f || camera.moving();
    }
};
} // namespace tea
