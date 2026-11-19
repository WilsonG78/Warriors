#pragma once
#include <entt/entt.hpp>
#include <agents/profile.h>
entt::entity basic_agent(entt::registry &registry);

// Creates a level-1 agent from independent equipment/movement capabilities.
entt::entity create_agent(entt::registry &registry, const AgentProfile &profile, double dt=0.1);
