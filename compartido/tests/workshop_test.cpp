#include <m2/net/GameClient.h>
#include <iostream>
#include <stdexcept>
using namespace m2::net;
void Check(bool ok,const char* detail){if(!ok)throw std::runtime_error(detail);}
int main(){
    try{
    Check(std::size(Recipes)==107&&SmithItem(10)&&!SmithItem(50721)&&!SmithItem(19),"regular smith and artisan catalog");
    Check(SmithItem(10,20044)&&!SmithItem(10,20045)&&!SmithItem(10,20091),"weapon specialist");
    Check(SmithItem(11200,20045)&&SmithItem(13000,20045)&&!SmithItem(14000,20045)&&SmithItem(14000,20046),"armor and jewelry");
    Check(SmithItem(149,20091)&&!SmithItem(149),"advanced equipment");
    Check(std::size(ScrollItems)==19&&!WorkshopRule(ScrollItems,10),"scroll catalog");
    const auto& war=*WorkshopRule(ScrollItems,71021);
    const auto& memo=*WorkshopRule(ScrollItems,70027);
    const auto& four=*WorkshopRule(SmithItems,14);
    Check(war.Type()==5&&war.Accepts(*WorkshopRule(SmithItems,13))&&!war.Accepts(four)&&war.Chance(90,3)==100,"war scroll cap");
    Check(memo.Accepts(four)&&!memo.Accepts(*WorkshopRule(SmithItems,15))&&memo.Chance(33,4)==100,"exact grade");
    Check(WorkshopRule(ScrollItems,25041)->Type()==3&&WorkshopRule(ScrollItems,25041)->Chance(64,5)==64,"magic stone");
    Check(WorkshopRule(ScrollItems,71032)->Chance(60,7)==25&&WorkshopRule(ScrollItems,70039)->Chance(60,8)==20,"local odds");
    Check(!WorkshopRule(ScrollItems,25040)->Accepts(*WorkshopRule(SmithItems,149)),"blocked set");
    for(const auto& gear:SmithItems){
        Check(WorkshopRule(SmithItems,gear.item)==&gear&&SmithItem(gear.item,gear.specialist),"sorted equipment");
        for(const auto& scroll:ScrollItems)Check(scroll.Chance(50,gear.grade)<=100,"bounded chance");
    }
    Check(SmithItem(10,20074)&&SmithItem(11200,20075)&&SmithItem(14000,20076),"tower categories");
    Check(!SmithItem(10,20075)&&!SmithItem(149,20074)&&!SmithItem(14000,20074),"tower restrictions");
    const auto& sword=*WorkshopRule(SmithItems,10);
    const auto& six=*WorkshopRule(SmithItems,16);
    Recipe tower{20074,11,1,90,600,0};
    Check(SmithTerms(tower,sword,false)&&tower.chance==100,"tower chance");
    tower.chance=95;
    Check(SmithTerms(tower,sword,false)&&tower.chance==100,"tower cap");
    tower.size=1;
    Check(!SmithTerms(tower,sword,false),"no tower materials");
    Recipe free{20016,17,1,50,0,1,{{30053,1}}};
    Check(!SmithTerms(free,six,true),"zero scroll fee unsafe");
    auto high=six;high.level=21;
    Check(!SmithTerms(free,high,false),"quest level limit");
    Check(SmithTerms(free,six,false)&&free.size==0&&free.chance==50,"free does not guarantee success");
    Recipe paid{20016,17,1,50,30000,1,{{30053,1}}};
    GameInventory stock;
    Check(!WorkshopAffordable(stock,paid,30000),"missing ingredient");
    auto& ingredient=stock.items[{1,2}];ingredient.vnum=30053;ingredient.count=1;
    Check(!WorkshopAffordable(stock,paid,29999)&&WorkshopAffordable(stock,paid,30000),"exact balance");
    paid.materials[1]=paid.materials[0];paid.size=2;
    Check(!WorkshopAffordable(stock,paid,30000),"no double spend");
    const int arrivals[][2]={{216500,727000},{217400,704000},{218200,680300},{241700,728500},{241700,705700},
        {242200,682300},{263800,729400},{263800,705900},{263800,681100}};
    for(unsigned i=0;i<9;++i){
        Check(TowerRoom(arrivals[i][0],arrivals[i][1])==i+1,"server floor arrival");
        Check(TowerLanding(arrivals[i][0],arrivals[i][1])==(i>=6),"overlap only on upper transfers");
    }
    Check(!TowerRoom(590800,111000)&&!TowerRoom(281600,681100),"tower bounds");
    Check(TowerKey(5,20073,50084)&&TowerKey(8,20366,30304),"key destinations");
    Check(!TowerKey(8,20366,30303)&&!TowerKey(5,20366,30304)&&!TowerKey(5,20073,30304),"false and mismatched keys");
    Check(TowerTargetInRange(3600,0)&&!TowerTargetInRange(0,-5000)&&
          !TowerTargetInRange(3600,-3600)&&TowerTargetInRange(-3000,3000),"server selection range");
    for(unsigned room=2;room<=9;++room)
        for(const auto& p:TowerSearch[room])
            Check(TowerRoom(204800+100*p.x,665600+100*p.y)==room,"room landmarks");
    Check(TowerPriority(3,1091,true,false,false)<TowerPriority(3,1033,true,false,false),"king first");
    Check(TowerPriority(3,1091,true,true,false)==TowerPriority(3,1033,true,true,false),"closest mode");
    Check(TowerPriority(5,20073,false,false,true)<TowerPriority(5,1001,true,false,true),"seal with key");
    Check(TowerPriority(5,20073,false,false,false)>TowerPriority(5,1001,true,false,false),"farm without key");
    Check(TowerPriority(8,1040,true,false,false)<TowerPriority(8,1041,true,false,false),"key carrier");
    Check(TowerPriority(4,1001,true,false,false)==99 && TowerPriority(10,1093,true,false,false)==99,"ignore unrelated");
    Check(TowerZoneCount(5)==5&&TowerZoneCount(6)==4&&!TowerZoneCount(10),"tower zone count");
    Check(TowerZone(5,4).x==421&&TowerZone(5,4).y==452&&!TowerZone(6,4).x,"fifth seal");
    Check(TowerPriority(5,1062,true,false,false)<TowerPriority(5,1001,true,false,false),"eligible key kill");
    Check(TowerPriority(5,20073,false,false,true)<TowerPriority(5,1062,true,false,true),"deliver first");
    Check(!TowerAscentAllowed(74)&&TowerAscentAllowed(75)&&TowerAscentAllowed(99),"floor seven level");
    for(unsigned smith=20074;smith<=20076;++smith){
        Check(TowerPriority(6,1092,true,false,false)<TowerPriority(6,smith,false,false,false),"king before smith");
        Check(TowerPriority(6,smith,false,false,false)<TowerPriority(6,1062,true,false,false),"smith after king");
    }
    Check(TowerLootPriority(7,30302)<TowerLootPriority(7,30300),"map before chest");
    Check(TowerLootPriority(5,50084)==0&&TowerLootPriority(8,30304)==0,"real tower keys");
    Check(TowerLootPriority(8,30303)==99&&TowerLootPriority(6,30302)==99&&TowerLootPriority(7,1)==99,"ignore false and unrelated drops");
    GameClient disconnected;
    Check(!disconnected.GiveTowerKey(1,2,InventoryItem{}),"no key without world");
    Check(!disconnected.AskSmith(1,0,InventoryItem{})&&!disconnected.PrepareCraft(0)&&!disconnected.ConfirmWorkshop(0),"workshop requires world");
    {
        GameInventory bag;
        Recipe r{20017,50816,100,70,100,2,{{50804,100},{50726,1}}};
        auto& a=bag.items[{1,1}];a.vnum=50804;a.count=140;
        auto& b=bag.items[{1,2}];b.vnum=50804;b.count=60;
        auto& c=bag.items[{1,3}];c.vnum=50726;c.count=3;
        Check(WorkshopBudget(bag,r,300).attempts==2,"budget combines stacks and uses limiting ingredient");
        Check(WorkshopBudget(bag,r,150).attempts==1,"fee limits attempts");
        auto low=WorkshopBudget(bag,r,75);
        Check(!low.attempts&&low.missingGold==25,"exact Yang shortage");
        r.fee=0;
        Check(WorkshopBudget(bag,r,0).attempts==2,"free craft with zero balance");
        r.materials[1]={50804,120};
        auto repeated=WorkshopBudget(bag,r,0);
        Check(!repeated.attempts&&repeated.missingItem==50804&&repeated.missingUnits==20,"shared ingredients counted once");
        r.materials[1].count=0;
        Check(!WorkshopBudget(bag,r,200).attempts,"ignore malformed zero quantity");
        r.size=9;Check(!WorkshopBudget(bag,r,200).attempts,"reject invalid size");
    }
    for(const auto& recipe:Recipes){
        GameInventory inv;
        std::vector<unsigned> slots;
        Check(!WorkshopPlan(inv,recipe,slots),"empty workshop");
        unsigned cell=0;
        for(unsigned i=0;i<recipe.size;i++){
            auto material=recipe.materials[i];
            if(material.count>1){
                auto& split=inv.items[{1,std::uint16_t(cell++)}];split.vnum=material.vnum;split.count=1;--material.count;
            }
            auto& stack=inv.items[{1,std::uint16_t(cell++)}];stack.vnum=material.vnum;stack.count=std::uint8_t(material.count);
        }
        Check(WorkshopPlan(inv,recipe,slots)&&slots.size()==cell,"ordered recipe and split stacks");
        Check(WorkshopBudget(inv,recipe,recipe.fee).attempts==1,"catalog budget");

        inv.items[{1,274}]=inv.items.at({1,0});inv.items.erase({1,0});
        Check(!WorkshopPlan(inv,recipe,slots),"never spend equipped items");
        Check(WorkshopBudget(inv,recipe,recipe.fee).attempts==0,"budget excludes equipped items");
    }

    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    return 0;
}
