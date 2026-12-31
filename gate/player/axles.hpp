// SPDX-License-Identifier: MIT
#pragma once
#include <memory>
namespace svd {
enum class Vehicle { Hoon, Hella, Shion, Caliburn, Mackinaw };
struct Chassis {
    Vehicle vehicle=Vehicle::Hoon;
    float mass=1800, wheelbase=2.70f, track=1.65f, comY=0, comZ=0;
};
// SI, body x forward and y left. Positive yaw left. Controls are normalized.
struct Motion { float u,v,yaw,dt; };
struct Input { float steer, accelerator, brake; bool hand; };
struct Pair { float x,y; };
struct Output {
    Pair front{},rear{}; // accelerations. Multiply by actual mass and dt for impulses
    float steer=0,gas=0,brake=0,gear=0,grip=1,rpm=0,torque=0,slip=0;
    float frontArm=0,rearArm=0;
};
class Dynamics {
    struct Model;
    std::unique_ptr<Model> model;
public:
    Dynamics();
    ~Dynamics();
    void reset(Chassis);
    void agility(unsigned level); // 0 classic, 1 street, 2 sport
    void practice(unsigned mode, float grip=0, float rate=0, float duration=0);
    Output step(Motion, Input);
};
}
