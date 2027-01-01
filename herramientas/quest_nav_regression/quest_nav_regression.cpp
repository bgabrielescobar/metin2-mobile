#include "NavPathfinder.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using questnav::Point;
using questnav::FindPath;
using questnav::FindQuestPath;

namespace {

struct Shinsoo {
    static constexpr int BaseX=409600,BaseY=896000;
    static constexpr int Width=102400,Height=128000,AttrCell=50;
    static constexpr int Columns=Width/AttrCell,Rows=Height/AttrCell;
    std::vector<unsigned char> solid;

    bool Clear(int x,int y)const{
        x-=BaseX;y-=BaseY;
        return x>=0&&y>=0&&x<Width&&y<Height&&!solid[(y/AttrCell)*Columns+x/AttrCell];
    }

    bool Free(Point p)const{
        return Clear(p.x,p.y)&&Clear(p.x+32,p.y)&&Clear(p.x-32,p.y)&&Clear(p.x,p.y+32)&&Clear(p.x,p.y-32);
    }
};

void Check(bool okay,const char* message){
    if(!okay)throw std::runtime_error(message);
}

template<class Walk>
bool Line(Walk free,Point a,Point b){
    const int dx=b.x-a.x,dy=b.y-a.y;
    const int samples=std::max(std::abs(dx),std::abs(dy))/25+1;
    for(int i=1;i<=samples;++i)if(!free({a.x+dx*i/samples,a.y+dy*i/samples}))return false;
    return true;
}

template<class Segment>
void Validate(Point start,Point goal,const std::vector<Point>& path,Segment line){
    Check(!path.empty()&&path.size()<=questnav::MaxWaypoints,"invalid waypoint count");
    for(const auto point:path){
        Check(std::hypot(double(point.x)-start.x,double(point.y)-start.y)<=questnav::MaxWaypointStep,"waypoint too far");
        Check(line(start,point),"waypoint crossed blocked terrain");
        start=point;
    }
    Check(start.x==goal.x&&start.y==goal.y,"path did not reach its intended approach");
}

void ContractCases(){
    const auto corridor=[](Point p){return p.x>=0&&p.x<20000&&p.y>=50&&p.y<=150;};
    const auto inCorridor=[&](Point a,Point b){return Line(corridor,a,b);};
    const Point start{50,50},end{19950,50};
    const auto fine=FindQuestPath(start,{end},0,0,20000,400,corridor,inCorridor,true);
    Validate(start,end,fine,inCorridor);

    const auto corner=[](Point p){return (p.x<100)==(p.y<100);};
    const auto aroundCorner=[&](Point a,Point b){return Line(corner,a,b);};
    Check(FindQuestPath(start,{{150,150}},0,0,200,200,corner,aroundCorner,true).empty(),"cut a blocked diagonal");
    Check(FindPath({-1,50},start,0,0,200,200,corner).empty(),"accepted a coordinate outside the atlas");

    const auto openSide=[](Point p){return p.x<360||p.x>440;};
    const auto acrossWall=[&](Point a,Point b){return Line(openSide,a,b);};
    Check(FindPath({200,200},{600,200},0,0,800,400,openSide,400,acrossWall).empty(),"coarse edge crossed a thin wall");
}

void OriginalRoutes(const char* grid){
    Shinsoo map;
    std::ifstream file(grid,std::ios::binary);
    map.solid.assign(std::istreambuf_iterator<char>(file),{});
    Check(map.solid.size()==std::size_t(Shinsoo::Columns)*Shinsoo::Rows,"incorrect Shinsoo attribute grid");
    const auto walk=[&](Point p){return map.Free(p);};
    const auto line=[&](Point a,Point b){return Line(walk,a,b);};
    const Point start{450300,905000};
    // The exact approach tiles deduced from the server's NPC coordinates
    // and its 230-unit interaction offset.
    for(const Point goal:{Point{499050,956850},Point{445050,928450},Point{442150,936250}}){
        auto now=questnav::PathClock::now();
        auto path=FindQuestPath(start,{goal},Shinsoo::BaseX,Shinsoo::BaseY,Shinsoo::Width,Shinsoo::Height,walk,line,true);
        const auto elapsed=std::chrono::duration<double,std::milli>(questnav::PathClock::now()-now).count();
        Validate(start,goal,path,line);
        std::cout<<"PASS Shinsoo "<<goal.x<<','<<goal.y<<" points="<<path.size()<<" ms="<<elapsed<<'\n';
    }
}

}

int main(int argc,char** argv){
    try {
        Check(argc==2,"provide the exported Shinsoo grid");
        ContractCases();
        OriginalRoutes(argv[1]);
        std::cout<<"PASS route bounds, fine fallback, corner checks, and original Shinsoo collision\n";
        return 0;
    }catch(const std::exception& error){
        std::cerr<<"FAIL "<<error.what()<<'\n';
        return 1;
    }
}
