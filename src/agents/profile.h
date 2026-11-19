#pragma once
#include <optional>
#include <string>

struct Profile {
    double endurance{1}, casualtyShockRadius{3};
    double radius{0.3}, speed{1.2}, turnRate{2}, perception{12};
    double range{1.15}, attackInterval{1.5}, hitProbability{0.12}, attackArc{2.1};
    double initialMorale{0.85}, panicThreshold{0.25}, rallyThreshold{0.55}, rallyTime{8};
    double fatigueMove{0.008}, fatigueFight{0.015}, fatigueRecover{0.012};
    double moraleRecover{0.012}, casualtyShock{0.12}, flankStress{0.055};
    double fleeingStress{0.06}, fatigueStress{0.012}, supportRecovery{0.006};
};

// Capabilities are independent: e.g. a mounted archer has all three.
struct MeleeWeapon {
    // Damage defaults preserve legacy single-hit scenarios.
    double range{1.15}, interval{1.5}, hitProbability{0.12}, arc{2.1};
    double damage{1};
};
struct RangedWeapon {
    double minRange{2}, range{25}, preferredRange{18};
    double interval{3}, hitProbability{0.15}, arc{2.1};
    int ammunition{20};
    double damage{1}, blastRadius{}, scatter{};
    bool caracole{false};
    bool keepDistance{true}; // Skirmish retreat during Engage; false keeps the firing position.
};
struct Mounted {
    double acceleration{2}, chargeMinSpeed{2.5}, chargeHitBonus{0.2};
};
struct AgentProfile {
    std::string name{"default"};
    Profile attributes;
    std::optional<MeleeWeapon> melee{MeleeWeapon{}};
    std::optional<RangedWeapon> ranged;
    std::optional<Mounted> mounted;
};
// Runtime states are separate from immutable profile definitions.
struct RangedState { int ammunition{}; double cooldown{}; };

// Throws on invalid equipment, movement, morale or unsafe integration step.
void validateAgentProfile(const AgentProfile &profile,double dt);
