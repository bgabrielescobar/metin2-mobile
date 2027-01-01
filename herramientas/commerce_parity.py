"""Cross-check PC source contracts and Android LAN results. No PC runtime implied."""
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def require(value, reason):
    if not value:
        raise ValueError(reason)


def pc_contract():
    pc = ROOT.parent / "client-src/src/UserInterface"
    ui = ROOT.parent / "client/assets/root"
    sources = {}

    def read(path, *patterns):
        raw = path.read_bytes()
        text = raw.decode("latin1")
        for pattern in patterns:
            require(re.search(pattern, text), f"{path.name} differs at {pattern}")
        sources[path.name] = hashlib.sha256(raw).hexdigest()
        return text

    packet = read(pc/"Packet.h")
    android = read(ROOT/"compartido/src/InventoryClient.inc",
                   r"1,8,7,0,1,1,static_cast<unsigned char>\(pos\)", "/vender quote ", "/vender confirm ",
                   "/inventario buy ", "/inventario sort", "SaleMatches", "SaleRemoved")
    for name, expected in (("ITEM_USE",0x501), ("ITEM_MOVE",0x504), ("SHOP",0x801)):
        value = re.search(r"\b"+name+r"\s*=\s*(0x[0-9a-fA-F]+)",packet)
        require(value and int(value[1],16)==expected, name)
        if name!="SHOP":
            require(f"0x{expected:04x}" in android,name)
    read(pc/"PythonNetworkStreamPhaseGameItem.cpp", "itemUsePacket.pos = pos", "itemMovePacket.change_pos = change_pos",
         "itemMovePacket.num = num", r"BYTE bCount=1;[\s\S]*?&bCount[\s\S]*?&bPos")
    read(ui/"uishop.py", "AnswerBuyItem", "SendShopBuyPacket")
    read(ui/"uimultisell.py", "MAX_STACKS=45", "CHUNK=8", " confirm %d", "def Preview")
    read(ui/"uiinventorytools.py", "/inventario buy %d", "/inventario sort")
    read(ROOT.parent/"server-src/src/game/shop_manager.cpp", "ParseSaleEntries", "GetInventoryItem", "quote.total", "SellBatchPreview")
    return sources


def verify(world, mode):
    npc = world["npc_test"]
    require(all(npc[k] is True for k in ("catalog_from_server_verified","item_details_verified","server_end_verified",
                                         "server_position_verified","modal_did_not_move_player")), "NPC")
    require((npc["shop_items"],npc["shop_missing_icons"],npc["shop_selected_vnum"],npc["shop_selected_price"],
             npc["shop_selected_count"])==(26,0,14000,500,1), "catalog")
    use = mode=="cons"
    t = world["consumables_test" if use else "inventory_test"]
    require(t["server_inventory_persistence_verified"] and t["rejected"]==t["timeouts"]==0, "persistence")
    require(t["final_items"]==t["persistence"]["inventory_items"] and
            t["final_yang"]==t["persistence"]["inventory_yang"], "session mismatch")
    if use:
        require(all(t[k] is True for k in ("cancel_without_consumption","all_rewards_received","movement_point_received",
            "level_guard_verified","full_recovery_guard_verified","red_potion_consumed","blue_potion_consumed","movement_potion_consumed"))
            and t["sent_by_kind"][8]==4 and t["move_speed_after"]>t["move_speed_before"], "consumables")
    else:
        n = 2 if mode=="batch" else 1
        require(all(t[k] is True for k in ("purchase_received","equip_received","unequip_received","move_received",
                "sale_quote_verified","sale_received","expansion_received","sort_received","roundtrip_content_preserved")), "inventory")
        require(t["sent_by_kind"][3:6]==[n,n,1] and t["sale_payout"]==475*n and t["final_capacity"]==110
                and t["final_yang"]==10000-500*n+475*n-5000, "balance")
        if n==2:
            require(t["batch_cancel_checked"], "cancel")
    return {k:t[k] for k in ("completed","final_yang","final_capacity","sent_by_kind","rejected","timeouts")}


if __name__=="__main__":
    report={"source_sha256":pc_contract(), "samples":[]}
    for arg in sys.argv[1:]:
        mode,path=arg.split("=",1)
        require(mode in ("cons","single","batch"),"mode")
        source=Path(path)
        sample=json.loads(source.read_text("utf8"))
        integrity={}
        if "results" in sample:
            require(all(sample[k] is True for k in ("success","android_used","android_qa_gate_removed",
                        "temporary_accounts_characters_indexes_removed")) and sample["credentials_persisted"] is False, "cleanup")
            require(re.fullmatch("[a-f0-9]{64}",sample["apk_sha256"]), "missing package digest")
            integrity["apk_sha256"]=sample["apk_sha256"]
            integrity["device"]=(source.parent/"model.txt").read_text("utf8").strip()
            integrity["version"]=(source.parent/"package.txt").read_text("utf8").split("versionName=")[-1].strip()
            sample=sample["results"]["android_target_npc"]
            key="consumables_test" if mode=="cons" else "inventory_test"
            saved=json.loads((source.parent/"world-state-npc.json").read_text("utf8"))
            require(saved[key]==sample[key],"inconsistent session snapshots")
        report["samples"].append(dict(mode=mode,**integrity,**verify(sample,mode)))
    print(json.dumps(report,indent=2))
