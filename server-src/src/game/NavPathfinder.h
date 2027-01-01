#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <queue>
#include <unordered_map>
#include <vector>

namespace questnav {

struct Point {int x=0,y=0;};
using PathClock=std::chrono::steady_clock;
constexpr int FineCellSize=100;
constexpr int LongCellSize=400;
constexpr int MaxWaypointStep=600;
constexpr int MaxWaypoints=384;

struct AnySegment {
    bool operator()(Point,Point)const{return true;}
};

// Eight-way A* with cached map clearance and no diagonal corner cutting.
// Coarser searches additionally certify the line between each pair of cells.
template<class Walkable,class Segment=AnySegment>
std::vector<Point> FindPath(Point start,Point goal,int bx,int by,int width,int height,Walkable walk,
                            int cell=FineCellSize,Segment canCross={},
                            PathClock::time_point deadline=PathClock::now()+std::chrono::milliseconds(60)) {
    const int columns=(width+cell-1)/cell,rows=(height+cell-1)/cell;
    const auto idAt=[&](Point p){
        const auto x=std::int64_t(p.x)-bx,y=std::int64_t(p.y)-by;
        if(x<0||y<0||x>=width||y>=height)return -1;
        return static_cast<int>(y/cell)*columns+static_cast<int>(x/cell);
    };
    const int source=idAt(start),target=idAt(goal);
    if(source<0||target<0||PathClock::now()>=deadline)return {};
    if(source==target){
        if(!walk(goal)||!canCross(start,goal))return {};
        if(start.x==goal.x&&start.y==goal.y)return {start};
        return {start,goal};
    }
    const auto coord=[&](int id){
        if(id==source)return start;
        if(id==target)return goal;
        return Point{bx+(id%columns)*cell+cell/2,by+(id/columns)*cell+cell/2};
    };
    struct Node {
        int cost=0x3fffffff,parent=-1;
        bool closed=false;
        enum class Clearance {Unknown,Open,Blocked};
        Clearance clearance=Clearance::Unknown;
    };
    struct Entry {
        int id,score,cost;
        bool operator<(const Entry& other)const{
            return score==other.score?cost<other.cost:score>other.score;
        }
    };
    std::unordered_map<int,Node> nodes;
    nodes.reserve(cell==FineCellSize?16384:4096);
    const auto valid=[&](int id){
        auto& clearance=nodes[id].clearance;
        if(clearance==Node::Clearance::Unknown)
            clearance=walk(coord(id))?Node::Clearance::Open:Node::Clearance::Blocked;
        return clearance==Node::Clearance::Open;
    };
    if(!valid(target))return {};
    const auto estimate=[&](int id){
        const int dx=std::abs(id%columns-target%columns),dy=std::abs(id/columns-target/columns);
        return (10*std::max(dx,dy)+4*std::min(dx,dy))*11/10;
    };
    std::priority_queue<Entry> open;
    nodes[source].cost=0;
    open.push({source,estimate(source),0});
    unsigned expanded=0;
    while(!open.empty()){
        const auto current=open.top();
        open.pop();
        auto& node=nodes[current.id];
        if(node.closed||current.cost!=node.cost)continue;
        if(current.id==target){
            std::vector<Point> path;
            for(int id=target;id!=-1;id=nodes.at(id).parent)path.push_back(coord(id));
            std::reverse(path.begin(),path.end());
            return path;
        }
        if(++expanded>80000||(expanded%64==0&&PathClock::now()>=deadline))return {};
        node.closed=true;
        const int x=current.id%columns,y=current.id/columns;
        const auto from=coord(current.id);
        for(int dx=-1;dx<=1;++dx)for(int dy=-1;dy<=1;++dy){
            if((!dx&&!dy)||x+dx<0||y+dy<0||x+dx>=columns||y+dy>=rows)continue;
            const int id=(y+dy)*columns+x+dx;
            const int cost=current.cost+(dx&&dy?14:10);
            auto& next=nodes[id];
            if(cost>=next.cost||!valid(id))continue;
            if(dx&&dy&&(!valid(current.id+dx)||!valid(current.id+dy*columns)))continue;
            if(!canCross(from,coord(id)))continue;
            next.cost=cost;next.parent=current.id;next.closed=false;
            open.push({id,cost+estimate(id),cost});
        }
    }
    return {};
}

template<class Segment>
std::vector<Point> QuestWaypoints(const std::vector<Point>& path,Segment canCross){
    if(path.size()<2)return path;
    std::vector<Point> waypoints;
    for(std::size_t from=0;from+1<path.size();){
        auto to=from+1;
        while(to+1<path.size()&&std::hypot(double(path[to+1].x)-path[from].x,double(path[to+1].y)-path[from].y)<=MaxWaypointStep&&
              canCross(path[from],path[to+1]))++to;
        waypoints.push_back(path[to]);
        if(waypoints.size()>MaxWaypoints)return {};
        from=to;
    }
    return waypoints;
}

template<class Walkable,class Segment>
std::vector<Point> FindQuestPath(Point start,const std::vector<Point>& goals,int bx,int by,int width,int height,
                                  Walkable walk,Segment line,bool allowLongSearch) {
    const auto count=std::min<std::size_t>(goals.size(),4);
    // A separate short pass helps wide outdoor routes, while the existing
    // fine search remains available for narrow terrain and reported obstacles.
    const auto begin=PathClock::now();
    const auto deadline=begin+std::chrono::milliseconds(240);
    if(allowLongSearch&&count&&std::hypot(double(goals.front().x)-start.x,double(goals.front().y)-start.y)>=16000.){
        const auto coarseDeadline=begin+std::chrono::milliseconds(25);
        const auto certified=[&](Point a,Point b){
            const auto x=std::int64_t(b.x)-a.x,y=std::int64_t(b.y)-a.y;
            return x*x+y*y<=MaxWaypointStep*MaxWaypointStep&&line(a,b);
        };
        for(std::size_t i=0;i<count&&PathClock::now()<coarseDeadline;++i){
            auto waypoints=QuestWaypoints(FindPath(start,goals[i],bx,by,width,height,walk,LongCellSize,certified,coarseDeadline),line);
            if(!waypoints.empty())return waypoints;
        }
    }
    for(std::size_t i=0;i<count&&PathClock::now()<deadline;++i){
        const auto fineDeadline=std::min(deadline,PathClock::now()+std::chrono::milliseconds(60));
        auto waypoints=QuestWaypoints(FindPath(start,goals[i],bx,by,width,height,walk,FineCellSize,AnySegment{},fineDeadline),line);
        if(!waypoints.empty())return waypoints;
    }
    return {};
}

} // namespace questnav
