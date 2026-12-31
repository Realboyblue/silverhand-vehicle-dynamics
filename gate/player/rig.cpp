// SPDX-License-Identifier: MIT
// Vehicle assembly adapted from Jolt WheeledVehicleTests.cpp, Copyright
// 2022 Jorrit Rouwe. See Jolt-LICENSE.txt. Only the proxy bodies live here.
#include "rig.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <algorithm>
#include <cmath>
namespace svd {
using namespace JPH;
namespace {
struct Layers final : BroadPhaseLayerInterface,ObjectVsBroadPhaseLayerFilter,ObjectLayerPairFilter {
    uint GetNumBroadPhaseLayers() const override {return 2;}
    BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer layer) const override {return BroadPhaseLayer(uint8(layer));}
    bool ShouldCollide(ObjectLayer a,ObjectLayer b) const override {return a!=b;}
    bool ShouldCollide(ObjectLayer a,BroadPhaseLayer b) const override {return a!=b.GetValue();}
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(BroadPhaseLayer) const override {return "patch";}
#endif
};
struct Runtime {
    Runtime(){
#ifndef JPH_DISABLE_CUSTOM_ALLOCATOR
        RegisterDefaultAllocator();
#endif
        Factory::sInstance=new Factory;
        RegisterTypes();
    }
    ~Runtime(){UnregisterTypes();delete Factory::sInstance;Factory::sInstance=nullptr;}
};
}
struct Rig::Impl {
    Layers layers;
    TempAllocatorImpl temp{4*1024*1024};
    JobSystemSingleThreaded jobs{cMaxPhysicsJobs};
    PhysicsSystem world;
    BodyID ground[4],body;
    Vec3 position[4];
    Ref<VehicleConstraint> vc;
    WheeledVehicleController* driver{};
    float mass,steer=0,braking=0,recovery=1;
    bool first=true;
    explicit Impl(Chassis car):mass(car.mass) {
        world.Init(16,1,64,64,layers,layers,layers);
        auto& bi=world.GetBodyInterface();
        // Approximately 0.53 m above the patches at rest. A 0.73 m proxy
        // tipped onto the outside pair during a recorded powered circle.
        RefConst<Shape> shape=OffsetCenterOfMassShapeSettings(Vec3(0,-.44f,0),
              new BoxShape(Vec3(.87f,.18f,2.1f))).Create().Get();
        BodyCreationSettings chassis(shape,Vec3(0,.97f,0),Quat::sIdentity(),EMotionType::Dynamic,1);
        chassis.mOverrideMassProperties=EOverrideMassProperties::CalculateInertia;
        chassis.mMassPropertiesOverride.mMass=mass;
        chassis.mAllowSleeping=false;
        auto* proxy=bi.CreateBody(chassis);
        body=proxy->GetID();
        bi.AddBody(body,EActivation::Activate);
        VehicleConstraintSettings cfg;
        auto* power=new WheeledVehicleControllerSettings;
        cfg.mController=power;
        power->mEngine.mMaxTorque=640;
        // Jolt combines the tire and surface with a geometric mean.
        // Preserve drive traction and vary only brake / rear slide limits.
        for(int i=0;i<4;i++){
            position[i]=Vec3((i%2?-.5f:.5f)*car.track,0,(i<2?.5f:-.5f)*car.wheelbase);
            BodyCreationSettings pad(new BoxShape(Vec3(.64f,.1f,1.1f)),position[i]-Vec3(0,.1f,0),
                                     Quat::sIdentity(),EMotionType::Static,0);
            pad.mFriction=1;
            ground[i]=bi.CreateAndAddBody(pad,EActivation::DontActivate);
            auto* wh=new WheelSettingsWV;
            wh->mPosition=position[i]+Vec3(0,-.18f,0);
            wh->mRadius=.36f;wh->mWidth=.25f;
            wh->mSuspensionMinLength=.26f;wh->mSuspensionMaxLength=.54f;
            wh->mSuspensionSpring={ESpringMode::FrequencyAndDamping,2.05f,.76f};
            wh->mMaxSteerAngle=i<2?.716f:0;
            wh->mMaxBrakeTorque=i<2?3000:1900;
            wh->mMaxHandBrakeTorque=i<2?0:3900;
            cfg.mWheels.push_back(wh);
        }
        for(int n=0;n<2;n++){
            VehicleDifferentialSettings diff;
            diff.mLeftWheel=2*n;diff.mRightWheel=2*n+1;
            diff.mEngineTorqueRatio=n?.59f:.41f;
            power->mDifferentials.push_back(diff);
            VehicleAntiRollBar bar;
            bar.mLeftWheel=2*n;bar.mRightWheel=2*n+1;bar.mStiffness=n?28000:23500;
            cfg.mAntiRollBars.push_back(bar);
        }
        power->mDifferentialLimitedSlipRatio=2.8f;
        vc=new VehicleConstraint(*proxy,cfg);
        vc->SetVehicleCollisionTester(new VehicleCollisionTesterCastSphere(1,.11f));
        vc->SetCombineFriction([this](uint wheel,float& longitudinal,float& lateral,
                                      const Body& groundBody,const SubShapeID&){
            const float mu=groundBody.GetFriction();
            longitudinal=std::sqrt(mu*longitudinal)*(1+.10f*braking);
            lateral=std::sqrt(mu*lateral)*(wheel>=2?recovery:1.f);
        });
        world.AddConstraint(vc);world.AddStepListener(vc);
        driver=static_cast<WheeledVehicleController*>(vc->GetController());
    }
    ~Impl(){
        world.RemoveStepListener(vc);world.RemoveConstraint(vc);
        auto& bi=world.GetBodyInterface();
        bi.RemoveBody(body);bi.DestroyBody(body);
        for(auto id:ground){bi.RemoveBody(id);bi.DestroyBody(id);}
    }
    Forces step(Motion m,Input input,const Heights& heights) {
        if(!(m.dt>0 && m.dt<=.075f && std::abs(m.u)<65 && std::abs(m.v)<25 && std::abs(m.yaw)<5))return {};
        auto& bi=world.GetBodyInterface();
        unsigned available=0;
        float mean=0;
        for(float h:heights) if(std::abs(h)<1.4f){++available;mean+=h;}
        if(available<2)return {};
        mean/=available;
        for(int i=0;i<4;i++){
            float h=std::abs(heights[i])<1.4f?std::clamp(heights[i]-mean,-.16f,.16f):-2.f;
            bi.SetPosition(ground[i],position[i]+Vec3(0,h-.1f,0),EActivation::DontActivate);
        }
        if(first){
            for(auto* wheel:vc->GetWheels())wheel->SetAngularVelocity(m.u/.36f);
            first=false;
        }
        Forces result;
        int count=std::max(1,int(std::ceil(m.dt*100)));
        const float dt=m.dt/count;
        for(int j=0;j<count;j++){
            // Jolt +Z forward, +X left. Rebase the local test body on the
            // host observation. Only heave, pitch, roll and wheel states persist.
            Vec3 pos=bi.GetPosition(body),vel=bi.GetLinearVelocity(body),w=bi.GetAngularVelocity(body);
            auto q=bi.GetRotation(body);
            Vec3 forward=q*Vec3::sAxisZ();
            if(!(pos.GetY()>.56f && pos.GetY()<1.5f && (q*Vec3::sAxisY()).GetY()>.85f))return {};
            q=Quat::sRotation(Vec3::sAxisY(),-std::atan2(forward.GetX(),forward.GetZ()))*q;
            bi.SetPositionAndRotation(body,Vec3(0,pos.GetY(),0),q,EActivation::Activate);
            bi.SetLinearAndAngularVelocity(body,Vec3(m.v,vel.GetY(),m.u),Vec3(w.GetX(),m.yaw,w.GetZ()));
            braking=input.brake;
            const bool slide=input.hand && m.u>3;
            recovery+=((slide?.47f:1.f)-recovery)*(1-std::exp(-dt/(slide?.08f:.34f)));
            steer+=(input.steer-steer)*(1-std::exp(-dt/(.048f+.0019f*std::abs(m.u))));
            driver->SetDriverInput(input.accelerator,-steer/(1+.0064f*m.u*m.u),input.brake,input.hand?1.f:0.f);
            if(world.Update(dt,1,&temp,&jobs)!=EPhysicsUpdateError::None)return {};
            result.contacts=0;
            for(int i=0;i<4;i++){
                const Wheel* wh=vc->GetWheel(i);
                auto& out=result.tire[i];
                out.length=wh->GetSuspensionLength();
                out.omega=wh->GetAngularVelocity();
                if(!wh->HasContact())continue;
                ++result.contacts;
                out.load+=wh->GetSuspensionLambda()/m.dt;
                const auto impulse=wh->GetContactLongitudinal()*wh->GetLongitudinalLambda()
                                  +wh->GetContactLateral()*wh->GetLateralLambda();
                out.acceleration.x+=impulse.GetZ()/(mass*m.dt);
                out.acceleration.y+=impulse.GetX()/(mass*m.dt);
            }
        }
        result.gear=float(driver->GetTransmission().GetCurrentGear());
        result.rpm=driver->GetEngine().GetCurrentRPM();
        float total=0;
        for(const auto& t:result.tire)total+=std::hypot(t.acceleration.x,t.acceleration.y);
        result.valid=total<19 && result.contacts>=2;
        return result;
    }
};
Rig::Rig(const Chassis& c){static Runtime runtime;sim=std::make_unique<Impl>(c);}
Rig::~Rig()=default;
Forces Rig::advance(Motion m,Input i,const Heights& h){return sim->step(m,i,h);}
}
