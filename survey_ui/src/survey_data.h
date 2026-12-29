#pragma once
#include "grade_height.h"
#include "topology.h"
#include <cstdint>
#include <numeric>

namespace grade {
struct Row {float x,z,mark,base; int steps; unsigned id;};
struct Candidate {
    Edge pair;
    float x,z,ground;
    Placement placement;
    const char* error;
};
struct Group {
    unsigned count, length, next;
    bool road;
    Row rows[limit];
    float ground[limit];
    bool hasGround[limit];
    Candidate candidates[limit];
};
struct Survey {
    uintptr_t site;
    int revision;
    float spacing,step;
    Group groups[8];
};

inline bool validRow(const Row& r,float step) {
    return r.id && std::abs(r.x)<100000 && std::abs(r.z)<100000 &&
        std::abs(r.base)<100000 && std::abs(r.mark)<100000 &&
        std::abs(double(r.base)+double(r.steps)*step-r.mark)<.0001;
}

inline const char* check(const Survey& world,const Group& group, Candidate& c) {
    if(group.count>=limit || group.next==0xffffffffu) return "Group full";
    for(const auto& g:world.groups)
        for(unsigned j=0;j<g.count;++j) {
            const Row& r=g.rows[j];
            if(std::hypot(double(r.x)-c.x,double(r.z)-c.z)<world.spacing)
                return "Too close to another stick";
        }
    const auto& a=group.rows[c.pair.a];
    const auto& b=group.rows[c.pair.b];
    const auto p=planHeight(c.ground,world.step,a.mark,b.mark);
    if(!p) return "Height outside the supported grid";
    c.placement=*p;
    return nullptr;
}

inline bool nearest(const Survey& world,double x,double z,int& group,int& edge) {
    double best=1e30;
    for(int gi=0;gi<8;++gi) {
        const auto& g=world.groups[gi];
        for(unsigned j=0;j<g.length;++j) {
            const auto& c=g.candidates[j];
            double d=std::hypot(x-c.x,z-c.z);
            if(d<best) { best=d; group=gi; edge=int(j); }
        }
    }
    return best<1e30;
}
}
