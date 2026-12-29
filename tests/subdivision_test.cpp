#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include "subdivision.h"

int main() {
    using namespace subdivision;

    // A sloping segment with a negative target elevation exercises all three axes.
    const Stick a{1, 7, 0, -2, -5};
    const Stick b{2, 7, 10, 2, -1};
    const auto c = midpoint(a, b);

    assert(c);
    assert(c->area == 7 && c->x == 5 && c->z == 0 && c->grade == -3);

    // Reversing the endpoints must produce the same midpoint.
    const auto reversed = midpoint(b, a);
    assert(reversed && reversed->grade == c->grade && reversed->x == c->x && reversed->z == c->z);

    // Identical IDs, different areas, too-short segments and invalid input.
    assert(!midpoint(a, a));
    assert(!midpoint(a, Stick{2, 8, 10, 2, -1}));
    assert(!midpoint(a, Stick{2, 7, 0.001, -2, -1}));
    assert(!midpoint(a, Stick{2, 7, 10, 2, std::numeric_limits<double>::quiet_NaN()}));
    assert(!midpoint(a, Stick{2, 7, 10, std::numeric_limits<double>::infinity(), -1}));
    assert(!midpoint(Stick{1, -1, 0, 0, 0}, Stick{2, -1, 10, 0, 0}));

    // The prototype threshold is inclusive at the minimum distance.
    assert(midpoint(Stick{1, 0, 0, 0, 0}, Stick{2, 0, minimumEndpointDistance, 0, 0}));

    // A naive (a + b) / 2 would overflow for these equal, finite grade values.
    const double limit = std::numeric_limits<double>::max();
    const auto extreme = midpoint(Stick{1, 7, 0, 0, limit}, Stick{2, 7, 10, 0, limit});
    assert(extreme && extreme->grade == limit);

    std::puts("PASS: midpoint geometry, validation and numerical edge cases");
}
