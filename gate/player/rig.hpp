// SPDX-License-Identifier: MIT
#pragma once
#include "axles.hpp"
#include <array>
namespace svd {
// Front left, front right, rear left, rear right. Relative road heights in m.
// Missing patches have no collision surface. No host handles or poses here.
using Heights=std::array<float,4>;
struct Tire {
    Pair acceleration{};
    float load=0,length=0,omega=0;
};
struct Forces {
    Tire tire[4]{};
    float rpm=0,gear=0;
    unsigned contacts=0;
    bool valid=false;
};
class Rig {
    struct Impl;
    std::unique_ptr<Impl> sim;
public:
    explicit Rig(const Chassis&);
    ~Rig();
    Forces advance(Motion,Input,const Heights&);
};
}
