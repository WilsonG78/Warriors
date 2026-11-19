#include <simulation/simulation.h>
#include <agents/basic_agent.h>
#include <command/basic_commander.h>
#include <algorithm>
#include <iomanip>
#include <stdexcept>
#include <sstream>
#ifndef WARRIORS_VERSION
#define WARRIORS_VERSION "unknown"
#endif
#ifndef WARRIORS_BUILD_TYPE
#define WARRIORS_BUILD_TYPE "unknown"
#endif
#ifndef WARRIORS_COMPILER
#define WARRIORS_COMPILER "unknown"
#endif
#ifndef WARRIORS_BUILD_FLAGS
#define WARRIORS_BUILD_FLAGS "unknown"
#endif
namespace {
double engagementRange(const entt::registry &registry,entt::entity e) {
    if(const auto *r=registry.try_get<RangedWeapon>(e); r && registry.get<RangedState>(e).ammunition>0)
        return r->preferredRange;
    if(const auto *m=registry.try_get<MeleeWeapon>(e)) return m->range;
    return 0;
}
const char *abilityName(Ability a) { return a==Ability::Active?"active":a==Ability::Disabled?"disabled":"exited"; }
const char *behaviorName(Behavior b) {
    switch(b) { case Behavior::Hold:return "hold";case Behavior::March:return "march";case Behavior::Fight:return "fight";case Behavior::Withdraw:return "withdraw";case Behavior::Flee:return "flee"; }
    return "unknown";
}

}
Simulation::Simulation(Scenario config,const std::filesystem::path &directory)
    :scenario(std::move(config)),rng(scenario.seed),grid(scenario.profile.perception),output(directory) {
    // Never silently overwrite an earlier experiment.
    if(std::filesystem::exists(output) && !std::filesystem::is_empty(output)) throw std::runtime_error("Output directory must be empty: "+output.string());
    std::filesystem::create_directories(output);
    events.open(output/"events.csv"); unitsFile.open(output/"units.csv");
    if(scenario.trajectory) trajectory.open(output/"trajectory.csv");
    if(!events || !unitsFile || (scenario.trajectory && !trajectory)) throw std::runtime_error("Cannot create output files");
    events<<std::setprecision(12)<<"time,type,actor,target,value\n";
    unitsFile<<std::setprecision(12)<<"time,unit,side,active,disabled,exited,fleeing,morale,fatigue,x,y,formation_error\n";
    if(trajectory) trajectory<<std::setprecision(12)<<"time,id,unit,side,x,y,orientation,ability,behavior,morale,fatigue,profile,radius,ammunition,speed\n";
    std::uint32_t id=0;
    for(auto unit:scenario.units) {
        auto c=create_unit(registry,unit,scenario.profiles.at(unit.profile),scenario.dt);
        commanders.push_back(c); unitById[unit.id]=c;
        for(auto e:registry.get<Unit>(c).members) {
            registry.get<Soldier>(e).id=id++;
            soldiers.push_back(e);
        }
    }
    grid.rebuild(registry,soldiers); checkInvariants(); summarize();
    for(auto c:commanders) registry.get<Unit>(c).report=registry.get<Unit>(c).summary;
    std::ofstream copy(output/"scenario.json"); copy<<scenario.source.dump(2)<<'\n';
    sample(); nextSample=scenario.sampleInterval;
}
double Simulation::random() { return double(rng())/(double(std::mt19937::max())+1.); }
void Simulation::event(const std::string &type,int actor,int target,double value,double at) {
    if(!scenario.diagnostics && type.starts_with("morale_")) return;
    events<<(at<0?time():at)<<','<<type<<','<<actor<<','<<target<<','<<value<<'\n';
}
bool Simulation::clearPath(position a,position b,double radius) const {
    return scenario.board.clear(a,b,radius);
}
position Simulation::waypoint(position from,position to,double radius) const {
    if(scenario.source.at("map").contains("obstacles")) return scenario.board.waypoint(from,to,radius);
    const auto &t=scenario.trench;
    if(t.enabled && t.gapWidth<=2*(radius+0.1)) return scenario.board.waypoint(from,to,radius);
    if(!t.enabled || clearPath(from,to,radius)) return to;
    double margin=radius+0.1, left=t.x-t.width/2-margin,right=t.x+t.width/2+margin;
    double y=std::clamp(to.y,t.gapY-t.gapWidth/2+margin,t.gapY+t.gapWidth/2-margin);
    if(from.x<left) {
        if(std::abs(from.y-y)>0.08) return {left-0.1,y};
        return {right+0.1,y};
    }
    if(from.x>right) {
        if(std::abs(from.y-y)>0.08) return {right+0.1,y};
        return {left-0.1,y};
    }
    return {to.x<from.x?left-0.1:right+0.1,y};
}
position Simulation::slotPosition(const Soldier &s) const {
    const auto &u=registry.get<Unit>(unitById.at(s.unit));
    return u.anchor+rotated(s.slot,u.orientation);
}
void Simulation::observe() {
    grid.rebuild(registry,soldiers);
    for(auto e:soldiers) {
        auto &o=registry.get<Observation>(e); o=Observation{};
        auto &s=registry.get<Soldier>(e); if(s.ability!=Ability::Active) continue;
        auto p=registry.get<position>(e);
        const auto &profile=registry.get<AgentProfile>(e).attributes;
        double nearest=profile.perception;
        for(auto other:grid.nearby(p,profile.perception)) {
            if(other==e) continue;
            const auto &n=registry.get<Soldier>(other); auto delta=registry.get<position>(other)-p;
            double d=length(delta); if(d>profile.perception) continue;
            // Circular perception with trench occlusion; no access to enemy morale or global targets.
            if(!clearPath(p,registry.get<position>(other),0)) continue;
            o.neighbors.push_back(other);
            if(n.side==s.side) { if(d<3) ++o.support; if(n.behavior==Behavior::Flee) ++o.fleeing; }
            else {
                if(d<nearest) { nearest=d; o.enemy=other; }
                if(d<3) o.flank=std::max(o.flank,std::clamp(1.-dot(front(s.orientation),normalized(delta)),0.,1.));
            }
        }
    }
}
void Simulation::orders() {
    for(std::size_t i=0;i<scenario.orders.size();++i) {
        const auto &planned=scenario.orders[i];
        if(issuedOrders.contains(i) || planned.issued>time()+1e-9) continue;
        bool ready=planned.trigger=="time";
        if(!ready) for(auto e:registry.get<Unit>(unitById.at(planned.recipient)).members) {
            const auto &s=registry.get<Soldier>(e);
            if(s.unit==planned.recipient && s.ability==Ability::Active && registry.get<Observation>(e).enemy!=entt::null) { ready=true; break; }
        }
        if(!ready) continue;
        Order order=planned; order.issued=time(); order.delivery=time()+scenario.commandDelay;
        pendingOrders.push_back(order); issuedOrders.insert(i);
        event("order_issued",order.issuer,order.recipient,double(order.type));
    }
    auto pending=pendingOrders.begin();
    while(pending!=pendingOrders.end()) {
        if(pending->delivery<=time()+1e-9) {
            registry.get<Unit>(unitById.at(pending->recipient)).order=*pending;
            event("order_delivered",pending->issuer,pending->recipient,double(pending->type));
            pending=pendingOrders.erase(pending);
        } else ++pending;
    }
    for(auto c:commanders) {
        auto &u=registry.get<Unit>(c);
        if(time()+1e-9>=u.nextReport) { u.report=u.summary; u.reportTime=time(); u.nextReport+=scenario.reportInterval; }
        if(u.order.type==OrderType::Hold) continue;
        auto target=u.order.type==OrderType::Withdraw?u.rally:u.order.target;
        // Halt the reference point on locally observed contact. No omniscient enemy targeting.
        bool contact=false;
        if(u.order.type==OrderType::Engage) for(auto e:u.members) {
            const auto &s=registry.get<Soldier>(e); const auto &o=registry.get<Observation>(e);
            if(s.unit==u.id && s.ability==Ability::Active && o.enemy!=entt::null && length(registry.get<position>(o.enemy)-registry.get<position>(e))<engagementRange(registry,e)+0.4) { contact=true; break; }
        }
        if(contact || u.report.active==0) continue;
        const auto &profile=scenario.profiles.at(u.profile).attributes;
        auto next=waypoint(u.anchor,target,profile.radius);
        auto d=next-u.anchor; double distance=length(d);
        // Formation faces its configured front; retreat does not turn everyone's back instantly.
        double speed=profile.speed*0.65*(1-0.5*u.report.fatigue);
        if(distance>1e-8) {
            auto candidate=u.anchor+normalized(d)*std::min(distance,speed*scenario.dt);
            if(clearPath(u.anchor,candidate,profile.radius)) u.anchor=candidate;
        }
    }
}
int Simulation::fileRank(entt::entity e) const {
    const auto &s=registry.get<Soldier>(e);
    const auto &u=registry.get<Unit>(unitById.at(s.unit));
    int rows=(u.count+u.columns-1)/u.columns;
    int key=int(std::round(-s.slot.x/u.spacing))+s.completedCycles*rows;
    int rank=0;
    for(auto n:u.members) {
        if(n==e) continue;
        const auto &other=registry.get<Soldier>(n);
        if(other.ability!=Ability::Active || other.behavior==Behavior::Flee || std::abs(other.slot.y-s.slot.y)>0.01) continue;
        int otherKey=int(std::round(-other.slot.x/u.spacing))+other.completedCycles*rows;
        if(other.cycleStage==1 || other.cycleStage==2 || (other.cycleStage==0 && otherKey<key)) ++rank;
    }
    return rank;
}
void Simulation::decide() {
    for(auto e:soldiers) {
        auto &s=registry.get<Soldier>(e); if(s.ability!=Ability::Active) continue;
        const auto &o=registry.get<Observation>(e); auto &intent=registry.get<Intent>(e);
        const auto &u=registry.get<Unit>(unitById.at(s.unit)); auto p=registry.get<position>(e);
        const auto &profile=registry.get<AgentProfile>(e).attributes;
        intent={slotPosition(s),entt::null};
        const auto *cycleWeapon=registry.try_get<RangedWeapon>(e);
        if(cycleWeapon && cycleWeapon->caracole) {
            int rows=(u.count+u.columns-1)/u.columns;
            auto local=s.slot; local.x=-fileRank(e)*u.spacing;
            auto relative=rotated(p-u.anchor,-u.orientation);
            // Each file has its own return lane; leave the front before turning.
            double lane=s.slot.y+u.spacing*0.5;
            double forward=2*u.spacing, rear=-(rows+1)*u.spacing;
            auto reach=[&](position goal) { return length(relative-goal)<0.2; };
            if(s.cycleStage==1) {
                local={forward,s.slot.y};
                if(reach(local)) { s.cycleStage=2; event("cycle_turn_out",int(s.id)); }
            } else if(s.cycleStage==2) {
                local={forward,lane};
                if(reach(local)) { s.cycleStage=3; event("cycle_front_cleared",int(s.id)); }
            } else if(s.cycleStage==3) {
                local={rear,lane};
                if(reach(local)) s.cycleStage=4;
            } else if(s.cycleStage==4) {
                local={rear,s.slot.y};
                if(reach(local)) { s.cycleStage=0; event("cycle_completed",int(s.id),-1,s.completedCycles); }
            }
            intent.destination=u.anchor+rotated(local,u.orientation);
        }
        if(s.behavior==Behavior::Flee) intent.destination=u.rally;
        else if(u.order.type==OrderType::Withdraw) { s.behavior=Behavior::Withdraw; intent.destination=u.rally; }
        else if(o.enemy!=entt::null) {
            intent.target=o.enemy;
            auto enemyPosition=registry.get<position>(o.enemy);
            double d=length(enemyPosition-p);
            double range=engagementRange(registry,e);
            const auto *ranged=registry.try_get<RangedWeapon>(e);
            const auto *melee=registry.try_get<MeleeWeapon>(e);
            bool shooting=ranged && registry.get<RangedState>(e).ammunition>0 && (!melee || d>melee->range);
            if(!shooting) range=melee?melee->range:0;
            s.behavior=range>0 && d<=range?Behavior::Fight:Behavior::March;
            if(shooting && ranged->keepDistance && u.order.type==OrderType::Engage && d<ranged->preferredRange) {
                auto away=normalized(p-enemyPosition);
                intent.destination=p+away*(range-d);
                intent.destination.x=std::clamp(intent.destination.x,s.radius,scenario.width-s.radius);
                intent.destination.y=std::clamp(intent.destination.y,s.radius,scenario.height-s.radius);
            } else if(shooting && d<ranged->minRange && melee) intent.destination=enemyPosition;
            else if(range>0 && d<=range*0.95 && !(ranged && ranged->caracole)) intent.destination=p;
            else if(!(ranged && ranged->caracole) && range>0 && d>range*0.95 && u.order.type==OrderType::Engage && length(enemyPosition-slotPosition(s))<profile.perception) intent.destination=enemyPosition;

        } else s.behavior=u.order.type==OrderType::Hold?Behavior::Hold:Behavior::March;
        if(intent.target!=entt::null) {
            auto aim=registry.get<position>(intent.target)-p;
            s.aimOrientation+=std::clamp(angleDifference(std::atan2(aim.y,aim.x),s.aimOrientation),-profile.turnRate*scenario.dt,profile.turnRate*scenario.dt);
        }
        position look=intent.target!=entt::null?registry.get<position>(intent.target)-p:intent.destination-p;
        if(s.behavior==Behavior::Flee || s.behavior==Behavior::Withdraw) look=intent.destination-p;
        if(registry.all_of<Mounted>(e) && length(intent.destination-p)>0.05)
            look=waypoint(p,intent.destination,s.radius)-p;
        if(length(look)>0.05) {
            double angle=std::atan2(look.y,look.x);
            s.orientation+=std::clamp(angleDifference(angle,s.orientation),-profile.turnRate*scenario.dt,profile.turnRate*scenario.dt);
        }
    }
}
void Simulation::move() {
    // Seeded shuffled arbitration avoids a fixed side/id priority in congested space.
    auto priority=soldiers;
    for(std::size_t i=priority.size();i>1;--i) std::swap(priority[i-1],priority[std::size_t(rng())%i]);
    const double dt=scenario.dt;
    for(auto e:priority) {
        auto &s=registry.get<Soldier>(e); auto &v=registry.get<velocity>(e);
        double previousSpeed=std::hypot(v.x,v.y); v={};
        if(s.ability!=Ability::Active) continue;
        auto &p=registry.get<position>(e); auto original=p;
        auto goal=waypoint(p,registry.get<Intent>(e).destination,s.radius); auto delta=goal-p;
        double distance=length(delta); if(distance<1e-7) continue;
        const auto &profile=registry.get<AgentProfile>(e).attributes;
        double speed=profile.speed*(1-0.5*s.fatigue);
        const auto *mount=registry.try_get<Mounted>(e);
        if(mount) speed=std::min(speed,previousSpeed+mount->acceleration*dt);
        // Close-order maneuvers turn at rest before walking down a reserved lane.
        const auto *cycling=registry.try_get<RangedWeapon>(e);
        if(mount && cycling && cycling->caracole) {
            double heading=std::atan2(delta.y,delta.x);
            if(std::abs(angleDifference(heading,s.orientation))>0.08) continue;
            if(s.cycleStage>0) speed=std::min(speed,1.0);
        }
        auto desired=(mount?front(s.orientation):normalized(delta))*std::min(distance,speed*dt);
        auto neighbors=grid.nearby(p,s.radius+scenario.maxRadius+2*scenario.maxSpeed*dt);
        auto free=[&](position candidate) {
            if(!clearPath(p,candidate,s.radius)) return false;
            for(auto n:neighbors) if(n!=e && registry.get<Soldier>(n).ability==Ability::Active) {
                auto q=registry.get<position>(n); double radii=s.radius+registry.get<Soldier>(n).radius;
                if(segmentDistance(q,p,candidate)<radii-1e-8) {
                    if(scenario.diagnostics && tick%20==0 && s.cycleStage>0)
                        event("cycle_blocked",int(s.id),int(registry.get<Soldier>(n).id),s.cycleStage);
                    return false;
                }
            }
            return true;
        };
        // Sliding alternatives permit queues to settle without overlap or teleportation.
        for(double angle:{0.,0.45,-0.45,0.9,-0.9,1.35,-1.35}) {
            auto displacement=rotated(desired,angle);
            // Mounted movement follows its facing; no instantaneous sideways gallop.
            if(mount && angle!=0) continue;
            auto candidate=p+displacement;
            if(free(candidate)) { p=candidate; break; }
        }
        v={(p.x-original.x)/dt,(p.y-original.y)/dt};
        const auto &t=scenario.trench;
        if(t.enabled && !s.crossed) {
            const auto &initial=*std::find_if(scenario.units.begin(),scenario.units.end(),[&](const Unit &u){return u.id==s.unit;});
            if((initial.anchor.x<t.x && p.x>t.x+t.width/2+s.radius) || (initial.anchor.x>t.x && p.x<t.x-t.width/2-s.radius)) {
                s.crossed=true; ++crossingCount; event("gap_crossed",int(s.id),-1,0,time()+dt);
            }
        }
    }
    grid.rebuild(registry,soldiers);
}
bool Simulation::attackClear(entt::entity a,entt::entity b) const {
    auto p=registry.get<position>(a),q=registry.get<position>(b);
    if(!clearPath(p,q,0)) return false;
    // Both friendly and hostile bodies block reaching through ranks.
    for(auto n:grid.nearby((p+q)*0.5,length(q-p)*0.5+scenario.maxRadius))
        if(n!=a && n!=b && registry.get<Soldier>(n).ability==Ability::Active && segmentDistance(registry.get<position>(n),p,q)<registry.get<Soldier>(n).radius) return false;
    return true;
}
void Simulation::fight() {
    casualties.clear(); std::map<entt::entity,double> hits;
    for(auto e:soldiers) {
        auto &s=registry.get<Soldier>(e); if(s.ability!=Ability::Active) continue;
        s.cooldown=std::max(0.,s.cooldown-scenario.dt);
        auto *ranged=registry.try_get<RangedWeapon>(e);
        auto *ammo=registry.try_get<RangedState>(e);
        if(ammo) ammo->cooldown=std::max(0.,ammo->cooldown-scenario.dt);
        auto target=registry.get<Intent>(e).target;
        // Select a reachable alternative, rather than waiting behind a blocked nearest target.
        const auto *weapon=registry.try_get<MeleeWeapon>(e);
        double best=1e100;
        for(auto candidate:registry.get<Observation>(e).neighbors) {
            const auto &enemy=registry.get<Soldier>(candidate);
            if(enemy.side==s.side || enemy.ability!=Ability::Active) continue;
            auto delta=registry.get<position>(candidate)-registry.get<position>(e);
            double distance=length(delta);
            bool melee=weapon && distance<=weapon->range && s.cooldown<=1e-9;
            bool shot=!melee && ranged && ammo->ammunition>0 && ammo->cooldown<=1e-9 && distance>=ranged->minRange && distance<=ranged->range;
            if(!melee && !shot) continue;
            double facing=shot && registry.all_of<Mounted>(e)?s.aimOrientation:s.orientation;
            double arc=melee?weapon->arc:ranged->arc;
            if(std::abs(angleDifference(std::atan2(delta.y,delta.x),facing))>arc/2) continue;
            if(!(shot && ranged->blastRadius>0?clearPath(registry.get<position>(e),registry.get<position>(candidate),0):attackClear(e,candidate))) continue;
            if(distance<best) { best=distance; target=candidate; }
        }

        if(target==entt::null || s.behavior==Behavior::Flee || s.behavior==Behavior::Withdraw) continue;
        const auto &other=registry.get<Soldier>(target);
        if(other.ability!=Ability::Active || other.side==s.side) continue;
        auto d=registry.get<position>(target)-registry.get<position>(e);
        double distance=length(d), angle=std::abs(angleDifference(std::atan2(d.y,d.x),s.orientation));
        const auto *melee=registry.try_get<MeleeWeapon>(e);
        bool close=melee && distance<=melee->range;
        bool shot=!close && ranged && ammo->ammunition>0 && distance>=ranged->minRange && distance<=ranged->range;
        if(!close && !shot) continue;
        double arc=close?melee->arc:ranged->arc;
        if(shot && registry.all_of<Mounted>(e)) angle=std::abs(angleDifference(std::atan2(d.y,d.x),s.aimOrientation));
        if(shot && ranged->caracole) {
            const auto &u=registry.get<Unit>(unitById.at(s.unit));
            if(fileRank(e)!=0 || s.cycleStage!=0 || length(registry.get<position>(e)-(u.anchor+rotated(position{0,s.slot.y},u.orientation)))>0.3) continue;
        }
        if((close?s.cooldown:ammo->cooldown)>1e-9 || angle>arc/2 || !(shot && ranged->blastRadius>0 ? clearPath(registry.get<position>(e),registry.get<position>(target),0) : attackClear(e,target))) continue;
        double probability=close?melee->hitProbability:ranged->hitProbability;
        if(close) {
            s.cooldown=melee->interval;
            if(const auto *mount=registry.try_get<Mounted>(e)) {
                auto v=registry.get<velocity>(e); position movement{v.x,v.y};
                if(length(movement)>=mount->chargeMinSpeed && dot(normalized(movement),normalized(d))>0.8) {
                    probability=std::min(1.,probability+mount->chargeHitBonus);
                    event("charge",int(s.id),int(other.id),length(movement),time()+scenario.dt);
                }
            }
        } else {
            --ammo->ammunition; ammo->cooldown=ranged->interval;
            if(ranged->caracole) { s.cycleStage=1; ++s.completedCycles; event("cycle_depart",int(s.id),-1,s.completedCycles); }
        }
        s.behavior=Behavior::Fight;
        if(firstContact<0) firstContact=time()+scenario.dt;
        bool hit=random()<probability*(1-0.6*s.fatigue);
        event(shot?"ranged_attack":"attack",int(s.id),int(other.id),hit?1:0,time()+scenario.dt);
        if(hit && shot && ranged->blastRadius>0) {
            double theta=random()*2*std::acos(-1.0), radius=std::sqrt(random())*ranged->scatter;
            auto impact=registry.get<position>(target)+position{std::cos(theta)*radius,std::sin(theta)*radius};
            event("impact",int(s.id),int(other.id),radius,time()+scenario.dt);
            for(auto victim:grid.nearby(impact,ranged->blastRadius))
                if(registry.get<Soldier>(victim).ability==Ability::Active && length(registry.get<position>(victim)-impact)<=ranged->blastRadius)
                    hits[victim]+=ranged->damage;
        } else if(hit) hits[target]+=close?melee->damage:ranged->damage;
    }

    // Apply all results together: mutual disabling in the same tick is possible.
    for(auto [target,damage]:hits) {
        auto &s=registry.get<Soldier>(target); s.health-=damage;
        event("damage",int(s.id),-1,damage,time()+scenario.dt);
        if(s.health>0) continue;
        s.ability=Ability::Disabled;
        registry.get<velocity>(target)={}; casualties.push_back(target);
        event("disabled",int(s.id),-1,0,time()+scenario.dt);
    }
}
void Simulation::states() {
    double dt=scenario.dt;
    for(auto e:soldiers) {
        auto &s=registry.get<Soldier>(e); if(s.ability!=Ability::Active) continue;
        const auto &p=registry.get<AgentProfile>(e).attributes;
        const auto &o=registry.get<Observation>(e); auto v=registry.get<velocity>(e);
        double fatigueRate=s.behavior==Behavior::Fight?p.fatigueFight:std::hypot(v.x,v.y)>0.05?p.fatigueMove:-p.fatigueRecover;
        s.fatigue=std::clamp(s.fatigue+fatigueRate*dt,0.,1.);
        int losses=0;
        // Observation contains only locally visible neighbors at start of tick.
        for(auto n:o.neighbors) if(registry.get<Soldier>(n).side==s.side && length(registry.get<position>(n)-registry.get<position>(e))<=p.casualtyShockRadius && std::find(casualties.begin(),casualties.end(),n)!=casualties.end()) ++losses;
        double shock=losses*p.casualtyShock;
        double flank=o.flank*p.flankStress*dt;
        double contagion=double(o.fleeing)/std::max(1,int(o.neighbors.size()))*p.fleeingStress*dt;
        double fatigue=s.fatigue*p.fatigueStress*dt;
        double recovery=(o.enemy==entt::null?p.moraleRecover:0.)*dt+std::min(o.support,4)*p.supportRecovery*dt;
        double before=s.morale;
        s.morale=std::clamp(s.morale-shock-flank-contagion-fatigue+recovery,0.,1.);
        double at=time()+dt;
        if(shock>0) event("morale_loss",int(s.id),-1,-shock,at);
        if(flank>0) event("morale_flank",int(s.id),-1,-flank,at);
        if(contagion>0) event("morale_fleeing",int(s.id),-1,-contagion,at);
        if(fatigue>0) event("morale_fatigue",int(s.id),-1,-fatigue,at);
        if(recovery>0 && s.morale!=before) event("morale_recovery",int(s.id),-1,recovery,at);
        s.safeTime=o.enemy==entt::null?s.safeTime+dt:0;
        if(s.behavior!=Behavior::Flee && s.morale<p.panicThreshold) { s.behavior=Behavior::Flee; s.safeTime=0; event("flee",int(s.id),-1,s.morale,at); }
        else if(s.behavior==Behavior::Flee && s.morale>=p.rallyThreshold && s.safeTime>=p.rallyTime) { s.behavior=Behavior::Hold; event("rally",int(s.id),-1,s.morale,at); }
        auto rally=registry.get<Unit>(unitById.at(s.unit)).rally;
        if((s.behavior==Behavior::Flee || s.behavior==Behavior::Withdraw) && length(registry.get<position>(e)-rally)<1.5) {
            s.ability=Ability::Exited; registry.get<velocity>(e)={}; event("exit",int(s.id),-1,0,at);
        }
    }
}
void Simulation::summarize() {
    for(auto c:commanders) registry.get<Unit>(c).summary={};
    for(auto e:soldiers) {
        const auto &s=registry.get<Soldier>(e); auto &u=registry.get<Unit>(unitById.at(s.unit)); auto &summary=u.summary;
        if(s.ability==Ability::Disabled) ++summary.disabled;
        else if(s.ability==Ability::Exited) ++summary.exited;
        else {
            ++summary.active; if(s.behavior==Behavior::Flee) ++summary.fleeing;
            summary.center=summary.center+registry.get<position>(e); summary.morale+=s.morale; summary.fatigue+=s.fatigue;
            summary.formationError+=length(registry.get<position>(e)-slotPosition(s));
        }
    }
    for(auto c:commanders) {
        auto &u=registry.get<Unit>(c); auto &s=u.summary;
        if(s.active) { s.center=s.center*(1./s.active); s.morale/=s.active; s.fatigue/=s.active; s.formationError/=s.active; }
        if(u.breakTime<0 && double(s.disabled+s.exited+s.fleeing)/u.count>=scenario.breakFraction) { u.breakTime=time(); event("unit_broken",u.id); }
    }
}
void Simulation::sample() {
    for(auto c:commanders) {
        const auto &u=registry.get<Unit>(c); const auto &s=u.summary;
        unitsFile<<time()<<','<<u.id<<','<<u.side<<','<<s.active<<','<<s.disabled<<','<<s.exited<<','<<s.fleeing<<','<<s.morale<<','<<s.fatigue<<','<<s.center.x<<','<<s.center.y<<','<<s.formationError<<'\n';
    }
    if(trajectory) for(auto e:soldiers) {
        const auto &s=registry.get<Soldier>(e); auto p=registry.get<position>(e);
        trajectory<<time()<<','<<s.id<<','<<s.unit<<','<<s.side<<','<<p.x<<','<<p.y<<','<<s.orientation<<','<<abilityName(s.ability)<<','<<behaviorName(s.behavior)<<','<<s.morale<<','<<s.fatigue<<','<<registry.get<AgentProfile>(e).name<<','<<s.radius<<','
            <<(registry.all_of<RangedState>(e)?registry.get<RangedState>(e).ammunition:-1)<<','
            <<std::hypot(registry.get<velocity>(e).x,registry.get<velocity>(e).y)<<'\n';
    }
}
void Simulation::checkInvariants() const {
    SpatialGrid check(2*scenario.maxRadius); check.rebuild(registry,soldiers);
    for(auto e:soldiers) {
        const auto &s=registry.get<Soldier>(e); auto p=registry.get<position>(e);
        auto parent=registry.get<relationToCommander>(e).parent;
        const auto &unit=registry.get<Unit>(parent);
        if(unit.id!=s.unit || unit.side!=s.side || std::count(unit.members.begin(),unit.members.end(),e)!=1)
            throw std::runtime_error("Invalid soldier/unit hierarchy");
        if(!std::isfinite(p.x) || !std::isfinite(p.y) || s.morale<0 || s.morale>1 || s.fatigue<0 || s.fatigue>1) throw std::runtime_error("Invalid soldier state");
        if(auto *ammo=registry.try_get<RangedState>(e); ammo && (ammo->ammunition<0 || ammo->cooldown<0))
            throw std::runtime_error("Invalid ranged state");
        if(s.ability!=Ability::Active) continue;
        if(!clearPath(p,p,s.radius)) throw std::runtime_error("Soldier outside walkable map, id="+std::to_string(s.id));
        for(auto n:check.nearby(p,s.radius+scenario.maxRadius)) if(entt::to_integral(n)>entt::to_integral(e)) {
            if(length(p-registry.get<position>(n))<s.radius+registry.get<Soldier>(n).radius-1e-7) throw std::runtime_error("Overlapping active soldiers");
        }
    }
}
void Simulation::step() {
    observe(); orders(); decide(); move(); fight(); states(); ++tick; summarize(); checkInvariants();
    if(time()+1e-9>=nextSample) { sample(); nextSample+=scenario.sampleInterval; }
}
void Simulation::finish() {
    using nlohmann::json;
    json result={{"name",scenario.name},{"seed",scenario.seed},{"time",time()},{"reason",reason},
        {"program_version",WARRIORS_VERSION},{"build_type",WARRIORS_BUILD_TYPE},{"compiler",WARRIORS_COMPILER},{"build_flags",WARRIORS_BUILD_FLAGS},
        {"first_contact",firstContact<0?json(nullptr):json(firstContact)},{"gap_crossings",crossingCount}};
    result["units"]=json::array(); std::set<int> contenders;
    for(auto c:commanders) {
        const auto &u=registry.get<Unit>(c); const auto &s=u.summary;
        if(s.active>s.fleeing) contenders.insert(u.side);
        result["units"].push_back({{"id",u.id},{"side",u.side},{"profile",u.profile},{"active",s.active},{"disabled",s.disabled},{"exited",s.exited},{"fleeing",s.fleeing},{"break_time",u.breakTime<0?json(nullptr):json(u.breakTime)}});
    }
    std::set<int> startingSides; for(auto &u:scenario.units) startingSides.insert(u.side);
    result["winner"]=startingSides.size()>1 && contenders.size()==1?json(*contenders.begin()):json(nullptr);
    std::ofstream file(output/"summary.json"); file<<result.dump(2)<<'\n';
    if(!file || !events || !unitsFile || (scenario.trajectory && !trajectory)) throw std::runtime_error("Failed writing experiment output");
}
void Simulation::run() {
    auto steps=std::size_t(std::ceil(scenario.duration/scenario.dt-1e-9));
    for(std::size_t i=0;i<steps;++i) {
        step();
        std::set<int> activeSides,initialSides;
        for(auto &u:scenario.units) initialSides.insert(u.side);
        for(auto c:commanders) { const auto &u=registry.get<Unit>(c); if(u.summary.active>0) activeSides.insert(u.side); }
        if(activeSides.empty() || (initialSides.size()>1 && activeSides.size()<2)) { reason="no_opposing_active_units"; break; }
    }
    if(time()+1e-9<nextSample-scenario.sampleInterval || std::abs(time()-(nextSample-scenario.sampleInterval))>1e-8) sample();
    finish();
}
