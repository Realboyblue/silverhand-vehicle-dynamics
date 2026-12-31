// SPDX-License-Identifier: MIT
#include <RED4ext/RED4ext.hpp>
#include <RED4ext/Scripting/Natives/Vector4.hpp>
#include "axles.hpp"
#include "rig.hpp"
#include <chrono>
#include <atomic>
#include <cstring>
#include <algorithm>
#include <cmath>

namespace r = RED4ext;
namespace api = r::v1;

// Adapted from Let There Be Flight's DrivingForcesHelper_Apply and FixedUpdate_PostSolve
// (Flight-LICENSE.md). See its SDK vehiclePhysics.hpp and vehicleBaseObject.hpp.
// Compare identity only. Never dereference a saved game object on a later tick.
static void* target;
static void (*nativeDrive)(void*,float);
static std::atomic<uintptr_t> owner{};
static std::atomic<uint64_t> expiry{};
static std::atomic<unsigned> skipped{};
static void* postTarget;
static uintptr_t (*nativePost)(std::byte*,float);
static std::atomic<unsigned> masked{};

static std::atomic<float> lastRack{};

static bool leased(const std::byte* physics) {
    const auto id=owner.load();
    if (!id || !physics || GetTickCount64()>=expiry.load()) return false;
    uintptr_t parent;
    std::memcpy(&parent,physics+0x60,sizeof(parent));
    return parent==id;
}

// Match the scoped driveHelpers suppression in Flight, keeping suspension,
// wheel casts, solver contacts, impulses and the full native post-step.
static uintptr_t post(std::byte* physics,float dt) {
    if (!leased(physics)) return nativePost(physics,dt);
    // WheeledPhysics ends at 0xde0, with 0x28 bytes after driveHelpers.
    constexpr auto helpers=0xde0-0x28-0x10;
    struct List { uintptr_t data; uint32_t capacity,size; };
    static_assert(sizeof(List)==16);
    List array;
    std::memcpy(&array,physics+helpers,sizeof(array));
    if (!array.data || !array.size || array.size>array.capacity || array.capacity>128)
        return nativePost(physics,dt);
    const uint32_t zero=0;
    auto field=physics+helpers+offsetof(List,size);
    std::memcpy(field,&zero,sizeof(zero));
    const auto result=nativePost(physics,dt);
    std::memcpy(field,&array.size,sizeof(array.size));
    ++masked;
    return result;
}

static void drive(void* helper,float dt) {
    if (owner.load() && helper) {
        const std::byte* physics{};
        std::memcpy(&physics,static_cast<std::byte*>(helper)+0x10,sizeof(physics));
        if (leased(physics)) {
            // LTBF WheeledPhysics::turnRate. Save the observed rack value
            // independently of the player action for the authority test.
            float rack=0;
            std::memcpy(&rack,physics+0xf4,4);
            lastRack=rack;
            ++skipped;
            return;
        }
    }
    nativeDrive(helper,dt);
}

// The controller is sampled from the same XInput provider as the game under Proton.
struct Gamepad { DWORD packet; WORD buttons; BYTE lt,rt; SHORT lx,ly,rx,ry; };
static_assert(sizeof(Gamepad)==16);
static r::Vector4 controls() {
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    if (pid!=GetCurrentProcessId()) return {0,0,0,-1};
    using ReadPad=DWORD(WINAPI*)(DWORD,Gamepad*);
    static const auto readPad=[] {
        auto lib=LoadLibraryW(L"xinput1_4.dll");
        return lib?reinterpret_cast<ReadPad>(GetProcAddress(lib,"XInputGetState")):nullptr;
    }();
    Gamepad pad{};
    if (readPad) {
        for (DWORD i=0;i<4;++i) {
            if (readPad(i,&pad)==ERROR_SUCCESS) break;
            pad={};
        }
    }
    const auto trigger=[](BYTE v){return std::max(0,int(v)-12)/243.f;};
    const float x=std::clamp(-pad.lx/32767.f,-1.f,1.f);
    const float fraction=std::max(0.f,std::abs(x)-.13f)/.87f;
    float turn=std::copysign(fraction*(.68f+.32f*fraction),x);
    const bool left=GetAsyncKeyState('A')<0,right=GetAsyncKeyState('D')<0;
    if (left || right) turn=float(left)-float(right);
    return {turn,GetAsyncKeyState('W')<0?1.f:trigger(pad.rt),
            GetAsyncKeyState('S')<0?1.f:trigger(pad.lt),
            (GetAsyncKeyState(VK_SPACE)<0 || (pad.buttons&0x1000))?1.f:0.f};
}

// LTBF vehicleBaseObject and vehiclePhysicsData, build 3.0.88.65183 only.
// Verify the rigid body mass before using the local COM. Never write body state.
static void center(r::IScriptable* car,svd::Chassis& chassis) {
    const std::byte* physics{};
    std::memcpy(&physics,reinterpret_cast<std::byte*>(car)+0x2d8,sizeof(physics));
    if (!physics) return;
    float total=0,xyz[3]{};
    if (!ReadProcessMemory(GetCurrentProcess(),physics+0x1bc,&total,4,nullptr) ||
        !ReadProcessMemory(GetCurrentProcess(),physics+0x1d4,xyz,sizeof(xyz),nullptr)) return;
    if (std::abs(total-chassis.mass)<2 && std::abs(xyz[1])<1 && std::abs(xyz[2])<2) {
        chassis.comY=xyz[1]; chassis.comZ=xyz[2];
    }
}

// Same PhysicsData::angularVelocity used by Flight's GetAngularVelocity.
// Re-read the current object each time. Never retain a physics pointer.
static r::Vector4 spin(r::IScriptable* car, float mass) {
    const std::byte* physics{};
    std::memcpy(&physics,reinterpret_cast<std::byte*>(car)+0x2d8,sizeof(physics));
    if (!physics) return {};
    float total=0,omega=0;
    if (!ReadProcessMemory(GetCurrentProcess(),physics+0x1bc,&total,4,nullptr) ||
        !(std::abs(total-mass)<2) ||
        !ReadProcessMemory(GetCurrentProcess(),physics+0x24+8,&omega,4,nullptr) ||
        !(std::abs(omega)<6)) return {};
    return {omega,0,0,1};
}

static void compute(r::IScriptable* car, r::CStackFrame* frame, void* result, const r::rtti::IType*) {
    r::Vector4 motion, input;
    r::GetParameter(frame, &motion);
    r::GetParameter(frame, &input);
    ++frame->code;
    if (!result) return;
    auto& out=*static_cast<r::Vector4*>(result);
    static thread_local svd::Dynamics model;
    static thread_local svd::Output last{};
    static thread_local svd::Chassis chassis{};
    static thread_local uintptr_t configured=0;
    static thread_local std::unique_ptr<svd::Rig> wheels;
    static thread_local svd::Forces forces;
    static thread_local svd::Heights heights;
    static thread_local bool experiment=false;
    static thread_local float usec=0,rigTime=0;
    static thread_local unsigned fallback=0,ticks=0;
    using Clock=std::chrono::steady_clock;
    const auto id=reinterpret_cast<uintptr_t>(car);
    if (motion.W==-8){out={float(skipped.load()),float(masked.load()),float(owner.load()==id && GetTickCount64()<expiry.load()),lastRack.load()};return;}
    if (motion.W==-9){out={usec,rigTime,float(fallback),float(ticks)};return;}
    if (motion.W==-10 && configured==id){
        heights={input.X,input.Y,input.Z,input.W};out={};return;
    }
    if (motion.W==-11 && configured==id){
        out={float(forces.contacts),forces.gear,forces.rpm,float(forces.valid)};return;
    }
    if ((motion.W==-12 || motion.W==-13) && configured==id && input.X>=0 && input.X<=3){
        auto t=forces.tire[unsigned(input.X)];
        if(motion.W==-12)out={t.acceleration.x,t.acceleration.y,t.load,t.length};
        else out={t.omega,0,0,0};
        return;
    }
    if (motion.W==0) { out=controls();return; }
    if (motion.W==-1) { out={float(skipped.load()),float(masked.load()),last.gear,last.grip};return; }
    if (motion.W==-2) { out={last.steer,last.gas,last.brake,last.torque};return; }
    if (motion.W==-3) { out={last.rpm,last.slip,chassis.comY,chassis.comZ};return; }
    if (motion.W==-4) {
        configured=0;owner.store(0);out={};
        if (!(input.X>=0 && input.X<=4 && input.Y>400 && input.Y<8000 &&
              input.Z>1.5f && input.Z<5 && input.W>1 && input.W<3)) return;
        chassis={svd::Vehicle(int(input.X)),input.Y,input.Z,input.W};
        center(car,chassis);
        configured=id;experiment=false;wheels.reset();forces={};
        out={chassis.wheelbase*.5f,-chassis.wheelbase*.5f,chassis.comY,chassis.comZ};
        return;
    }
    if (motion.W==-7 && configured==id && input.X>=0 && input.X<=5 && std::isfinite(input.Y) &&
        std::isfinite(input.Z) && std::isfinite(input.W)) {
        experiment=input.X==5 && chassis.vehicle==svd::Vehicle::Hoon;
        if(input.X==5 && !experiment){out={};return;}
        if(input.X==4 && !(input.Y==0 || input.Y==1 || input.Y==2)){out={};return;}
        model.agility(input.X==4?unsigned(input.Y):0);
        model.practice(experiment?4:unsigned(input.X),input.Y,input.Z,input.W);out={input.X,0,0,1};return;
    }
    if (motion.W==-6) {out=configured==id?spin(car,chassis.mass):r::Vector4{};return;}
    if (motion.W==-5) {owner.store(0);configured=0;out={};return;}
    if (configured!=id || !(motion.W>0 && motion.W<=.075f)) {out={};return;}
    auto begin=Clock::now();auto now=GetTickCount64();
    if (owner.load()!=id || now>=expiry.load()) {model.reset(chassis);wheels.reset();}
    last=model.step({motion.X,motion.Y,motion.Z,motion.W},{input.X,input.Y,input.Z,input.W>.5f});
    auto split=Clock::now();
    forces={};
    if(experiment && last.frontArm>0){
        if(!wheels)wheels=std::make_unique<svd::Rig>(chassis);
        forces=wheels->advance({motion.X,motion.Y,motion.Z,motion.W},{input.X,last.gas,last.brake,input.W>.5f},heights);
        if(!forces.valid){++fallback;wheels.reset();}
    }
    auto end=Clock::now();
    usec=std::chrono::duration<float,std::micro>(split-begin).count();
    rigTime=std::chrono::duration<float,std::micro>(end-split).count();
    ++ticks;
    if (last.frontArm>0) {owner.store(id);expiry.store(now+180);}
    out={last.front.x,last.front.y,last.rear.x,last.rear.y};
}
static void install() {
    auto cls=r::CRTTISystem::Get()->GetClass("vehicleBaseObject");
    if (!cls || cls->GetFunction("SilverhandDynamics")) return;
    auto f=r::CClassFunction::Create(cls,"SilverhandDynamics","SilverhandDynamics",&compute);
    if (!f) return;
    f->flags.isNative=true;
    if (f->AddParam("Vector4","motion") && f->AddParam("Vector4","input") &&
        f->SetReturnType("Vector4")) cls->RegisterFunction(f);
}

#define EXPORT extern "C" __declspec(dllexport)
EXPORT uint32_t Supports() {return RED4EXT_API_VERSION_1;}
EXPORT void Query(api::PluginInfo* info) {
    *info={{RED4EXT_VER_MAJOR,RED4EXT_VER_MINOR,RED4EXT_VER_PATCH,{}},
        L"SilverhandDynamics",L"Silverhand",{0,5,0,{}},{3,0,88,65183}};
}
EXPORT bool Main(api::PluginHandle handle, api::EMainReason reason, const api::Sdk* sdk) {
    if (reason==api::EMainReason::Load) {
        target=reinterpret_cast<void*>(r::UniversalRelocBase::Resolve(1989218322));
        postTarget=reinterpret_cast<void*>(r::UniversalRelocBase::Resolve(3281786499));
        if (!target || !sdk->hooking->Attach(handle,target,reinterpret_cast<void*>(&drive),
                                            reinterpret_cast<void**>(&nativeDrive))) return false;
        if (!postTarget || !sdk->hooking->Attach(handle,postTarget,reinterpret_cast<void*>(&post),
                                                 reinterpret_cast<void**>(&nativePost))) {
            sdk->hooking->Detach(handle,target);
            nativeDrive=nullptr;
            return false;
        }
        r::CRTTISystem::Get()->AddPostRegisterCallback(install);
    } else if (reason==api::EMainReason::Unload && nativeDrive) {
        owner.store(0);
        sdk->hooking->Detach(handle,postTarget);
        sdk->hooking->Detach(handle,target);
    }
    return true;
}
