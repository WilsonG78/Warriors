#include <simulation/scenario.h>
#include <algorithm>
#include <fstream>
#include <set>
#include <stdexcept>
using nlohmann::json;
namespace {
position point(const json &v) { return {v.at(0).get<double>(),v.at(1).get<double>()}; }
OrderType orderType(const std::string &s) {
    if(s=="Hold") return OrderType::Hold;
    if(s=="MoveTo") return OrderType::MoveTo;
    if(s=="Engage") return OrderType::Engage;
    if(s=="Withdraw") return OrderType::Withdraw;
    throw std::runtime_error("Unknown order: "+s);
}
void require(bool valid, const std::string &message) { if(!valid) throw std::runtime_error(message); }
Profile attributes(const json &j, Profile p={}) {
#define READ(field) p.field=j.value(#field,p.field)
    READ(casualtyShockRadius); READ(endurance); READ(radius); READ(speed); READ(turnRate); READ(perception); READ(range);
    READ(attackInterval); READ(hitProbability); READ(attackArc); READ(initialMorale);
    READ(panicThreshold); READ(rallyThreshold); READ(rallyTime); READ(fatigueMove);
    READ(fatigueFight); READ(fatigueRecover); READ(moraleRecover); READ(casualtyShock);
    READ(flankStress); READ(fleeingStress); READ(fatigueStress); READ(supportRecovery);
#undef READ
    return p;
}
MeleeWeapon legacyMelee(const Profile &p) { return {p.range,p.attackInterval,p.hitProbability,p.attackArc}; }
AgentProfile agentProfile(const std::string &name,const json &j,const Profile &base) {
    AgentProfile p; p.name=name; p.attributes=attributes(j.value("attributes",json::object()),base);
    p.melee=legacyMelee(p.attributes);
    if(j.contains("melee")) {
        if(j.at("melee").is_null()) p.melee.reset();
        else {
            const auto &m=j.at("melee"); auto &w=*p.melee;
            w.range=m.value("range",w.range); w.interval=m.value("interval",w.interval);
            w.damage=m.value("damage",w.damage);
            w.hitProbability=m.value("hitProbability",w.hitProbability); w.arc=m.value("arc",w.arc);
        }
    }
    if(j.contains("ranged") && !j.at("ranged").is_null()) {
        const auto &r=j.at("ranged"); RangedWeapon w;
        w.minRange=r.value("minRange",w.minRange); w.range=r.value("range",w.range);
        w.preferredRange=r.value("preferredRange",w.preferredRange); w.interval=r.value("interval",w.interval);
        w.damage=r.value("damage",w.damage);
        w.blastRadius=r.value("blastRadius",0.); w.scatter=r.value("scatter",0.);
        w.hitProbability=r.value("hitProbability",w.hitProbability); w.arc=r.value("arc",w.arc);
        require(!r.contains("ammunition") || r.at("ammunition").is_number_integer(),"Ammunition must be an integer");
        w.ammunition=r.value("ammunition",w.ammunition);
        w.caracole=r.value("caracole",false);
        w.keepDistance=r.value("keepDistance",w.keepDistance); p.ranged=w;
    }
    if(j.contains("mounted") && !j.at("mounted").is_null()) {
        const auto &m=j.at("mounted"); Mounted mount;
        mount.acceleration=m.value("acceleration",mount.acceleration);
        mount.chargeMinSpeed=m.value("chargeMinSpeed",mount.chargeMinSpeed);
        mount.chargeHitBonus=m.value("chargeHitBonus",mount.chargeHitBonus); p.mounted=mount;
    }
    return p;
}

}
Scenario loadScenario(const std::filesystem::path &path) {
    std::ifstream input(path);
    if(!input) throw std::runtime_error("Cannot open scenario: "+path.string());
    Scenario s; input>>s.source;
    const auto &j=s.source;
    require(j.at("format_version")==1,"Unsupported scenario version");
    // Reject non-finite numbers before conversions or geometry calculations.
    auto finite=[](auto &&self,const json &v)->void {
        if(v.is_number_float() && !std::isfinite(v.get<double>())) throw std::runtime_error("Non-finite parameter");
        if(v.is_structured()) for(const auto &child:v) self(self,child);
    }; finite(finite,j);
    s.name=j.at("name"); s.seed=j.at("seed");
    s.dt=j.value("dt",s.dt); s.duration=j.value("duration",s.duration);
    s.sampleInterval=j.value("sample_interval",s.sampleInterval);
    s.commandDelay=j.value("command_delay",s.commandDelay);
    s.reportInterval=j.value("report_interval",s.reportInterval);
    s.breakFraction=j.value("break_fraction",s.breakFraction);
    s.trajectory=j.value("trajectory",true);
    s.diagnostics=j.value("diagnostics",true);
    s.width=j.at("map").at("width"); s.height=j.at("map").at("height");
    if(j.at("map").contains("trench")) {
        const auto &t=j.at("map").at("trench");
        s.trench={true,t.at("x"),t.at("width"),t.at("gap_y"),t.at("gap_width")};
    }
    s.board.width=s.width; s.board.height=s.height;
    if(s.trench.enabled) {
        const auto &t=s.trench;
        s.board.obstacles.push_back({TerrainType::Trench,t.x-t.width/2,0,t.width,t.gapY-t.gapWidth/2});
        s.board.obstacles.push_back({TerrainType::Trench,t.x-t.width/2,t.gapY+t.gapWidth/2,t.width,s.height-t.gapY-t.gapWidth/2});
    }
    for(const auto &o:j.at("map").value("obstacles",json::array())) {
        std::string type=o.at("type");
        require(type=="wall" || type=="trench","Unknown terrain type: "+type);
        Obstacle obstacle{type=="wall"?TerrainType::Wall:TerrainType::Trench,
            o.at("x"),o.at("y"),o.at("width"),o.at("height")};
        require(obstacle.width>0 && obstacle.height>0 && obstacle.x>=0 && obstacle.y>=0 &&
            obstacle.x+obstacle.width<=s.width && obstacle.y+obstacle.height<=s.height,"Invalid obstacle rectangle");
        s.board.obstacles.push_back(obstacle);
    }
    s.profile=attributes(j.value("profile",json::object()));
    s.profiles.emplace("default",agentProfile("default",json::object(),s.profile));
    if(j.contains("profiles")) {
        require(j.at("profiles").is_object(),"profiles must be an object");
        for(const auto &[name,definition]:j.at("profiles").items()) {
            require(!name.empty() && name!="default","Profile name is empty or reserved: "+name);
            s.profiles.emplace(name,agentProfile(name,definition,s.profile));
        }
    }
    require(s.dt>0 && s.dt<=0.2 && s.duration>0 && s.duration<=86400,"Invalid dt or duration");
    require(s.sampleInterval>=s.dt && s.reportInterval>=s.dt && s.commandDelay>=0,"Invalid output/command intervals");
    require(s.width>2 && s.height>2 && s.breakFraction>0 && s.breakFraction<=1,"Invalid map or break fraction");
    s.maxRadius=0; s.maxSpeed=0;
    for(const auto &[name,profile]:s.profiles) {
        validateAgentProfile(profile,s.dt);
        s.maxRadius=std::max(s.maxRadius,profile.attributes.radius);
        s.maxSpeed=std::max(s.maxSpeed,profile.attributes.speed);
    }
    if(s.trench.enabled) {
        const auto &t=s.trench;
        require(t.width>0 && t.x-t.width/2>0 && t.x+t.width/2<s.width && t.gapWidth>0 && t.gapY-t.gapWidth/2>=0 && t.gapY+t.gapWidth/2<=s.height,"Invalid trench");
    }
    std::set<int> ids;
    for(const auto &u:j.at("units")) {
        Unit unit; unit.id=u.at("id"); unit.side=u.at("side"); unit.name=u.at("name");
        unit.profile=u.value("profile",std::string("default"));
        require(s.profiles.contains(unit.profile),"Unknown unit profile: "+unit.profile);
        const auto &unitProfile=s.profiles.at(unit.profile).attributes;
        require(ids.insert(unit.id).second,"Duplicate unit id");
        unit.count=u.at("count"); unit.columns=u.at("columns"); unit.spacing=u.at("spacing");
        unit.anchor=point(u.at("position")); unit.rally=point(u.at("rally")); unit.orientation=u.at("orientation");
        require(unit.count>0 && unit.count<=10000 && unit.columns>0 && unit.columns<=unit.count && unit.spacing>2*unitProfile.radius,"Invalid formation");
        require(unit.rally.x>=0 && unit.rally.x<=s.width && unit.rally.y>=0 && unit.rally.y<=s.height,"Rally outside map");
        unit.order.target=unit.anchor; unit.order.recipient=unit.id;
        s.units.push_back(unit);
    }
    require(!s.units.empty(),"No units");
    for(const auto &o:j.at("orders")) {
        Order order; order.recipient=o.at("unit"); order.issuer=o.value("issuer",-1);
        require(ids.contains(order.recipient),"Order for unknown unit");
        order.trigger=o.value("trigger",std::string("time"));
        require(order.trigger=="time" || order.trigger=="enemy_visible","Unknown order trigger");
        order.type=orderType(o.at("type")); order.target=point(o.at("target"));
        order.issued=o.value("time",0.); order.delivery=order.issued+s.commandDelay;
        require(order.issued>=0 && order.target.x>=0 && order.target.x<=s.width && order.target.y>=0 && order.target.y<=s.height,"Invalid order time/target");
        s.orders.push_back(order);
    }
    std::stable_sort(s.orders.begin(),s.orders.end(),[](auto &a,auto &b){return a.issued<b.issued;});
    return s;
}
