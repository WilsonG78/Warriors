#pragma once
#include <simulation/scenario.h>
#include <movement/spatial_grid.h>
#include <fstream>
#include <random>
#include <set>

class Simulation {
public:
    explicit Simulation(Scenario scenario, const std::filesystem::path &output);
    void run();
    void step();
    void checkInvariants() const;
    const entt::registry &world() const { return registry; }
    double time() const { return tick*scenario.dt; }
private:
    Scenario scenario;
    entt::registry registry;
    std::vector<entt::entity> soldiers, commanders;
    std::mt19937 rng;
    SpatialGrid grid;
    std::filesystem::path output;
    std::ofstream events, unitsFile, trajectory;
    std::size_t tick{};
    std::set<std::size_t> issuedOrders;
    std::vector<Order> pendingOrders;
    double nextSample{}, firstContact{-1};
    int crossingCount{};
    std::string reason{"time_limit"};
    std::vector<entt::entity> casualties;
    std::map<int,entt::entity> unitById;
    void observe();
    void orders();
    void decide();
    void move();
    void fight();
    void states();
    void summarize();
    void sample();
    void finish();
    void event(const std::string &type,int actor,int target=-1,double value=0,double at=-1);
    bool clearPath(position a,position b,double radius) const;
    bool attackClear(entt::entity a,entt::entity b) const;
    position waypoint(position from,position to,double radius) const;
    position slotPosition(const Soldier &s) const;
    int fileRank(entt::entity e) const;
    double random();
};
