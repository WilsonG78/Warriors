#pragma once
#include <agents/components.h>
#include <algorithm>
#include <string>

// Axis-aligned terrain rectangles in metres. Openings are gaps between rectangles.
enum class TerrainType { Trench, Wall };
struct Obstacle {
    TerrainType type{TerrainType::Wall};
    double x{}, y{}, width{}, height{};
};
struct Board {
    double width{100}, height{80};
    std::vector<Obstacle> obstacles;
    bool clear(position a, position b, double radius) const {
        auto inside=[&](position p) { return p.x>=radius && p.y>=radius && p.x<=width-radius && p.y<=height-radius; };
        if(!inside(a) || !inside(b)) return false;
        for(const auto &o:obstacles) {
            double enter=0,leave=1; auto d=b-a;
            auto slab=[&](double origin,double delta,double lo,double hi) {
                if(std::abs(delta)<1e-12) return origin>=lo && origin<=hi;
                double t1=(lo-origin)/delta,t2=(hi-origin)/delta;
                if(t1>t2) std::swap(t1,t2);
                enter=std::max(enter,t1); leave=std::min(leave,t2);
                return enter<=leave;
            };
            if(slab(a.x,d.x,o.x-radius,o.x+o.width+radius) && slab(a.y,d.y,o.y-radius,o.y+o.height+radius)) return false;
        }
        return true;
    }
    // Visibility graph of expanded obstacle corners; route around multiple obstacles.
    position waypoint(position from,position to,double radius) const {
        if(clear(from,to,radius)) return to;
        if(!clear(to,to,radius)) return from;
        std::vector<position> nodes{from,to};
        double margin=radius+0.02;
        for(const auto &o:obstacles) for(double x:{o.x-margin,o.x+o.width+margin})
            for(double y:{o.y-margin,o.y+o.height+margin}) if(clear({x,y},{x,y},radius)) nodes.push_back({x,y});
        std::vector<double> distance(nodes.size(),std::numeric_limits<double>::infinity());
        std::vector<std::size_t> previous(nodes.size(),nodes.size());
        std::vector<bool> visited(nodes.size()); distance[0]=0;
        for(std::size_t step=0;step<nodes.size();++step) {
            std::size_t u=nodes.size();
            for(std::size_t i=0;i<nodes.size();++i) if(!visited[i] && (u==nodes.size() || distance[i]<distance[u])) u=i;
            if(u==nodes.size() || !std::isfinite(distance[u])) break;
            if(u==1) {
                while(previous[u]!=0) u=previous[u];
                return nodes[u];
            }
            visited[u]=true;
            for(std::size_t v=0;v<nodes.size();++v) if(!visited[v] && clear(nodes[u],nodes[v],radius)) {
                double candidate=distance[u]+length(nodes[v]-nodes[u]);
                if(candidate<distance[v]) { distance[v]=candidate; previous[v]=u; }
            }
        }
        return from; // No route: wait rather than cross terrain.
    }
};
