#include "amdm/CombatCore.hpp"
#include "amdm/GiftBalance.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
using namespace amdm;
void check(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
bool near(double a,double b) { return std::abs(a-b)<1e-9; }
void gestures() {
    const std::array<Vec2,8> samples{{{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1}}};
    for (int fps : {30,60,120}) for (int repeat=0; repeat<100; ++repeat) {
        for (int i=0;i<8;++i) {
            GestureAccumulator g;
            for (int k=0;k<fps;++k) check(g.Add({samples[i].x/fps,samples[i].y/fps}),"sample");
            GestureSettings s; s.sectors=8;
            auto r=g.Resolve(s); check(r && int(r->direction)==i && r->amplitude==Amplitude::Long,"eight directions");
            if (i%2==0) { r=g.Resolve(); check(r && int(r->direction)==i,"four directions"); }
        }
    }
    GestureAccumulator g; check(!g.Resolve(),"empty");
    g.Add({.05,0}); check(!g.Resolve(),"dead zone");
    g.Add({.2,0}); check(g.Resolve()->amplitude==Amplitude::Short,"short");
    g.Add({.3,0}); check(g.Resolve()->amplitude==Amplitude::Medium,"medium");
    g.Reset(); g.Add({1,0}); g.Add({-1,0}); check(!g.Resolve(),"cancelled displacement");
    check(!g.Add({std::numeric_limits<double>::infinity(),0}),"invalid input");
    GestureSettings s; s.sectors=7; check(!g.Resolve(s),"invalid config");
}
void contexts() {
    InputArbiter a;
    check(a.Acquire(InputContext::Attack),"attack owns");
    check(!a.Acquire(InputContext::Magic),"no preemption");
    check(!a.Release(InputContext::Guard),"wrong owner");
    check(a.Acquire(InputContext::Menu),"menu priority");
    a.LoseFocus(); check(a.Owner()==InputContext::Menu,"menu remains");
    check(a.Release(InputContext::Menu),"close menu");
    check(a.Acquire(InputContext::Magic),"magic owns");
    a.LoseFocus(); check(a.Owner()==InputContext::Camera,"focus loss");
}
void phases() {
    AttackMachine a; check(!a.Commit(),"cannot commit idle");
    check(a.Begin() && a.Cancel(),"cancel windup");
    check(a.Begin() && !a.Commit({0,.18,.3}),"invalid timing");
    check(a.Commit() && !a.Cancel() && !a.Begin(),"committed");
    check(a.Advance(.12) && a.Phase()==AttackPhase::Active,"active");
    check(a.Advance(.09) && near(a.PhaseProgress(),.5),"phase progress");
    check(a.Obstacle() && a.Phase()==AttackPhase::Recovery && a.PhaseProgress()==0,"obstacle");
    check(a.Advance(.3) && a.Phase()==AttackPhase::Idle,"recovery");
    for (int fps : {30,60,120}) {
        check(a.Begin() && a.Commit(),"start");
        for (int i=0;i<fps;++i) a.Advance(1.0/fps);
        check(a.Phase()==AttackPhase::Idle,"frame partition");
    }
    check(!a.Advance(-1),"negative time");
    AttackPhase observed[3]; int observedCount=0;
    check(a.Begin() && a.Commit(),"observed start");
    check(a.Advance(1.0,[&](AttackPhase p){ if(observedCount<3) observed[observedCount++]=p; }),"observed advance");
    check(observedCount==3 && observed[0]==AttackPhase::Active && observed[1]==AttackPhase::Recovery && observed[2]==AttackPhase::Idle,"all phase events");
}
void gifts() {
    for (int i=0;i<=1000;++i) {
        auto f=Forms(i/1000.0), m=Forms(1-i/1000.0);
        check(f.martial>=.85 && f.martial<=1 && f.arcane>=.85 && f.arcane<=1,"bounds");
        check(near(f.martial,m.arcane),"symmetry");
    }
    for(double r : {.35,.5,.65}) check(near(Forms(r).arcane,1)&&near(Forms(r).martial,1),"neutral");
    GiftBalance g;
    for(int i=0;i<10;++i) check(g.Apply({"weapon"+std::to_string(i),1,0}),"encounter");
    check(near(g.Current().arcane,(.85+.15*.5*std::pow(.8,10)/.35)),"ten encounters");
    auto snap=g.Snapshot();
    check(!g.Apply({"weapon0",0,1}) && near(g.Ratio(),snap.ratio),"duplicate");
    check(g.Apply({"forced",0,1,true,true}) && near(g.Ratio(),snap.ratio),"forced");
    check(g.Apply({"empty",0,0}) && near(g.Ratio(),snap.ratio),"no practice");
    check(g.Apply({"spam",0,100,false}) && near(g.Ratio(),snap.ratio),"spam");
    check(!g.Apply({"bad",-1,0}),"invalid practice");
    for(int i=0;i<4;++i) g.Apply({"mixed"+std::to_string(i),1,1});
    check(near(g.Current().arcane,1),"faster recovery");
    check(g.Harmony(true,true) && !g.Harmony(true,false),"harmony gating");
    check(near(g.HybridCostFactor(true,true,true),.95) && near(g.HybridCostFactor(true,true,false),1),"hybrid only");
    GiftBalance restored; check(restored.Restore(snap),"restore");
    check(!restored.Apply({"weapon0",1,0}) && near(restored.Ratio(),snap.ratio),"restore ledger");
    GiftBalance flip; check(flip.Restore({.55,{}}),"flip setup");
    flip.Apply({"switch",0,1}); check(near(flip.Ratio(),.5),"no fast overshoot");
    check(!flip.Restore({1.1,{}}),"invalid snapshot");
    check(Describe(.85)==FormState::Suppressed && Describe(.87)==FormState::Weakened && Describe(.90)==FormState::SlightlyWeakened && Describe(.95)==FormState::Excellent,"state boundaries");
}
int main() {
    try { gestures(); std::cout<<"PASS gestures\n"; contexts(); std::cout<<"PASS contexts\n"; phases(); std::cout<<"PASS attack phases\n"; gifts(); std::cout<<"PASS gift balance\n"; }
    catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
