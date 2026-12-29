#pragma once
#include <cstddef>
#include <cstdint>

namespace grade {
constexpr unsigned limit=256;
struct Triangle { unsigned vertex[3]; };
struct Side { unsigned face, side; };
struct Edge { unsigned a,b; };
static_assert(sizeof(Triangle)==12 && sizeof(Side)==8);

// Indices are local to the current stick array. Never treat a sorted ID list
// as road order, or a diagonal of the pad triangulation as a boundary edge.
inline bool roadEdges(unsigned count, const unsigned* order, unsigned length, Edge* out) {
    if(count<2 || count>limit || length!=count || !order || !out) return false;
    bool seen[limit]{};
    for(unsigned i=0;i<length;++i) {
        if(order[i]>=count || seen[order[i]]) return false;
        seen[order[i]]=true;
        if(i) out[i-1]={order[i-1],order[i]};
    }
    return true;
}

inline bool padEdges(unsigned count, const Triangle* faces, unsigned n,
                     const Side* ring, unsigned length, Edge* out) {
    if(count<3 || count>limit || !faces || !n || n>2*count ||
       !ring || length<3 || length>count || !out) return false;
    // One bit per directed triangle side. Opposite directions cancel
    // in the boundary count. Repeated directions indicate invalid geometry.
    std::uint64_t used[limit][limit/64]{};
    auto has=[&](unsigned a,unsigned b) {return (used[a][b/64]>>(b%64)) & 1ULL;};
    unsigned exposed=0;
    for(unsigned f=0;f<n;++f) {
        const auto& t=faces[f].vertex;
        for(unsigned j=0;j<3;++j) {
            unsigned a=t[j], b=t[(j+1)%3];
            if(a>=count || b>=count || a==b || has(a,b)) return false;
            used[a][b/64]|=1ULL<<(b%64);
            if(has(b,a)) --exposed;
            else ++exposed;
        }
    }
    if(exposed!=length) return false;
    bool seen[limit]{};
    for(unsigned i=0;i<length;++i) {
        auto [face,side]=ring[i];
        if(face>=n || side>=3) return false;
        const auto& t=faces[face].vertex;
        unsigned a=t[side], b=t[(side+1)%3];
        if(seen[a] || has(b,a) || (i && out[i-1].b!=a)) return false;
        seen[a]=true;
        out[i]={a,b};
    }
    return out[length-1].b==out[0].a;
}
}
