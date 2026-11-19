#pragma once
#include <functional>
#include <command/components.h>
#include <entt/entt.hpp>
entt::entity basic_commander(entt::registry &registry);
void assign(entt::registry &registry, entt::entity soldier, entt::entity commander);
void create_unit(entt::registry &registry,
    std::function<entt::entity(entt::registry&)> create_commander,
    std::function<entt::entity(entt::registry&)> create_soldier, unsigned count);

// Creates a level-2 unit and its level-1 agents, including formation and membership.
entt::entity create_unit(entt::registry &registry, Unit unit, const AgentProfile &profile, double dt=0.1);
