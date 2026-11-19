#pragma once
#include <command/components.h>
#include <terrain/board.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <map>
struct Trench { bool enabled{}; double x{}, width{2}, gapY{}, gapWidth{5}; };
struct Scenario {
    nlohmann::json source;
    std::string name;
    std::uint32_t seed{1};
    double dt{0.1}, duration{120}, sampleInterval{1}, commandDelay{0.5}, reportInterval{1};
    double width{100}, height{80}, breakFraction{0.5};
    bool trajectory{true}, diagnostics{true};
    Profile profile; // Legacy default infantry parameters.
    std::map<std::string,AgentProfile> profiles;
    double maxRadius{0.3}, maxSpeed{1.2};
    Trench trench;
    Board board;
    std::vector<Unit> units;
    std::vector<Order> orders;
};
Scenario loadScenario(const std::filesystem::path &path);
