// SPDX-License-Identifier: MIT
#include "../gate/player/rig.hpp"
#include <cstdio>
#include <cmath>
#include <chrono>
#include <future>
#include <vector>
using namespace svd;
static int trial(bool show) {
    Rig sim(Chassis{});
    int good=0;
    for(int i=0;i<400;i++){
        float speed=i<60?0:8;
        Heights h{};
        if(i>=300 && i<315)h[0]=.075f;
        if(i>=370)h[1]=9;
        auto r=sim.advance({speed,0,0,.02f},{i>=120&&i<200?1.f:0.f,i>=40&&i<200?1.f:0.f,i>=200&&i<250?1.f:0.f,false},h);
        float fx=0,fy=0;
        for(auto t:r.tire){fx+=t.acceleration.x;fy+=t.acceleration.y;}
        if(show && (i%40==0||i==301||i==373))printf("%d %d %.2f %.2f rpm %.0f load %.1f %.1f length %.3f omega %.1f\n",i,r.contacts,fx,fy,r.rpm,r.tire[0].load,r.tire[1].load,r.tire[0].length,r.tire[0].omega);
        if(r.valid && r.contacts==(i>=370?3:4))good++;
    }
    return good;
}
int main(){
    int n=trial(true);printf("valid %d\n",n);
    if(n!=400)return 1;
    for(int cores:{1,4,8,16,24,32}){
        auto start=std::chrono::steady_clock::now();
        std::vector<std::future<int>> jobs;
        for(int k=0;k<cores;k++) jobs.emplace_back(std::async(std::launch::async,[k,cores]{
            int total=0;
            for(int l=k;l<96;l+=cores)total+=trial(false);
            return total;
        }));
        int good=0;
        for(auto& job:jobs)good+=job.get();
        double dt=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        printf("%d threads %.3f s  %.0f steps/s  %d valid\n",cores,dt,38400/dt,good);
        if(good!=n*96)return 2;
    }
}
