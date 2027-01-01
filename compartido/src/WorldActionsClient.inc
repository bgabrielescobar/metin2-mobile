    void ResetWorldActions(){clearTargetAfterRevival=false;ground={};revival={};worldActionFrames.clear();pickupVid=pickupVnum=pickupCount=pickupNotifiedAmount=0;pickupGold=0;lastPickup=lastPickupConfirmed=lastRevival={};revivalClose=revivalPosition=0;}
    bool WorldActionReady()const{return state==GameState::World&&cipher.active&&world.mainCharacterReady&&world.pointsReady;}
    bool GroundPacket(std::uint16_t header,const unsigned char* p){
        if(header==0x0515){
            GroundItem item;item.x=Signed32(p+4);item.y=Signed32(p+8);item.z=Signed32(p+12);item.vid=Read32(p+16);item.vnum=Read32(p+20);
            if(!item.vid||!item.vnum){Fail("PROTOCOL_ERROR","Objeto del suelo incompatible.");return false;}
            if(ground.pending&&pickupVid==item.vid){ground.pending=false;++ground.invalidated;}
            if(ground.items.size()>=2048&&!ground.items.count(item.vid)){++ground.dropped;return true;}
            ground.items[item.vid]=item;++ground.added;++ground.revision;return true;
        }
        const auto vid=Read32(p+4);const auto found=ground.items.find(vid);
        if(header==0x0516){
            if(ground.pending&&vid==pickupVid)ground.removedPending=true;
            if(found!=ground.items.end()){ground.items.erase(found);++ground.removed;++ground.revision;}else ++ground.unknown;
        }else{
            std::string owner;if(!Text(p+8,65,owner,false)){Fail("PROTOCOL_ERROR","Propietario del objeto incompatible.");return false;}
            if(found==ground.items.end()){++ground.unknown;return true;}
            found->second.ownership=owner.empty()?GroundOwnership::Free:owner==world.name?GroundOwnership::Mine:GroundOwnership::Other;
            ++ground.ownershipUpdates;++ground.revision;
            if(ground.pending&&pickupVid==vid&&found->second.ownership==GroundOwnership::Other){ground.pending=false;++ground.invalidated;}
        }
        return true;
    }
    bool PickUpItem(std::uint32_t vid){
        const auto found=ground.items.find(vid);const auto now=Clock::now();
        if(!WorldActionReady()||combat.dead||combat.stunned||world.points[5]<=0||movement.moving||ground.pending||revival.pending||
           skills.pending||SkillCastMs()||inventory.action.pending||!inventory.ready||npc.shop.open||npc.dialogue.visible||npc.awaitingReply||npc.answerPending||npc.shopClosing||
           found==ground.items.end()||found->second.ownership==GroundOwnership::Other||
           (ground.requestsQueued&&now-lastPickup<std::chrono::milliseconds(500)))return false;
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x,y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        if(std::hypot(double(found->second.x)-x,double(found->second.y)-y)>250)return false;
        std::array<unsigned char,8> p{};Write16(p.data(),0x0505);Write16(p.data()+2,p.size());Write32(p.data()+4,vid);
        if(!Queue(p.data(),p.size()))return false;
        worldActionFrames.push_back({output.size(),0});ground.pending=true;ground.removedPending=false;++ground.requestsQueued;++ground.revision;
        pickupVid=vid;pickupVnum=found->second.vnum;pickupGold=world.points[11];pickupCount=InventoryItemCount(inventory,pickupVnum);
        pickupNotifiedAmount=0;lastPickup=now;lastPickupConfirmed={};return true;
    }
    void PickupNotification(const unsigned char* packet){
        if(!pickupVid||pickupVnum==1||Read32(packet+4)!=pickupVnum||!packet[8]||packet[9]!=0||
           pickupNotifiedAmount||inventory.action.pending)return;
        const bool recentlyConfirmed=lastPickupConfirmed!=Clock::time_point{}&&
            Clock::now()-lastPickupConfirmed<=std::chrono::milliseconds(500);
        if(!ground.pending&&!recentlyConfirmed)return;
        const auto total=InventoryItemCount(inventory,pickupVnum);
        if(total<=pickupCount)return;
        // ITEM_GET follows the inventory updates for this pickup. Its count
        // can be the entire merged stack, so use the difference instead.
        pickupNotifiedAmount=total-pickupCount;
        if(recentlyConfirmed&&ground.lastReward.vid==pickupVid){
            ground.lastReward.amount=pickupNotifiedAmount;
            ground.recentRewards.back().amount=pickupNotifiedAmount;
            ++ground.revision;
        }
    }
    bool RequestRevival(bool town){
        const auto now=Clock::now();
        if(!WorldActionReady()||!combat.dead||revival.pending||(revival.requestsQueued&&now-lastRevival<std::chrono::seconds(2)))return false;
        constexpr char here[]="/restart_here",base[]="/restart_town";
        static_assert(sizeof(here)==sizeof(base));
        std::array<unsigned char,5+sizeof(here)> p{};
        Write16(p.data(),0x0601);Write16(p.data()+2,p.size());
        std::memcpy(p.data()+5,town?base:here,sizeof(here));
        if(!Queue(p.data(),p.size()))return false;
        revival.atTown=town;
        CancelMeleeCombo();worldActionFrames.push_back({output.size(),1});revival.pending=true;++revival.requestsQueued;++revival.revision;
        revivalClose=revival.closeCommands;revivalPosition=world.positionUpdates;lastRevival=now;return true;
    }
    void CheckWorldActions(){
        if(ground.pending&&ground.removedPending){
            const bool received=pickupVnum==1?world.points[11]>pickupGold:InventoryItemCount(inventory,pickupVnum)>pickupCount;
            if(received){
                const auto amount=pickupVnum==1?std::uint32_t(std::int64_t(world.points[11])-pickupGold):pickupNotifiedAmount;
                ground.lastReward={pickupVid,pickupVnum,amount};
                constexpr std::size_t historyLimit=20;
                if(ground.recentRewards.size()==historyLimit)ground.recentRewards.pop_front();
                ground.recentRewards.push_back(ground.lastReward);
                lastPickupConfirmed=Clock::now();
                ground.pending=false;++ground.rewardsObserved;++ground.revision;
            }
        }
        if(revival.pending&&revival.closeCommands>revivalClose&&world.positionUpdates>revivalPosition&&world.pointsReady&&world.points[5]>0&&!combat.dead&&!combat.stunned){
            revival.pending=false;++revival.confirmed;++revival.revision;
            if(clearTargetAfterRevival&&!target.requestedVid)SendTarget(0,true);
            clearTargetAfterRevival=false;
        }
    }
