#pragma once

#include <cmath>
#include <cstdint>
#include <numeric>
#include <optional>
#include <vector>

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

// Flower Hill, build 8bc760ee0dcf. Live placement must check all groups.
inline constexpr double minimumEndpointDistance = 0.50;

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

enum class Mode { Road, Pad };
struct GradeGroup {
    Mode mode;
    // Ordered road or ordered pad boundary, without a repeated first stick.
    std::vector<Stick> sticks;
    bool closed = false;
};

struct Plan {
    Mode mode;
    std::uint32_t from, to;
    std::size_t insertAt;
    Candidate point;
};

// Use confirmed boundary order only. Neither ID order nor nearest distance
// establishes adjacency. Closing a pad requires an explicit closing edge.
inline std::optional<Plan> plan(const GradeGroup& group, std::uint32_t first,
                                std::uint32_t second) {
    const auto& v = group.sticks;
    if (v.size() < 2 || v.size() >= 256 || first == second ||
        (group.mode != Mode::Road && group.mode != Mode::Pad) ||
        (group.closed && (group.mode != Mode::Pad || v.size() < 3)))
        return std::nullopt;
    std::optional<Plan> result;
    for (std::size_t i = 0; i < v.size(); ++i) {
        const auto& a = v[i];
        if (a.area != v.front().area || !std::isfinite(a.x) ||
            !std::isfinite(a.z) || !std::isfinite(a.grade)) return std::nullopt;
        for (std::size_t j = 0; j < i; ++j)
            if (v[j].id == a.id) return std::nullopt;
        if (i + 1 == v.size() && !group.closed) break;
        const auto& b = v[(i + 1) % v.size()];
        if (!((a.id == first && b.id == second) ||
              (a.id == second && b.id == first))) continue;
        const auto p = midpoint(a, b);
        if (!p) return std::nullopt;
        result = Plan{group.mode, a.id, b.id, i + 1, *p};
    }
    if (!result) return std::nullopt;
    for (const auto& s : v)
        if (std::hypot(s.x - result->point.x, s.z - result->point.z)
            < minimumEndpointDistance) return std::nullopt;
    return result;
}

// Apply only to a local snapshot. The caller supplies a fresh ID.
inline bool subdivide(GradeGroup& group, std::uint32_t first,
                      std::uint32_t second, std::uint32_t id) {
    const auto p = plan(group, first, second);
    if (!p) return false;
    for (const auto& s : group.sticks) if (s.id == id) return false;
    const auto& c = p->point;
    group.sticks.insert(group.sticks.begin() + p->insertAt,
                        Stick{id, c.area, c.x, c.z, c.grade});
    return true;
}

} // namespace subdivision
