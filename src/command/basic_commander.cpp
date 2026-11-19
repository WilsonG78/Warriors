#include <entt/entt.hpp>
#include <stdexcept>

#include <command/basic_commander.h>
#include <agents/basic_agent.h>
#include <command/components.h>

/**
 * @brief creates basic commander agent
 * @return created entity
 */
entt::entity basic_commander(entt::registry &registry)
{
    const auto entity = registry.create();
    registry.emplace<Unit>(entity);
    return entity;
}

/**
 * @brief assignes soldier to commander
 * maintains both the parent link and the unit membership list
 */
void assign(entt::registry &registry, entt::entity soldier, entt::entity commander)
{
    if(!registry.valid(soldier) || !registry.valid(commander) || !registry.all_of<Soldier>(soldier) || !registry.all_of<Unit>(commander))
        throw std::runtime_error("Assignment requires a soldier and a unit agent");
    if(registry.all_of<relationToCommander>(soldier))
        throw std::runtime_error("Soldier already belongs to a unit");
    auto &unit=registry.get<Unit>(commander);
    registry.emplace<relationToCommander>(soldier, commander);
    registry.get<Soldier>(soldier).unit=unit.id;
    registry.get<Soldier>(soldier).side=unit.side;
    unit.members.push_back(soldier);
}

/**
 * @brief simple function to create an unit with required relations
 * @param registry registry to which unit will be added
 * @param create_commander function that takes registry and returns entity
 * @param create_soldier function that takes registry and returns entity
 * @param count number of soldier in an unit
 */
void create_unit(entt::registry &registry,
                 std::function<entt::entity(entt::registry&)> create_commander,
                 std::function<entt::entity(entt::registry&)> create_soldier,
                 unsigned int count)
{
    auto commander = create_commander(registry);
    for (auto i = 0u; i < count; i++)
    {
        auto soldier = create_soldier(registry);
        assign(registry, soldier, commander);
    }
}

entt::entity create_unit(entt::registry &registry, Unit unit, const AgentProfile &profile, double dt) {
    validateAgentProfile(profile,dt);
    if(unit.count<=0 || unit.count>10000 || unit.columns<=0 || unit.columns>unit.count ||
       !std::isfinite(unit.spacing) || unit.spacing<=2*profile.attributes.radius || !unit.members.empty())
        throw std::runtime_error("Invalid unit formation");
    for(double value:{unit.anchor.x,unit.anchor.y,unit.rally.x,unit.rally.y,unit.orientation,unit.order.target.x,unit.order.target.y})
        if(!std::isfinite(value)) throw std::runtime_error("Non-finite unit geometry");
    if(profile.ranged && profile.ranged->caracole && profile.mounted && unit.spacing<=4*profile.attributes.radius)
        throw std::runtime_error("Mounted caracole requires spacing greater than four body radii for return lanes");
    unit.profile=profile.name;
    unit.order.recipient=unit.id;
    auto commander=registry.create(); registry.emplace<Unit>(commander,unit);
    for(int i=0;i<unit.count;++i) {
        auto e=create_agent(registry,profile,dt); assign(registry,e,commander);
        auto &soldier=registry.get<Soldier>(e);
        soldier.orientation=unit.orientation;
        soldier.aimOrientation=unit.orientation;
        soldier.slot={-double(i/unit.columns)*unit.spacing,(double(i%unit.columns)-(unit.columns-1)/2.)*unit.spacing};
        registry.get<position>(e)=unit.anchor+rotated(soldier.slot,unit.orientation);
        registry.get<Intent>(e).destination=registry.get<position>(e);
    }
    return commander;
}
