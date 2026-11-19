#pragma once
#include <agents/components.h>
#include <string>

enum class OrderType { Hold, MoveTo, Engage, Withdraw };
struct Order {
    OrderType type{OrderType::Hold};
    position target{};
    double issued{}, delivery{};
    int issuer{-1}, recipient{};
    std::string trigger{"time"};
};
struct UnitSummary {
    int active{}, disabled{}, exited{}, fleeing{};
    double morale{}, fatigue{}, formationError{};
    position center{};
};
struct Unit {
    int id{}, side{}, count{}, columns{};
    std::string name;
    std::string profile{"default"};
    position anchor{}, rally{};
    double orientation{}, spacing{};
    Order order{};
    // Level 2 agent owns its soldiers; soldiers retain a link to this entity.
    std::vector<entt::entity> members;
    UnitSummary summary{}, report{};
    double nextReport{}, breakTime{-1};
    double reportTime{-1};
};
struct relationToCommander { entt::entity parent; };
