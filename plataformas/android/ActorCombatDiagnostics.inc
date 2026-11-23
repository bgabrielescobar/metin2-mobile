    void ActorCombatDiagnostics(std::ostringstream& json)const{
        const auto selected=game.Actors().find(game.Target().requestedVid);
        const auto* target=selected!=game.Actors().end()&&m2::net::IsSelectableActorType(selected->second.type)?&selected->second:nullptr;
        const auto model=target?actorRaces.find(target->race):actorRaces.end();
        json<<",\"target_actor_race\":"<<(target?target->race:0)<<",\"target_actor_model\":"<<Quote(model!=actorRaces.end()?model->second:"")
            <<",\"actor_combat_samples\":[";
        // Private QA diagnostics only: at most sixteen nearby monsters, without
        // player names, account data or VIDs. The selected monster comes first.
        if(qaTerrainControls&&terrainScene.Ready()){
            const auto& terrain=terrainScene.Center();const auto now=m2::net::GameClient::ActorTimeMs();
            struct Sample {const m2::net::GameActor* actor;float distance;};std::vector<Sample> candidates;
            for(const auto& [vid,actor]:game.Actors()){
                if(!m2::net::IsCombatTargetType(actor.type)||!actorRaces.count(actor.race))continue;
                const auto pose=m2::net::GameClient::SampleActorAt(actor,now);
                const auto distance=std::hypot(pose.x-terrain.baseX-localPosition.x,pose.y-terrain.baseY-localPosition.y);
                if(distance<=5500)candidates.push_back({&actor,vid==game.Target().requestedVid?-1.f:distance});
            }
            std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.distance==b.distance?a.actor->vid<b.actor->vid:a.distance<b.distance;});
            bool comma=false;unsigned count=0;
            for(const auto& candidate:candidates){if(count++>=16)break;const auto& actor=*candidate.actor;
                const auto& key=actorRaces.at(actor.race);const auto pose=m2::net::GameClient::SampleActorAt(actor,now);
                const auto motion=m2::model::SampleActorMotion(actor,pose,now,actorAssets.at(key).durations);
                const auto age=std::uint32_t(now-actor.attackStartedMs);
                if(comma)json<<',';comma=true;
                json<<"{\"key\":"<<Quote(key)<<",\"race\":"<<actor.race<<",\"selected\":"<<(actor.vid==game.Target().requestedVid?"true":"false")
                    <<",\"attack_serial\":"<<actor.attackSerial<<",\"hit_serial\":"<<actor.hitSerial<<",\"attack_age_ms\":"<<(age<=0x7fffffffu?age:0)
                    <<",\"attack_speed\":"<<actor.attackSpeed<<",\"move_function\":"<<unsigned(actor.moveFunction)<<",\"move_argument\":"<<unsigned(actor.moveArgument)
                    <<",\"duration_ms\":"<<actor.durationMs<<",\"moving\":"<<(pose.moving?"true":"false")<<",\"walking\":"<<(pose.walking?"true":"false")
                    <<",\"dead\":"<<(actor.dead?"true":"false")<<",\"stunned\":"<<(actor.stunned?"true":"false")
                    <<",\"motion\":"<<Quote(m2::model::ActorMotionName(motion.motion))<<",\"sample_seconds\":"<<motion.seconds<<'}';
            }
        }
        json<<']';
    }
