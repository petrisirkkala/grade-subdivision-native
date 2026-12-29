#pragma once
#include <cmath>
#include <cstdint>
#include <optional>

namespace grade {
struct Cell { unsigned x, z; };
inline std::optional<Cell> locate(float x, float z, float pitch, int x0, int z0,
                                  int width, int depth) {
    if (!(pitch>0 && pitch<=100) || width<1 || depth<1 ||
        width>65536 || depth>65536) return {};
    const double i=std::floor(double(x/pitch))-x0;
    const double j=std::floor(double(z/pitch))-z0;
    if (!(i>=0 && i<width && j>=0 && j<depth)) return {};
    return Cell{unsigned(i),unsigned(j)};
}

struct Layer { float bottom, reserved[3], thickness[4]; };
static_assert(sizeof(Layer)==32);
inline bool includeLayer(float& height, const Layer& layer) {
    bool present=false;
    for (float v:layer.thickness) {
        if (!std::isfinite(v)) return false;
        if (v>0) present=true;
    }
    if (!present) return true;
    float surface=layer.bottom;
    for(float v:layer.thickness) surface+=v;
    if(!std::isfinite(surface)) return false;
    if(surface>height) height=surface;
    return true;
}

struct Placement {float base,mark; int steps;};
inline std::optional<Placement> planHeight(float ground, float step, float left, float right) {
    if (!(step>0 && step<=1) || !std::isfinite(ground)) return {};
    const double baseUnits=std::round(double(ground)/step);
    // Work in whole grade units to avoid float drift at half-step ties.
    const double a=std::round(double(left)/step), b=std::round(double(right)/step);
    if (!(std::abs(a*step-left)<0.0001 && std::abs(b*step-right)<0.0001)) return {};
    const double target=std::floor((a+b)*0.5+0.5);
    if (!(std::abs(target-baseUnits)<=100000)) return {};
    const int steps=int(target-baseUnits);
    const float base=float(baseUnits*step);
    return Placement{base,std::fma(float(steps),step,base),steps};
}
}
