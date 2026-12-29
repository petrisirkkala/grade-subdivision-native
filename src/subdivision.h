#pragma once

#include <cmath>
#include <cstdint>
#include <numeric>
#include <optional>

namespace subdivision {

// This is our own value type, not a mapped representation of the game's memory.
// Keeping it independent of the loader makes the geometry testable outside the game.
struct Stick {
    std::uint32_t id;
    int area;
    double x;
    double z;
    double grade; // Target elevation, independent of the current terrain elevation.
};

// A proposal for a new stick. The game must allocate its own ID when inserting it.
struct Candidate {
    int area;
    double x;
    double z;
    double grade;
};

// This is a conservative prototype threshold in game coordinate units.
// Actual placement limits must be validated against the game's rules.
inline constexpr double minimumEndpointDistance = 0.02;

// std::optional expresses a result that may be absent without requiring a sentinel ID
// or throwing an exception. This function is pure: it never changes the endpoints.
inline std::optional<Candidate> midpoint(const Stick& a, const Stick& b) {
    // Reject invalid or incompatible endpoints before doing any arithmetic.
    // Area membership is necessary; the caller must also establish adjacency.
    if (a.id == b.id || a.area != b.area || a.area < 0 ||
        !std::isfinite(a.x) || !std::isfinite(a.z) || !std::isfinite(a.grade) ||
        !std::isfinite(b.x) || !std::isfinite(b.z) || !std::isfinite(b.grade) ||
        std::hypot(b.x - a.x, b.z - a.z) < minimumEndpointDistance) {
        return std::nullopt;
    }

    // Linear interpolation at t = 0.5 preserves a straight grade segment.
    // C++20 std::midpoint avoids overflow when averaging two finite values.
    return Candidate{
        a.area,
        std::midpoint(a.x, b.x),
        std::midpoint(a.z, b.z),
        std::midpoint(a.grade, b.grade)
    };
}

} // namespace subdivision
