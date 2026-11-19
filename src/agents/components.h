#pragma once
#include <agents/profile.h>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include <entt/entt.hpp>

struct position { double x{}, y{}; };
struct velocity { double x{}, y{}; };
inline position operator+(position a, position b) { return {a.x+b.x,a.y+b.y}; }
inline position operator-(position a, position b) { return {a.x-b.x,a.y-b.y}; }
inline position operator*(position a, double k) { return {a.x*k,a.y*k}; }
inline double length(position a) { return std::hypot(a.x,a.y); }
inline double dot(position a, position b) { return a.x*b.x+a.y*b.y; }
inline position normalized(position a) { double n=length(a); return n>1e-9 ? a*(1/n) : position{}; }
inline position front(double angle) { return {std::cos(angle),std::sin(angle)}; }
inline position rotated(position a, double angle) { return {a.x*std::cos(angle)-a.y*std::sin(angle),a.x*std::sin(angle)+a.y*std::cos(angle)}; }
inline double angleDifference(double a, double b) { return std::remainder(a-b,2*std::acos(-1.0)); }

enum class Ability { Active, Disabled, Exited };
enum class Behavior { Hold, March, Fight, Withdraw, Flee };
struct Soldier {
    std::uint32_t id{};
    int unit{}, side{};
    Ability ability{Ability::Active};
    Behavior behavior{Behavior::Hold};
    double orientation{}, radius{0.3}, morale{0.85}, fatigue{};
    double cooldown{}, safeTime{}, health{1};
    bool crossed{};
    int cycleStage{}, completedCycles{};
    double aimOrientation{};
    position slot{};
};
struct Observation {
    std::vector<entt::entity> neighbors;
    entt::entity enemy{entt::null};
    int support{}, fleeing{};
    double flank{};
};
struct Intent { position destination{}; entt::entity target{entt::null}; };
