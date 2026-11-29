#include "tea_state.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

void advance(tea::State &state,float seconds) {
    for(int i=0;i<int(seconds*100);++i) state.advance(.01f);
}
int main() {
    using namespace tea;
    State state;
    state.start(Phase::Brew);
    state.kettle-=.005f; state.pot=.005f;
    const float initial=state.totalWater();
    state.changePhase();
    assert(fabsf(state.pot-.005f)<.000001f);
    assert(fabsf(state.totalWater()-initial)<.000001f);
    state.changePhase();
    assert(fabsf(state.pot-.005f)<.000001f);

    state.start(Phase::Brew); state.lean=state.target=.9f;
    advance(state,.1f);
    assert(state.kettle<.96f && state.pot==0 && state.sieve==0 && state.particleCount()>0);
    float sieveAt=0,potAt=0;
    for(unsigned i=0;i<150;++i) {
        state.advance(.01f);
        if(state.sieve>0 && !sieveAt) sieveAt=state.time;
        if(state.pot>0 && !potAt) potAt=state.time;
    }
    assert(sieveAt>0 && potAt>sieveAt+.05f);
    state.lean=state.target=0;
    bool sawTail=false;
    for(unsigned i=0;i<250;++i) {
        state.advance(.01f);
        unsigned jets=0,drips=0;
        for(const auto &p:state.particles) if(p.active) { jets+=p.kind==WaterKind::Jet; drips+=p.kind==WaterKind::Drip; }
        if(jets==0 && drips>0) sawTail=true;
    }
    assert(sawTail);
    assert(fabsf(state.totalWater()-.96f)<.00005f);

    state.start(Phase::Brew); state.target=1;
    for(unsigned i=0;i<1600;++i) { state.advance(.01f); assert(fabsf(state.totalWater()-.96f)<.0001f); }
    assert(state.pot<=.820001f && state.sieve<=.055001f);
    state.changePhase(); const float retained=state.totalWater(); assert(state.ground==0); state.target=1;
    bool sawSplashBeforeFull=false;
    for(unsigned i=0;i<1500;++i) {
        state.advance(.01f);
        for(const auto &p:state.particles) if(p.active && p.kind==WaterKind::Splash && state.cup<.25f) sawSplashBeforeFull=true;
        assert(fabsf(state.totalWater()-retained)<.00015f);
        assert(state.cup<=.260001f);
    }
    assert(sawSplashBeforeFull && state.ground>.1f);

    state.start(Phase::Serve);
    const float source=state.pot,total=state.totalWater();
    state.camera.drag(80,-65); advance(state,1);
    assert(state.camera.pitch>.43f && state.camera.yaw>-.12f);
    assert(state.lean==0 && state.target==0 && state.pot==source);
    assert(state.totalWater()==total);
    state.cupRipple.hit(1); assert(state.active());
    advance(state,8); assert(!state.active());

    state.start(Phase::Brew); state.lean=state.target=1;
    for(auto &p:state.particles) { p.active=true; p.position={0,1000,0}; p.volume=0; }
    state.advance(.01f); assert(state.kettle==.96f);
    std::puts("PASS: conserved water, delayed sieve delivery and tail, independent camera, impact splash, finite motion and particle capacity");
}
