// SPDX-License-Identifier: MIT
// Optional offline C ABI. Dynamics creates the same axle forces as the DLL.
// The caller owns the chassis integration and supplies SI body observations.
#include "../gate/player/axles.hpp"
#include <cmath>
extern "C" {
void *svd_new(unsigned profile) {
    if(profile>2)return nullptr;
    auto* model=new svd::Dynamics;
    model->practice(4);
    model->agility(profile);
    model->reset({});
    return model;
}
void svd_delete(svd::Dynamics* model) { delete model; }
int svd_step(svd::Dynamics* model,float u,float v,float yaw,float dt,
             float steering,float gas,float brake,int hand,float *values) {
    if (!model || !values || (hand!=0 && hand!=1)) return 0;
    const auto frame=model->step({u,v,yaw,dt},{steering,gas,brake,bool(hand)});
    if(!frame.frontArm)return 0;
    values[0]=frame.front.x+frame.rear.x;
    values[1]=frame.front.y+frame.rear.y;
    values[2]=frame.frontArm*frame.front.y+frame.rearArm*frame.rear.y;
    return std::isfinite(values[0]+values[1]+values[2]);
}
}
