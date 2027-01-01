"""Recheck archived Samsung runs against PC map data and native LAN captures."""
import json
from pathlib import Path
from statistics import median

import region_assets
from portal_live_smoke import EXTRA_PORTALS, PORTALS

BUILD = Path(__file__).resolve().parents[1] / "build"
QA = BUILD / "qa306"
APKS = {
    253: "18be67edf618e324f5995653b304d2036599f4f1ba60561480396840ebf9ec0c",
    264: "02215c6a413654f92f4892752de3d93c4696cfac251f374a18dafd552bf99576",
}


def require(condition, context):
    if not condition:
        raise ValueError(context)


def run_result(path, version=None):
    report = json.loads(path.read_bytes())
    require(report["success"] and report["temporary_accounts_characters_indexes_removed"]
            and report["cleanup_results"] == [True], path)
    if version is None:
        return report["results"]["host_world"]
    require(report["android_qa_gate_removed"] and report["apk_sha256"] == APKS[version], path)
    return report["results"]["android_world"]


def benchmark(version):
    result = run_result(BUILD / f"comparison-{version}.json", version)
    samples = [json.loads(line) for line in
               (QA / f"samples-{version}.jsonl").read_bytes().splitlines()]
    first, last = samples[0], samples[-1]
    require(last == result["last_sample"] and last["seconds"] >= 90
            and first["seconds"] < 5 and len(samples) >= 9, version)
    require(all(s["map"] == "metin2_map_a1" and s["pid"] == first["pid"]
                and s["pss_kib"] > 0 for s in samples), version)
    for a, b in zip(samples, samples[1:]):
        require(0 < b["seconds"] - a["seconds"] < 15 and b["draws"] > a["draws"], version)
    stable = [s["pss_kib"] / 1024 for s in samples if s["seconds"] >= 10]
    return dict(samples=len(samples), seconds=last["seconds"],
                median_mib=median(stable), peak_sample_mib=max(s["pss_kib"] for s in samples)/1024,
                draws_per_second=(last["draws"] - first["draws"])/(last["seconds"] - first["seconds"]))


def crossings():
    rows = list(region_assets.client_index())
    maps = {row["id"]: row["name"] for row in rows}
    routes = list(region_assets.portals(rows))
    require(len(routes) == 65 and len(maps) == 69 and len(EXTRA_PORTALS) == 8, "atlas")
    tests = {**EXTRA_PORTALS, **{k: PORTALS[k] for k in ("warp-10016", "warp-10028")}}
    for name, portal in tests.items():
        x, y, origin = portal.start
        route, = [r for r in routes if r["origin"] == origin and r["start"] == [x, y]]
        goal = route["goal"]
        if name == "extra-flame":
            require(route["warp"] == 10061 and goal == [460800, 1049600], name)
            goal = [469800, 1057400]  # Safe Town.txt entry in the isolated channel only
        require(goal == list(portal.destination), name)
        folder = "qa256"
        if name in EXTRA_PORTALS:
            folder = "qa305/corrected" if name == "extra-flame" else "qa305/lan"
        host = run_result(BUILD / folder / (name + ".json"))
        require(host["position"]["server_position_verified"]
                and [host["start_x"], host["start_y"]] == [x, y]
                and [host["observed_x"], host["observed_y"]] == goal
                and host["destination_port"] == portal.destination_port, name)
        path = QA / "samsung" / (name + ".json")
        first = json.loads(path.read_bytes())
        if not first["success"]:
            require(first["android_qa_gate_removed"] and first["cleanup_results"] == [True]
                    and first["temporary_accounts_characters_indexes_removed"]
                    and first["apk_sha256"] == APKS[264], name)
            path = QA / "retry" / path.name
        phone = run_result(path, 264)
        target = maps[route["destination"]]
        require(phone["start_map"] == origin and phone["arrival"] == goal
                and phone["map_name"] == target, name)
        require(all(phone[k] for k in ("secure", "terrain_loaded", "world_entered",
                                       "character_loaded", "main_character_ready"))
                and phone["scene_cells"] > 0 and phone["character_draws"] > 0, name)
        if name in EXTRA_PORTALS:
            group = "phone" if origin < 74 else "returns"
            emulator = run_result(BUILD / "qa305" / group / (name + ".json"), 264)
            for field in ("local_height", "arrival", "map_name", "objects_ready", "trees_ready"):
                require(phone[field] == emulator[field], (name, field))
        yield dict(route=name, first_error=first.get("error_code"), origin=origin, destination=route["destination"],
                   map=target, arrival=goal, height=phone["local_height"])


if __name__ == "__main__":
    summary = dict(benchmarks={v: benchmark(v) for v in APKS}, crossings=list(crossings()))
    print(json.dumps(summary, indent=2))
