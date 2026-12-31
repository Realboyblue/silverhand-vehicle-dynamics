// SPDX-License-Identifier: MIT
// Replay measured chassis velocity, controls and heights. This tests local wheel
// contact stability. It cannot predict a different driven trajectory.
#include "../gate/player/rig.hpp"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <vector>
int main() {
    using namespace svd;
    Chassis car{};
    car.track=1.72007f;
    std::unique_ptr<Rig> rig;
    int frames=0,invalid=0,lift=0;
    float maxLoad=0;
    Motion m;Input i;Heights h;
    int hand;
    while(scanf("%f%f%f%f%f%f%f%d%f%f%f%f",&m.u,&m.v,&m.yaw,&m.dt,&i.steer,
                &i.accelerator,&i.brake,&hand,&h[0],&h[1],&h[2],&h[3])==12){
        i.hand=hand!=0;
        if(!rig)rig=std::make_unique<Rig>(car);
        auto result=rig->advance(m,i,h);
        ++frames;
        if(!result.valid){++invalid;rig.reset();continue;}
        if(result.contacts<4)++lift;
        for(auto& tire:result.tire)maxLoad=std::max(maxLoad,tire.load);
    }
    printf("%d %d %d %.0f\n",frames,invalid,lift,maxLoad);
    return frames?0:1;
}
