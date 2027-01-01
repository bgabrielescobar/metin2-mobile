"""Compare the compiled mobile sword table to the original PC motion windows."""
import json
import struct
import re
import sys
from pathlib import Path
from combo_assets import GAME, PROJECT, RACES, block, disk_path, sha, CLIPS, TWO_HAND_CLIPS


def compare(path):
    fields = ("MotionDuration", "AttackingStartTime", "PreInputTime", "DirectInputTime", "InputLimitTime")
    root=PROJECT/"dependencias/combos-android"
    manifest=json.loads((root/"manifest.json").read_text("utf8"))
    assets={entry["path"]:entry["sha256"] for entry in manifest["source_inputs"]}
    files={entry["file"]:entry["sha256"] for entry in manifest["files"]}
    pc=(GAME/"client-src/src/GameLib/ActorInstanceMotion.cpp").read_bytes()
    if b"return pGrannyMotion->GetDuration();" not in pc:
        raise ValueError("Review PC duration source")
    result = {}
    for line in Path(path).read_text().splitlines():
        race, style, number, *times = line.split()
        _, pack, job = RACES[int(race)]
        mode = ("onehand_sword", "twohand_sword")[int(style)]
        name = f"{pack}/{job}/{mode}/combo_{int(number):02}.msa"
        msa=disk_path("ymir work/"+name)
        for original in (msa,msa.with_suffix(".gr2")):
            if sha(original)!=assets[original.relative_to(GAME).as_posix()]:
                raise ValueError(original)
        data = msa.read_text(encoding="utf-8-sig")
        expected = [float(re.search(r"\b"+key+r"\s+([\d.]+)",data)[1]) for key in fields]
        # PC uses Granny clip duration. The female third MSA lists the male duration.
        clip=(CLIPS if style=="0" else TWO_HAND_CLIPS)[int(number)-1]
        file=f"race{race}/{clip}.m2bones"
        if sha(root/file)!=files[file]:
            raise ValueError(file)
        expected[0]=struct.unpack_from("<f",(root/file).read_bytes(),24)[0]
        if not expected[1]:
            event = block(data,"Event01")
            if not re.search(r"MotionEventType\s+4\b",event):
                raise ValueError(name)
            expected[1] = float(re.search(r"StartingTime\s+([\d.]+)",event)[1])
        if len(times)!=5 or name in result:
            raise ValueError(name)
        result[name] = dict(zip(fields, (abs(float(x)-y) for x,y in zip(times,expected))))
    if len(result)!=16:
        raise ValueError("Incomplete sword table")
    return result


def verified(path, digest):
    report=json.loads((path/"resultado-world-live-android.json").read_text("utf8"))
    if not (report["success"] and report["android_used"] and report["android_qa_gate_removed"]
            and report["temporary_accounts_characters_indexes_removed"] and not report["credentials_persisted"]
            and report["apk_sha256"]==digest and (path/"model.txt").read_text().strip()=="SM-S731B"):
        raise ValueError(path)
    return report["results"]


def read_combo(path,digest,hold):
    t=verified(path,digest)["android_target_enemy"]["combo_test"]
    touch=t["real_touch_events"]
    if not (t["reentry_verified"] and t["linked_input_verified"] and t["weapon_body_synchronized"]
            and t["stage_mask"]==t["sync_mask"]==t["render_mask"]==touch["stage_mask"]==15
            and t["attacks_sent"]==t["motions_sent"]==t["selected_contacts"]==4
            and t["other_contacts"]==0 and t["target_damage_packets"]>0 and t["initial_hp"]==100
            and touch["touches"]==(1 if hold else 4) and bool(touch.get("held"))==hold):
        raise ValueError(path)
    return {k:t[k] for k in ("target_damage_packets","selected_contacts","other_contacts","real_touch_events",
                              "accepted_buffered_inputs","reentry_verified","enemy_deaths")}


def packet_contract():
    pc=GAME/"client-src/src/UserInterface"
    definitions=(pc/"Packet.h").read_text("latin1")
    net=(pc/"PythonNetworkStreamPhaseGame.cpp").read_text("latin1")
    mobile=(PROJECT/"compartido/src/OffensiveSkillClient.inc").read_text("utf8")
    codes={}
    for key in ("ATTACK","USE_SKILL","SHOOT"):
        code=re.search(r"\b"+key+r"\s*=\s*(0x[0-9A-Fa-f]+)",definitions)[1]
        if code not in mobile:
            raise ValueError(key)
        codes[key]=code
    for source,fields in ((net,("UseSkillPacket.dwVnum = dwSkillIndex","UseSkillPacket.dwTargetVID = dwTargetVID","kPacketShoot.bType=uSkill")),
                          (mobile,("Write32(use+4,rule.id)","Write32(use+8,victim)","shot[4]=static_cast<unsigned char>(rule.id)"))):
        if not all(field in source for field in fields):
            raise ValueError("Skill packet layout changed")
    return codes


def read_cycle(path,digest):
    t=verified(path,digest)["android_target_enemy"]["life_loot_test"]
    if not all(t[k] is True for k in ("natural_drop_received","ground_draw_verified",
        "ground_visual_delete_verified","paired_receipt_verified","ui_pickup_verified",
        "death_packet_verified","early_request_kept_dead","revival_confirmed","reentry_verified")):
        raise ValueError(path)
    if t["revived_hp"]<=0 or t["own_death_packets"]<1 or t["revival_sent"]<2:
        raise ValueError("Death/restart")
    mobile=(PROJECT/"compartido/src/WorldActionsClient.inc").read_text("utf8")
    pc=GAME/"client-src/src/UserInterface"
    if not (re.search(r"ITEM_PICKUP\s*=\s*0x0505",(pc/"Packet.h").read_text("latin1"))
            and "0x0505" in mobile and "Write32(p.data()+4,vid)" in mobile
            and "/restart_here" in mobile and "/restart_here" in
            (GAME/"client/assets/root/uirestart.py").read_text("latin1")):
        raise ValueError("Pickup/restart protocol")
    return {k:v for k,v in t.items() if type(v) in (int,bool)}


def read_skill(path,digest):
    t=verified(path,digest)["android_world"]["projectile"]
    pc=(GAME/"client/assets/root/playersettingmodule.py").read_text("latin1")
    job=("WARRIOR","ASSASSIN","SURA","SHAMAN")[t["job"]]
    group=t["group"]
    body=re.search(r"JOB_"+job+r"\s*:\s*\{([^}]+)",pc)[1]
    row=re.search(r"\b"+str(group)+r"\s*:\s*\(([^)]+)",body)[1]
    skills=[int(n) for n in row.split(",") if n.strip()]
    if not (group in (1,2) and 0<=t["slot"]<len(skills)
            and skills[t["slot"]]==t["skill"]==t["offensive_skill_id"]
            and t["level"]==1 and t["points"]==3 and t["offensive_mana_observed"]
            and t["offensive_casts_sent"]==1 and t["offensive_synced_draws"]>0
            and t["offensive_positive_damage_events"]>0 and not t["offensive_active"]
            and (t["offensive_shots_sent"]==1 if t["skill"]!=2 else
                 t["offensive_hits_sent"]>0 and t["offensive_shots_sent"]==0)):
        raise ValueError(path)
    return {k:t[k] for k in ("job","group","skill","slot","offensive_shots_sent","offensive_hits_sent",
                              "offensive_synced_draws","offensive_positive_damage_events")}


if __name__=="__main__":
    data=compare(sys.argv[1])
    if any(not d<=.0000011 for row in data.values() for d in row.values()):
        raise SystemExit("Motion mismatch")
    output={"timings":data,"packets":packet_contract()}
    if len(sys.argv)>2:
        folder=Path(sys.argv[1]).parent
        digest=sha(PROJECT/"entregas/Metin2-Base-Android.apk")
        output.update(apk=digest,combos={},skills={})
        for spec in sys.argv[2:]:
            mode,name=spec.split("=",1)
            if mode=="cycle":output["life_loot"]=read_cycle(folder/name,digest)
            elif mode=="skill":output["skills"][name]=read_skill(folder/name,digest)
            elif mode in ("hold","taps"):output["combos"][mode]=read_combo(folder/name,digest,mode=="hold")
            else:raise ValueError(mode)
        output["doctrines"]=len({(t["job"],t["group"]) for t in output["skills"].values()})
    print(json.dumps(output,indent=2))
