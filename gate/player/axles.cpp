// SPDX-License-Identifier: MIT
// Adapted from Jolt WheelSettingsWV, WheelWV and vehicle friction limits.
// Copyright 2021 Jorrit Rouwe. See Jolt-LICENSE.txt.
#include "axles.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Vehicle/VehicleEngine.h>
#include <Jolt/Physics/Vehicle/VehicleTransmission.h>
#include <Jolt/Physics/Vehicle/VehicleDifferential.h>
#include <algorithm>
#include <cmath>
namespace svd {
namespace {
using std::clamp;
struct Setup {
    float torque,radius,rearShare,steering,stability,top,braking,relaxation;
    float steerTime,yawLimit;
};
// Hoon is the rated reference. Other presets scale from measured native records.
// Split and grip are handling choices, not claims of real axle gearing.
constexpr Setup presets[]={
    {640,.36f,.59f,.675f,.0074f,54,1,3.5f,.046f,10.9f},
    {264,.37f,.14f,.755f,.0084f,40,.91f,3.25f,.055f,9.7f},
    {435,.385f,.69f,.75f,.0079f,51,.97f,3.5f,.047f,10.45f},
    {606,.37f,.57f,.705f,.0075f,59,1.03f,3.85f,.053f,10.1f},
    {440,.39f,.62f,.69f,.0082f,41,.86f,3.05f,.067f,9.0f}
};
float approach(float now,float target,float dt,float tau) {
    return now+(target-now)*(1.f-std::exp(-dt/tau));
}
}
struct Dynamics::Model {
    Chassis car{};
    Setup cfg=presets[0];
    JPH::VehicleEngine engine;
    JPH::VehicleTransmission gearbox;
    JPH::VehicleDifferentialSettings center;
    JPH::LinearCurve longitudinal,lateral;
    float rearGrip=1,steer=0,hold=0,ramp=0,drift=0,load=.5f;
    unsigned mode=0,level=0;
    float lift=0, previousGas=0;
    float bias=0,rateBias=0,duration=0;
    float transfer=0, feint=0, pedalTime=0, unwind=0, slideTime=0;
    // The same per-car slide calibration is used on the road and on the deck.
    void roadCalibration(){
        bias=car.vehicle==Vehicle::Hella?.12f:0.f;
        rateBias=car.vehicle==Vehicle::Hella?-.33f:0.f;
        duration=car.vehicle==Vehicle::Caliburn?-.23f:0.f;
    }
    bool reverse=false;
    Model() {
        longitudinal.AddPoint(0,0); longitudinal.AddPoint(.06f,1.2f); longitudinal.AddPoint(.2f,1);
        lateral.AddPoint(0,0); lateral.AddPoint(3,1.2f); lateral.AddPoint(20,1);
        configure({});
    }
    void configure(Chassis c) {
        if (unsigned(c.vehicle)>=std::size(presets) || !(c.mass>400 && c.mass<8000 &&
          c.wheelbase>1.5f && c.wheelbase<5 && c.track>1 && c.track<3 &&
          std::abs(c.comY)<1 && std::abs(c.comZ)<2)) c={};
        transfer=feint=pedalTime=unwind=slideTime=lift=previousGas=0;
        car=c;
        if(mode==4) roadCalibration();
        cfg=presets[unsigned(c.vehicle)];
        rearGrip=1;load=.5f;steer=hold=ramp=drift=0;reverse=false;
        engine.mMaxTorque=cfg.torque;
        gearbox=JPH::VehicleTransmission();
        gearbox.mMode=JPH::ETransmissionMode::Auto;
        gearbox.mShiftUpRPM=5450;
        gearbox.mShiftDownRPM=2400;
        gearbox.mSwitchLatency=.20f;
        gearbox.mSwitchTime=.065f;
        gearbox.mClutchReleaseTime=.10f;
        if (c.vehicle==Vehicle::Hella) gearbox.mGearRatios={3.26f,2.14f,1.52f,1.14f,.86f};
        if (c.vehicle==Vehicle::Mackinaw) gearbox.mGearRatios={3.45f,2.21f,1.64f,1.19f,.91f};
        if (c.vehicle==Vehicle::Caliburn) gearbox.mGearRatios={2.72f,1.76f,1.32f,.99f,.70f};
        gearbox.Set(1,1);
        center.mLeftRightSplit=cfg.rearShare;
        center.mLimitedSlipRatio=2.8f;
    }
    // Treat LT/S as a brake until speed has settled. Release and reapply while
    // still rolling backwards must not lock the wheels for a second dwell.
    void pedals(Motion m,Input i,Output& out) {
        const float u=m.u,dt=m.dt;
        if (i.hand || i.accelerator>0 || i.brake==0 || u>.55f) {
            reverse=false;hold=ramp=0;
        }
        if (i.hand) return;
        if (i.accelerator>0 && i.brake>0) { out.brake=std::max(i.accelerator,i.brake);return; }
        if (i.accelerator>0) {
            if (u<-.35f) out.brake=i.accelerator;
            else out.gas=i.accelerator;
        } else if (i.brake>0) {
            if (u<-.35f && std::abs(m.v)<.75f) reverse=true;
            if (!reverse) {
                if (std::abs(u)<.35f && std::abs(m.v)<.75f) hold+=dt; else hold=0;
                if (hold>=.38f) reverse=true;
                else { out.brake=i.brake;return; }
            }
            ramp=std::min(1.f,ramp+dt/.42f);
            out.gas=-.44f*i.brake*ramp;
        }
    }
    Pair tire(float vx,float vy,float torque,float brake,float share,float dt,float grip,float reserve,Output& out) const {
        constexpr float inertia=4.2f;
        float radius=cfg.radius,mass=car.mass;
        const float rolling=vx/radius;
        const float omega=brake>0 ? 0 : rolling+torque*dt/inertia;
        const float slip=std::abs(omega*radius-vx)/std::max(.001f,std::abs(vx));
        const float degrees=std::atan2(std::abs(vy),std::max(.001f,std::abs(vx)))*57.29578f;
        out.slip=std::max(out.slip,degrees);
        const float normal=share*mass*9.81f*dt;
        const float maxX=longitudinal.GetValue(slip)*normal;
        const float maxY=lateral.GetValue(degrees)*normal*grip;
        const float desired=brake>0 ? -std::copysign(std::min(16.f*brake,std::abs(vx)*7.f),vx)*share*mass*dt
                                    : (omega-rolling)*inertia/radius;
        // More response to small slip at parking speeds. Preserve Jolt's peak
        // friction and cap the low-speed impulse against the available velocity.
        const float low=clamp((13.f-std::abs(vx))/10.f,0.f,1.f);
        const float rate=std::min(cfg.relaxation*(1+.83f*low),.42f/dt);
        const float lateralWish=clamp(-vy*mass*dt*rate*grip,-maxY,maxY);
        // Share the traction circle when turning under power or braking.
        // With zero slip the previous longitudinal solution is unchanged.
        const float budget=1.44f*normal*normal;
        const float priority=lateralWish*reserve;
        const float limit=std::min(maxX,std::sqrt(std::max(0.f,budget-priority*priority)));
        const float x=clamp(desired,-limit,limit);
        const float room=std::sqrt(std::max(0.f,budget-x*x));
        const float y=clamp(lateralWish,-room,room);
        return {x/(mass*dt),y/(mass*dt)};
    }
    Output update(Motion m,Input input) {
        Output out{};
        auto [u,v,yaw,dt]=m;
        pedals(m,input,out);
        const float gas=out.gas,brake=out.brake;
        const bool hand=input.hand,ref=car.vehicle==Vehicle::Hoon;
        const float arm=.5f*car.wheelbase;
        out.frontArm=arm;out.rearArm=-arm;
        const float slipAngle=std::atan2(v,std::max(u,2.f));
        const float speedAbs=std::abs(u);
        const float lock=std::abs(input.steer);
        // Enter only on a steered handbrake tap. The low-speed branch permits
        // a tight powered circle without making an ordinary turn a drift.
        if (hand && u>3 && u<34 && lock>.28f) {
            drift=1;
        } else if (speedAbs<1.5f || brake>0 || u>36 || gas<0) drift=0;
        else if (!hand) {
            const bool power=gas>.45f && lock>.65f && speedAbs<12;
            float keep=gas>0 && std::abs(slipAngle)>.08f && std::abs(slipAngle)<.44f ? 2.0f:.42f;
            if (!power) drift=std::max(0.f,drift-dt/keep);
        }
        // A deliberate lift and reapplication in a loaded corner. Require
        // established rotation and a narrow speed band. Never trigger on a
        // steady full-throttle turn or a normal alternating lane change.
        if(level && !hand && drift==0 && !brake && u>6 && u<15 && lock>.8f &&
           yaw*input.steer>.48f && std::abs(slipAngle)<.24f) {
            if(previousGas>.75f && gas<.1f) lift=.42f;
            else lift=std::max(0.f,lift-dt);
            if(gas>.85f && lift>.03f && lift<.31f) {
                drift=.42f+.1f*level;
                lift=0;
            }
        } else lift=0;
        previousGas=gas;
        // Track lateral load through a brief lift/brake and opposite lock.
        // Do not unload the rear for an ordinary change of lane under power.
        const bool road=mode==4;
        pedalTime=input.brake>.05f ? pedalTime+dt : 0;
        const bool gesture=!road || (pedalTime<.36f && input.accelerator<.05f && input.brake>.18f);
        if (mode && gesture && !hand && u>7 && u<17 && input.steer*transfer<-.21f &&
            input.steer*yaw<-.12f && brake>0 && lock>.8f) feint=.68f+duration;
        transfer=approach(transfer,yaw,dt,.16f);
        feint=std::max(0.f,feint-dt);
        if (hand || u<4 || u>19 || lock<.1f || gas<0) feint=0;
        // Holding the service brake is a stop, even after an evasive swerve.
        if(road && pedalTime>.40f) feint=0;
        if (feint>0) drift=std::max(drift,.85f);
        // Allow a small gap between key presses. Once the driver actually
        // centres the rack, return rear lateral capacity and countersteer.
        const bool sliding=road && drift>.55f && lock>.65f && gas>0 && u>3 && u<11 &&
                           yaw*input.steer>.6f && slipAngle*input.steer<-.18f;
        if (sliding) slideTime=std::min(.5f,slideTime+dt);
        else if (lock>=.12f || hand || brake>0 || u<2 || u>13 || unwind>.72f) slideTime=0;
        unwind=road && !hand && lock<.12f && (drift>0 || slideTime>.32f) ? unwind+dt : 0;
        if(unwind>.075f) drift=std::max(0.f,drift-5.5f*dt);
        const float tight=drift*clamp((13-speedAbs)/4,0.f,1.f)*clamp((lock-.55f)/.35f,0.f,1.f);
        const float circle=mode && !hand && gas>0 ? tight : 0.f;
        const float outward=-input.steer*slipAngle;
        const float spin=input.steer*yaw;
        const float pace=std::hypot(u,v);
        float aim=hand?.38f:1.f-.35f*drift-.23f*tight;
        if (circle>0) {
            const float balance=clamp(.54f+bias+.75f*(outward-.45f)+.32f*(spin-1.3f),.32f,.96f);
            aim+=circle*(balance-aim);
        }
        if (feint>0) aim=std::min(aim,.36f);
        rearGrip=approach(rearGrip,aim,dt,hand?.09f:unwind>.075f?.11f:.21f);
        out.grip=rearGrip;
        // Shorten the travel through centre on a direction change. Keep
        // proportional stick input and slow the rack at highway speed.
        const float response=cfg.steerTime+.0019f*std::min(40.f,speedAbs);
        // Fade out on the highway, during slides and in reverse. The
        // approved physical lock, torque, pedal mapping and mass stay fixed.
        const float agile=(!hand && !drift && !feint && u>0)
            ? level*clamp((30.f-u)/10.f,0.f,1.f)*clamp(u/5.f,0.f,1.f) : 0.f;
        const float tau=input.steer*steer<0 ? (.55f-.09f*agile)*response :
                        lock==0?.048f:response*(1.f-.085f*agile);
        steer=approach(steer,input.steer,dt,tau);
        out.steer=steer;
        const float rack=cfg.steering/(1.f+cfg.stability*(1.f-.12f*agile)*u*u);
        const float offset=clamp(car.comY,-.45f,.45f);
        const float rearSpeed=v-(arm+offset)*yaw;
        // Bleed off excess rear slip through the steering rack. Allow
        // more slip while deliberately sliding. No angular velocity writes.
        const float rearAngle=std::atan2(rearSpeed,std::max(u,3.f));
        const float freeSlip=.14f+.10f*drift;
        const float excess=rearAngle-clamp(rearAngle,-freeSlip,freeSlip);
        const float assist=clamp((u-4.f)*.25f,0.f,1.f)*(1-tight);
        const float vf=v+(arm-offset)*yaw;
        const float correction=clamp(.95f*excess,-.39f,.39f)*assist;
        float demand=steer*rack+correction;
        // At low speed ordinary rack assist fades. During a sustained powered
        // slide, point the front wheels along the contact velocity on release
        // so the rear tires can arrest yaw. Any new steering cancels this.
        if (slideTime>.32f && unwind>.075f && yaw*v<0) {
            const float blend=clamp((unwind-.075f)/.12f,0.f,1.f)
                             *clamp((.72f-unwind)/.22f,0.f,1.f)
                             *clamp(std::abs(yaw)*2.f,0.f,1.f);
            const float target=clamp(std::atan2(vf,std::max(u,3.f))-.055f*yaw,-.53f,.53f);
            demand+=blend*(target-demand);
        }
        const float delta=clamp(demand,-cfg.steering,cfg.steering);
        const float c=std::cos(delta),s=std::sin(delta);
        const float frontSpeed=c*u+s*vf;
        const float speed=.5f*(frontSpeed+u);
        const auto rpm=[&] {
            engine.SetCurrentRPM(std::abs(speed*gearbox.GetCurrentRatio())*center.mDifferentialRatio*
                                 JPH::VehicleEngine::cAngularVelocityToRPM/cfg.radius);
        };
        rpm();
        const float direction=gas!=0 ? gas : (gearbox.GetCurrentGear()<0 ? -1.f : 1.f);
        gearbox.Update(dt,engine.GetCurrentRPM(),direction,!hand && gas>0 && std::abs(v)<4);
        rpm();
        const float ratio=gearbox.GetCurrentRatio()*center.mDifferentialRatio;
        // Feather power during an intentional low-speed slide. Leave straight
        // acceleration and ordinary cornering unchanged.
        const float paceLimit=mode==1 || road ? 7.6f : mode==2 ? 8.6f : 6.8f;
        const float powerScale=1-circle*clamp(.24f*(pace-paceLimit)+.28f,.0f,.94f);
        const float throttle=powerScale*std::abs(gas)*clamp((gas<0 ? 9.f+u : cfg.top-u)/5.f,0.f,1.f);
        const float torque=engine.GetTorque(throttle)*ratio*gearbox.GetClutchFriction();
        out.gear=float(gearbox.GetCurrentGear());out.rpm=engine.GetCurrentRPM();out.torque=torque;
        float front,rear;
        center.CalculateTorqueRatio(frontSpeed/cfg.radius,u/cfg.radius,front,rear);
        const float request=brake>0 ? -std::copysign(11.f*brake,u) : torque/(car.mass*cfg.radius);
        if (ref) load=clamp(.5f-.014f*request,.32f,.68f);
        else {
            // Approximate pitch settling without competing with suspension forces.
            float height=clamp(cfg.radius+car.comZ,.35f,.9f);
            float target=.5f+car.comY/car.wheelbase-height*request/(9.81f*car.wheelbase);
            load=approach(load,clamp(target,.29f,.71f),dt,.10f);
        }
        float grip=ref?1.f:1.f-clamp(std::abs(yaw*u)*.004f*1.65f/car.track,0.f,.08f);
        const float reserve=brake>0?.72f:.84f;
        auto f=tire(frontSpeed,c*vf-s*u,front*torque,brake*cfg.braking,load,dt,grip,reserve,out);
        auto r=tire(u,rearSpeed,rear*torque,hand?1.f:brake*cfg.braking,1-load,dt,
                    rearGrip*grip,hand?0.f:reserve*(1-drift+circle*.85f),out);
        // When approaching the lateral acceleration limit, give the rear
        // axle time to catch up by reducing front cornering demand. Never
        // reverse a tire impulse or add an independent yaw torque.
        if (u>4 && f.y*yaw>0) {
            const float normal=cfg.yawLimit*(1+.035f*agile)/u + drift*.38f + tight*1.7f;
            const float limit=normal+circle*(clamp(1.35f+rateBias+.95f*(.48f-outward),.75f,1.85f)-normal);
            const float over=std::max(0.f,std::abs(yaw)-limit);
            const float resisting=(arm+offset)*r.y;
            const float driving=(arm-offset)*(s*f.x+c*f.y);
            const float moment=std::copysign(1.f,yaw)*(driving-resisting);
            const float cut=clamp(moment/((arm-offset)*c)+5*over,0.f,std::abs(f.y));
            f.y-=std::copysign(cut*clamp(over*6.f,0.f,1.f),f.y);
        }
        out.front={c*f.x-s*f.y,s*f.x+c*f.y};out.rear=r;
        return out;
    }
};
Dynamics::Dynamics():model(new Model) {}
void Dynamics::practice(unsigned mode,float grip,float rate,float duration){
    model->mode=mode;
    if (mode==4) {model->roadCalibration();return;}
    model->bias=clamp(grip,-.32f,.32f);
    model->rateBias=clamp(rate,-.55f,.55f);
    model->duration=clamp(duration,-.45f,1.25f);
}
Dynamics::~Dynamics()=default;
void Dynamics::agility(unsigned n){ model->level=n<=2?n:0; }
void Dynamics::reset(Chassis c){ model->configure(c); }
Output Dynamics::step(Motion m,Input i){
    if (!(m.dt>0 && m.dt<=.075f && std::abs(m.u)<90 && std::abs(m.v)<35 && std::abs(m.yaw)<6 &&
          std::abs(i.steer)<=1 && i.accelerator>=0 && i.accelerator<=1 && i.brake>=0 && i.brake<=1)) return {};
    return model->update(m,i);
}
}
