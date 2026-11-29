#include "tea_scene.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace tea;
void advance(State &state,float seconds) {for(unsigned i=0;i<unsigned(seconds*100);++i) state.advance(.01f);}
float distance(Vec3 a,Vec3 b) {const auto d=a-b;return sqrtf(d.x*d.x+d.y*d.y+d.z*d.z);}
unsigned jets(const State &s) {unsigned n=0;for(const auto &p:s.particles)n+=p.active && p.kind==WaterKind::Jet;return n;}

int main(int argc,char **argv) {
    assert(argc==2);
    State s;s.lidProgress=1;
    if(!std::strcmp(argv[1],"control")) {
        s.turn(8);advance(s,1.5f);
        assert(s.phase==Phase::Serve && s.highPourEngaged());
        assert(s.lean>.5f && s.highPour.lift==0);
        assert(s.highPour.offset.x<-35 && s.highPour.offset.y<-26);
        s.turn(12);advance(s,3);
        assert(s.highPour.lift>.99f && s.lean>.94f);
        assert(s.highPour.offset.x>28 && s.highPour.offset.x<30);
        const float high=s.highPour.offset.y;
        advance(s,5);
        assert(s.highPour.lift>.99f && fabsf(s.highPour.offset.y-high)<2);
        s.turn(-10);advance(s,2);
        assert(s.highPour.lift<.001f && s.lean<.66f);
        assert(s.highPour.offset.x<-38 && s.highPour.offset.y<-29);
        s.turn(-10);advance(s,7);
        assert(s.lean==0 && s.highPour.lift==0 && !s.active());
        assert(s.highPour.offset.x==0 && s.highPour.offset.y==0 && s.bodyPose(Vessel::Pot).origin.y==115);
        const auto parameters=s.highPour.parameters;
        s.start(Phase::Serve);assert(!s.highPourEngaged() && s.highPour.parameters.liftPx==parameters.liftPx);
        s.turn(20);advance(s,2);assert(s.highPour.lift>.8f);
        s.changePhase();s.changePhase();s.turn(1);
        assert(s.highPour.lift==0 && s.bodyPose(Vessel::Pot).origin.y==115);
        std::puts("PASS: knob controls hold, raise, lower and straighten; no automatic cycle");
    } else if(!std::strcmp(argv[1],"ballistic")) {
        s.turn(20);
        bool checked=false,bound=false;
        for(unsigned i=0;i<240;++i) {
            s.advance(.01f);
            for(const auto &p:s.particles) if(p.active && p.kind==WaterKind::Jet && p.age==0) {
                assert(distance(p.position,s.spoutPosition())<.0001f);bound=true;
            }
            if(s.highPour.lift>.2f && s.highPour.lift<.8f) {
                for(unsigned slot=0;slot<s.particles.size();++slot) {
                    const auto p=s.particles[slot];
                    if(!p.active || p.kind!=WaterKind::Jet || p.age>.03f) continue;
                    const auto expected=p.position+p.velocity*.02f+Vec3{0,-.5f*p.gravity*.02f*.02f,0};
                    const auto before=s.bodyPose(Vessel::Pot).origin;
                    const float gravity=s.highPour.parameters.gravity;
                    s.highPour.parameters.gravity=gravity*.7f;
                    s.advance(.02f);
                    assert(distance(s.particles[slot].position,expected)<.002f);
                    assert(s.particles[slot].gravity==gravity);
                    assert(distance(before,s.bodyPose(Vessel::Pot).origin)>.01f);
                    checked=true;break;
                }
            }
            if(checked) break;
        }
        assert(checked && bound);
        const auto pot=s.bodyPose(Vessel::Pot);
        const auto tip=potSpout[4];
        assert(distance(s.spoutPosition(),pot.at({tip.x,tip.y,0}))<.0001f);
        assert(distance(s.coverPose().origin,pot.at({0,73,0}))<.0001f);
        std::puts("PASS: live nozzle/lid pose; released water follows its own ballistic trajectory and gravity");
    } else if(!std::strcmp(argv[1],"water")) {
        const float total=s.totalWater();s.turn(20);
        bool emitted=false,arrived=false,tail=false;
        unsigned entered=0,missed=0;
        for(unsigned i=0;i<600;++i) {
            s.advance(.01f);
            emitted|=s.jetOpen;
            if(s.cup>0) {assert(emitted);arrived=true;}
            if(!emitted) assert(s.cup==0);
            for(const auto &p:s.particles) if(p.active && p.kind==WaterKind::Jet) {
                entered+=p.cupContact==CupContact::Inside;
                missed+=p.destination==Destination::Ground;
            }
            assert(fabsf(s.totalWater()-total)<.0002f);
        }
        s.turn(-20);
        float waterAtCutoff=0;
        for(unsigned i=0;i<600;++i) {
            s.advance(.01f);
            if(!s.jetOpen && jets(s)>0 && !tail) {tail=true;waterAtCutoff=s.cup+s.runoff+s.ground;}
            assert(fabsf(s.totalWater()-total)<.0002f);
        }
        assert(arrived && entered>20 && missed==0 && tail);
        assert(s.cup+s.runoff+s.ground>waterAtCutoff && jets(s)==0);
        assert(s.particleCount()==0 && s.cup<=shape(Vessel::Cup).capacity+.00001f);
        const float before=s.totalWater();s.changePhase();s.changePhase();assert(fabsf(s.totalWater()-before)<.00001f);
        State miss;miss.pot=miss.kettle=0;
        miss.spawn({0,60,0},{0,-100,0},.01f,Destination::Cup,WaterKind::Jet,1,1200,1,CupContact::Approaching);
        advance(miss,1);
        assert(miss.cup==0 && fabsf(miss.ground-.01f)<.000001f && fabsf(miss.totalWater()-.01f)<.000001f);
        State splashMiss;splashMiss.pot=splashMiss.kettle=0;
        splashMiss.spawn({0,60,0},{0,-100,0},.01f,Destination::Cup,WaterKind::Splash);
        advance(splashMiss,1);
        assert(splashMiss.cup==0 && fabsf(splashMiss.ground-.01f)<.000001f);
        std::printf("PASS: actual mouth entry, water conservation and independent tail; inside samples=%u missed=%u\n",entered,missed);
    } else if(!std::strcmp(argv[1],"impact")) {
        State low,high;Particle p;
        p.active=true;p.kind=WaterKind::Jet;p.destination=Destination::Cup;p.cupContact=CupContact::Inside;
        p.volume=.004f;p.force=.6f;p.splashStrength=1.25f;p.position={-106,20,0};
        p.velocity={-150,-200,0};low.impact(p);
        p.velocity={-150,-600,0};high.impact(p);
        assert(high.cupRipple.energy>low.cupRipple.energy);
        float lowSpeed=0,highSpeed=0;
        for(const auto &v:low.particles) if(v.active)lowSpeed=std::max(lowSpeed,v.velocity.y);
        for(const auto &v:high.particles) if(v.active)highSpeed=std::max(highSpeed,v.velocity.y);
        assert(highSpeed>lowSpeed && high.particleCount()<=3);
        std::puts("PASS: higher impact strengthens ripples and bounded splashes");
    } else if(!std::strcmp(argv[1],"parameters")) {
        auto &p=s.highPour.parameters;p.liftPx=100;p.retreatPx=40;p.gravity=900;p.jetSpeed=380;p.flowRate=.065f;
        p.tiltSeconds=.6f;p.moveSeconds=.8f;p.splashStrength=1.7f;
        const float total=s.totalWater();s.turn(20);
        for(unsigned i=0;i<40;++i) {
            s.advance(.16f);
            assert(fabsf(s.totalWater()-total)<.0002f && s.particleCount()<=112);
            for(const auto &particle:s.particles) if(particle.active) {
                assert(std::isfinite(particle.position.x) && std::isfinite(particle.position.y));
                if(particle.kind==WaterKind::Jet) assert(particle.gravity==900 && particle.destination==Destination::Cup);
            }
        }
        assert(s.highPour.offset.y>104 && s.highPour.offset.y<107 && s.highPour.offset.x>38);
        s.turn(-20);for(unsigned i=0;i<60;++i)s.advance(.16f);
        assert(s.lean==0 && s.highPour.lift==0 && !s.active());
        std::puts("PASS: adjustable parameters, coarse device-rate stepping, bounded particles and finite shutdown");
    } else if(!std::strcmp(argv[1],"render")) {
        std::vector<uint16_t> image(480*480),depth(image.size());s.turn(20);advance(s,2);
        for(float yaw:{-.65f,-.12f,.65f}) for(float pitch:{.13f,.43f,1.02f}) {
            s.camera.yaw=yaw;s.camera.pitch=pitch;
            Renderer r(image.data(),depth.data(),480,480,s.camera);draw(r,s);
            assert(std::count_if(image.begin(),image.end(),[](uint16_t p){return p!=0;})>1200);
            const auto pose=s.bodyPose(Vessel::Pot);
            for(const auto section:potSections) for(unsigned i=0;i<24;++i) {
                const float angle=i*2*pi/24;
                const auto p=r.project(pose.at({section.radius*cosf(angle),section.y,section.radius*sinf(angle)}));
                assert(p.x>3 && p.x<457 && p.y>3 && p.y<457);
            }
        }
        std::puts("PASS: existing material and geometry render within the 480px composition across camera extremes");
    } else return 2;
}
