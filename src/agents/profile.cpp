#include <agents/profile.h>
#include <cmath>
#include <stdexcept>
namespace {
void require(bool valid,const std::string &message) { if(!valid) throw std::runtime_error(message); }
}
void validateAgentProfile(const AgentProfile &agent,double dt) {
    require(!agent.name.empty() && agent.name.find_first_of(",\r\n\"")==std::string::npos,"Invalid profile identifier");
    require(std::isfinite(dt) && dt>0,"Invalid profile time step");
    const auto &p=agent.attributes;
    require(std::isfinite(p.endurance) && p.endurance>0 && std::isfinite(p.casualtyShockRadius) && p.casualtyShockRadius>0,"Invalid endurance");
    for(double value:{p.radius,p.speed,p.turnRate,p.perception,p.initialMorale,p.panicThreshold,p.rallyThreshold,p.rallyTime,
        p.fatigueMove,p.fatigueFight,p.fatigueRecover,p.moraleRecover,p.casualtyShock,p.flankStress,p.fleeingStress,p.fatigueStress,p.supportRecovery})
        require(std::isfinite(value),"Non-finite profile attribute");
    require(p.radius>0 && p.speed>0 && p.turnRate>0 && p.perception>0,"Invalid body, movement or perception: "+agent.name);
    require(p.speed*dt<=p.radius,"Step too large for profile speed and radius: "+agent.name);
    require(p.panicThreshold>=0 && p.rallyThreshold>p.panicThreshold && p.rallyThreshold<=1 && p.initialMorale>=0 && p.initialMorale<=1 && p.rallyTime>=0,"Invalid morale thresholds");
    for(double v:{p.fatigueMove,p.fatigueFight,p.fatigueRecover,p.moraleRecover,p.casualtyShock,p.flankStress,p.fleeingStress,p.fatigueStress,p.supportRecovery}) require(v>=0,"Negative rate");
    auto weapon=[&](double range,double interval,double probability,double arc) {
        require(std::isfinite(range) && std::isfinite(interval) && std::isfinite(probability) && std::isfinite(arc) && range>0 && range<=p.perception && interval>=dt && probability>=0 && probability<=1 && arc>0 && arc<=2*std::acos(-1.),"Invalid weapon: "+agent.name);
    };
    if(agent.melee) {
        const auto &m=*agent.melee; require(std::isfinite(m.damage) && m.damage>0,"Invalid melee damage"); weapon(m.range,m.interval,m.hitProbability,m.arc);
        require(m.range>=2*p.radius,"Melee range smaller than body diameter: "+agent.name);
    }
    if(agent.ranged) {
        const auto &r=*agent.ranged; require(std::isfinite(r.blastRadius) && r.blastRadius>=0 && std::isfinite(r.scatter) && r.scatter>=0,"Invalid blast geometry"); require(std::isfinite(r.damage) && r.damage>0,"Invalid ranged damage"); weapon(r.range,r.interval,r.hitProbability,r.arc);
        require(std::isfinite(r.minRange) && std::isfinite(r.preferredRange) && r.preferredRange>0 && r.minRange>=0 && r.minRange<r.range && r.preferredRange>=r.minRange && r.preferredRange<=r.range && r.ammunition>=0,"Invalid ranged weapon: "+agent.name);
    }
    if(agent.mounted) {
        const auto &m=*agent.mounted;
        require(std::isfinite(m.acceleration) && std::isfinite(m.chargeMinSpeed) && std::isfinite(m.chargeHitBonus) && m.acceleration>0 && m.chargeMinSpeed>0 && m.chargeMinSpeed<=p.speed && m.chargeHitBonus>=0 && m.chargeHitBonus<=1,"Invalid mounted capability: "+agent.name);
    }
}
