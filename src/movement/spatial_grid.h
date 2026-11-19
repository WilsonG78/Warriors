#pragma once
#include <agents/components.h>
#include <map>
#include <algorithm>
class SpatialGrid {
    double cell;
    std::map<std::pair<int,int>,std::vector<entt::entity>> cells;
public:
    explicit SpatialGrid(double size):cell(size) {}
    void rebuild(const entt::registry &r,const std::vector<entt::entity> &entities) {
        cells.clear();
        for(auto e:entities) if(r.get<Soldier>(e).ability==Ability::Active) {
            auto p=r.get<position>(e);
            cells[{int(std::floor(p.x/cell)),int(std::floor(p.y/cell))}].push_back(e);
        }
    }
    std::vector<entt::entity> nearby(position p,double radius) const {
        std::vector<entt::entity> found;
        for(int x=int(std::floor((p.x-radius)/cell));x<=int(std::floor((p.x+radius)/cell));++x)
            for(int y=int(std::floor((p.y-radius)/cell));y<=int(std::floor((p.y+radius)/cell));++y) {
                auto it=cells.find({x,y}); if(it!=cells.end()) found.insert(found.end(),it->second.begin(),it->second.end());
            }
        std::sort(found.begin(),found.end(),[](auto a,auto b){return entt::to_integral(a)<entt::to_integral(b);});
        return found;
    }
};
inline double segmentDistance(position p,position a,position b) {
    auto d=b-a; double n=dot(d,d);
    double t=n>1e-12 ? std::clamp(dot(p-a,d)/n,0.,1.) : 0.;
    return length(p-(a+d*t));
}
