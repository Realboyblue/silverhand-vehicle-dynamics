// SPDX-License-Identifier: MIT
#include "axles.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <vector>
using namespace svd;
void require(bool ok){ if (!ok) std::abort(); }
static void simulate(Vehicle cls,float dt) {
    // Same observations and keyboard inputs must produce identical ordinary
    // response. Only deliberate slide initiation may diverge.
    Dynamics baseline,practice,road;
    road.practice(4);
    road.reset({cls});
    baseline.reset({cls});
    practice.reset({cls});
    practice.practice(1);
    for(float speed:{3.f,10.f,32.f}) for(float yaw:{-.4f,.4f})
        for(Input i:{Input{1,1,0,false}, Input{-1,1,0,false}, Input{0,0,1,false}, Input{0,1,1,false}}){
            Motion frame{speed,.3f,yaw,dt};
            auto l=baseline.step(frame,i),r=practice.step(frame,i),q=road.step(frame,i);
            require(l.front.x==q.front.x && l.front.y==q.front.y &&
                    l.rear.x==q.rear.x && l.rear.y==q.rear.y && q.grip==1);
            require(l.front.x==r.front.x && l.front.y==r.front.y &&
                    l.rear.x==r.rear.x && l.rear.y==r.rear.y && r.grip==1);
        }
    practice.reset({cls});
    for(float t=0;t<.45f;t+=dt) practice.step({11,0,-.55f,dt},{-1,1,0,false});
    auto feint=practice.step({11,0,-.55f,dt},{1,0,1,false});
    require(feint.grip<1 && feint.brake>0 && !feint.gas);
    for(float t=0;t<3;t+=dt) feint=practice.step({8,0,0,dt},{});
    require(feint.grip>.999f);
    for(float side:{-1.f,1.f}){
        practice.reset({cls});
        for(float t=0;t<.36f;t+=dt)practice.step({5,0,side,dt},{side,0,0,true});
        for(float t=0;t<2;t+=dt){
            auto out=practice.step({6,-side*3,side*1.35f,dt},{side,1,0,false});
            require(out.gas>0 && out.grip<.9f && out.torque>0);
            require(std::hypot(out.front.x,out.front.y)+std::hypot(out.rear.x,out.rear.y)<11.773f);
        }
    }
    // Compare the embedded release defaults against the accepted practice
    // selector, including analogue throttle and both directions of steering.
    for(float side:{1.f,-1.f}) {
        road.reset({cls});
        practice.practice(1,cls==Vehicle::Hella?.12f:0.f,cls==Vehicle::Hella?-.33f:0.f,
                            cls==Vehicle::Caliburn?-.23f:0.f);
        practice.reset({cls});
        for (int n=0;n<42;++n) {
            const Input i=n<10?Input{side,0,0,true}:Input{side,.83f,0,false};
            Motion m{6,-3*side,1.3f*side,dt};
            auto ref=practice.step(m,i),o=road.step(m,i);
            require(o.front.x==ref.front.x && o.rear.x==ref.rear.x &&
                    o.front.y==ref.front.y && o.rear.y==ref.rear.y);
        }
        // Releasing a slide should restore rear grip earlier than the
        // original deck response. Follow-up input must still steer.
        Output refExit,exit;
        for(float t=0;t<.23f;t+=dt) {
            Motion m{6,-3*side,1.3f*side,dt};
            refExit=practice.step(m,{});
            exit=road.step(m,{});
        }
        require(exit.grip>refExit.grip);
        for(float t=0;t<.18f;t+=dt) exit=road.step({6,0,0,dt},{-side,.5f,0,false});
        require(exit.front.y*side<0 && exit.steer*side<-.5f);
        for(float t=0;t<.9f;t+=dt) exit=road.step({6,-.3f*side,.1f*side,dt},{});
        require(exit.grip>.98f);
        road.reset({cls});
        for(float t=0;t<.45f;t+=dt) road.step({11,0,-.55f*side,dt},{-side,1,0,false});
        auto both=road.step({11,0,-.55f*side,dt},{side,1,1,false});
        require(both.grip==1 && !both.gas && both.brake==1);
        auto stop=road.step({11,0,-.55f*side,dt},{side,0,1,false});
        require(stop.grip<1);
        for(float t=0;t<1.5f;t+=dt)stop=road.step({9,0,-.55f*side,dt},{side,0,1,false});
        require(stop.grip>.99f);
    }
    Dynamics d;
    d.reset({cls});
    float u=0;
    auto run=[&](float seconds,Input i){
        Output o;
        for(float t=0;t<seconds;t+=dt) {
            o=d.step({u,0,0,dt},i);
            require(!(o.torque && o.brake));
            require(o.gas*o.torque>=0 && o.brake*o.gas==0);
            if (o.torque<0) require(o.gear==-1);
            u+=(o.front.x+o.rear.x)*dt;
        }
        return o;
    };
    auto a=run(3,{0,1,0,false});
    require(u>7 && a.gear>=1);
    run(6,{0,0,1,false});
    require(u<-1 && u>=-10);
    float v=u;
    run(.12f,{});
    run(.18f,{0,0,1,false});
    require(u<=v+.05f);
    run(3,{0,1,0,false});
    require(u>1);
    auto both=run(.2f,{0,1,1,false});
    require(!both.gas && both.brake==1);
    d.reset({cls});
    auto l=d.step({12,0,0,dt},{.6f,.4f,0,false});
    d.reset({cls});
    auto r=d.step({12,0,0,dt},{-.6f,.4f,0,false});
    require(l.front.y>0 && l.front.y==-r.front.y && l.rear.y==0);
    d.reset({cls});
    for(int n=0;n<16;n++) require(d.step({16,0,.1f,dt},{1,.8f,0,false}).grip==1);
    for(int n=0;n<16;n++) a=d.step({16,0,.1f,dt},{1,0,0,true});
    require(a.grip<.5f && a.torque==0);
    for(float t=0;t<2.5f;t+=dt) a=d.step({16,0,0,dt},{});
    require(a.grip>.999f);
    // A released handbrake must not create a permanent assist state.
    d.reset({cls});
    for(float t=0;t<.5f;t+=dt) a=d.step({5,0,0,dt},{1,0,0,false});
    require(a.steer>.99f && a.grip==1);
    for(float t=0;t<.075f;t+=dt) a=d.step({5,0,0,dt},{-1,0,0,false});
    require(a.steer<0 && a.front.y<0);
    for(float t=0;t<.22f;t+=dt) a=d.step({5,0,0,dt},{-1,0,0,true});
    require(a.grip<.55f);
    for(float t=0;t<3;t+=dt) a=d.step({5,0,0,dt},{});
    require(a.grip>.999f && std::abs(a.steer)<.001f);
    // Both axle impulses must remain inside their combined traction budget.
    for(float speed:{2.f,9.f,18.f,36.f}) for(float side:{-2.f,0.f,2.f})
        for(Input i: {Input{.8f,1,0,false}, Input{-.8f,0,1,false}, Input{1,0,0,true}}) {
            a=d.step({speed,side,.35f,dt},i);
            float total=std::hypot(a.front.x,a.front.y)+std::hypot(a.rear.x,a.rear.y);
            require(total<=1.2f*9.81f+.0001f);
        }
    require(!d.step({0,0,0,.12f},{0,1,0,false}).front.x);
}
int main() {
    std::vector<std::future<void>> workers;
    for (int i=0;i<5;i++) workers.emplace_back(std::async(std::launch::async,[i]{
        for(float dt:{.016f,.033f,.050f,.075f}) simulate(Vehicle(i),dt);
    }));
    for(auto& w:workers) w.get();
    puts("5 vehicle classes x 4 timesteps passed");
}
