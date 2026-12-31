// SPDX-License-Identifier: MIT
// Feed measured body motion and *raw* controls through the same forward model.
// A numerical regression check, not a free-running trajectory predictor.
#include "../gate/player/axles.hpp"
#include <sstream>
#include <iostream>
#include <fstream>
#include <cmath>
#include <stdexcept>
#include <vector>
using namespace svd;
using namespace std;
vector<string> fields(const string& row) {
    stringstream ss(row);vector<string> result;string s;
    while(getline(ss,s,',')) result.push_back(s);
    return result;
}
int main(int argc,char** argv) {
    // The historical comparison files have no calibration field. Keep
    // their default, and explicitly select the road/deck model for 0.3.
    const string profile=argc>1 ? argv[1]:"";
    const bool preview=profile=="--preview" || profile=="--street" || profile=="--sport";
    if(preview) {++argv; --argc;}
    if(argc<3) return 2;
    for(int n=2;n<argc;n++) {
        ifstream config(argv[1]),csv(argv[n]);
        string row,name;
        Dynamics model;
        if(preview) {
            model.practice(4);
            model.agility(profile=="--street" ? 1 : profile=="--sport" ? 2 : 0);
        }
        Chassis chassis{};
        int count=0,resets=0;
        double previous=0;
        double err=0,peak=0;
        while(getline(csv,row)) {
            auto c=fields(row);
            if(c.size()!=35) return 3;
            if (name.empty()) {
                name=c[2];
                const string names[]={"Hoon","Hella","Shion","Caliburn","Mackinaw"};
                int i=0;
                while(i<5 && names[i]!=name) ++i;
                if(i==5) return 4;
                bool ok=false;
                while(getline(config,row)) {
                    auto a=fields(row);
                    if(a.at(0)!=name) continue;
                    chassis={Vehicle(i),stof(a[1]),stof(a[4])-stof(a[5]),stof(a[3]),stof(a[6]),stof(a[7])};
                    model.reset(chassis);
                    ok=true;
                    break;
                }
                if(!ok) return 5;
            }
            if(c[2]!=name) return 6;
            // The live bridge drops ownership on a long frame. Use elapsed
            // sample time here, not dt (the bridge caps dt at 75 ms).
            const double now=stod(c[0]);
            if(count && now<=previous) return 9;
            if(count && now-previous>.150) {
                model.reset(chassis);
                ++resets;
            }
            previous=now;
            auto a=model.step({stof(c[3]),stof(c[4]),stof(c[5]),stof(c[1])},
                              {stof(c[6]),stof(c[7]),stof(c[8]),stof(c[9])>0});
            int col=22;
            for(float v:{a.front.x,a.front.y,a.rear.x,a.rear.y}){
                double d=abs(v-stod(c[col++]));
                if(!isfinite(d))return 7;
                err+=d;peak=max(peak,d);
            }
            count++;
        }
        if(!count) return 8;
        cout<<argv[n]<<","<<count<<","<<err/(4*count)<<","<<peak<<","<<resets<<"\n";
    }
}
