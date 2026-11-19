#include <agents/basic_agent.h>
#include <agents/components.h>
entt::entity create_agent(entt::registry &registry, const AgentProfile &profile, double dt) {
    validateAgentProfile(profile,dt);
    auto e=registry.create();
    registry.emplace<position>(e);
    registry.emplace<velocity>(e);
    registry.emplace<Soldier>(e);
    registry.emplace<Observation>(e);
    registry.emplace<Intent>(e);
    registry.emplace<AgentProfile>(e,profile);
    if(profile.melee) registry.emplace<MeleeWeapon>(e,*profile.melee);
    if(profile.ranged) {
        registry.emplace<RangedWeapon>(e,*profile.ranged);
        registry.emplace<RangedState>(e,profile.ranged->ammunition,0.);
    }
    if(profile.mounted) registry.emplace<Mounted>(e,*profile.mounted);
    auto &soldier=registry.get<Soldier>(e);
    soldier.id=entt::to_integral(e);
    soldier.health=profile.attributes.endurance;
    soldier.radius=profile.attributes.radius;
    soldier.morale=profile.attributes.initialMorale;
    return e;
}

entt::entity basic_agent(entt::registry &registry) { return create_agent(registry,AgentProfile{}); }
