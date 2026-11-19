#include <agents/basic_agent.h>
#include <command/basic_commander.h>
#include <stdexcept>
#include <iostream>

void require(bool condition,const char *message) {
    if(!condition) throw std::runtime_error(message);
}
int main() {
    try {
        entt::registry world;
        AgentProfile archer;
        archer.name="mounted_archer";
        archer.attributes.radius=.6;
        archer.attributes.speed=4;
        archer.attributes.perception=30;
        archer.melee.reset();
        archer.ranged=RangedWeapon{};
        archer.mounted=Mounted{};
        Unit unit;
        unit.id=7; unit.side=2; unit.count=3; unit.columns=3;
        unit.spacing=1.5; unit.anchor={20,30};
        auto commander=create_unit(world,unit,archer);
        const auto &members=world.get<Unit>(commander).members;
        require(members.size()==3,"Unit must own its agents");
        require(!world.all_of<Soldier>(commander),"Unit is not an additional soldier");
        for(auto e:members) {
            require(world.all_of<RangedWeapon,RangedState,Mounted>(e),"Capabilities must compose");
            require(!world.all_of<MeleeWeapon>(e),"Removed capability must be absent");
            require(world.get<relationToCommander>(e).parent==commander,"Parent link mismatch");
            require(world.get<Soldier>(e).unit==7 && world.get<Soldier>(e).side==2,"Unit ownership mismatch");
        }
        auto first=members[0],second=members[1];
        world.get<RangedState>(first).ammunition--;
        require(world.get<RangedState>(second).ammunition==20,"Runtime ammunition must be independent");
        require(archer.ranged->ammunition==20,"Profile must not be consumed during combat");
        auto infantry=basic_agent(world);
        require(world.all_of<MeleeWeapon>(infantry) && !world.any_of<Mounted,RangedWeapon>(infantry),"Legacy factory compatibility");
        auto invalid=archer; invalid.attributes.speed=100;
        bool rejected=false;
        try { create_agent(world,invalid); } catch(const std::runtime_error &) { rejected=true; }
        require(rejected,"C++ API must validate movement safety");
        rejected=false;
        try { assign(world,first,commander); } catch(const std::runtime_error &) { rejected=true; }
        require(rejected && world.get<Unit>(commander).members.size()==3,"Double assignment must be rejected");
    } catch(const std::exception &e) { std::cerr<<e.what()<<'\n'; return 1; }
}
