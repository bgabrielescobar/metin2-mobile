"""Validate the two A1 walks and compare timed Samsung samples with the 264 baseline."""
import json
from pathlib import Path
from statistics import median

from terrain_phone_smoke import pc_ground

BUILD = Path(__file__).resolve().parents[1]/"build"
QA = BUILD/"qa307"


def check(valid, reason):
    if not valid:
        raise ValueError(reason)


def report(name, digest):
    data = json.loads((BUILD/name).read_bytes())
    check(data["success"] and data["apk_sha256"] == digest and data["android_qa_gate_removed"]
          and data["temporary_accounts_characters_indexes_removed"] and data["cleanup_results"] == [True], name)
    return data["results"]["android_world"]


def metrics(rows):
    stable = [r["pss_kib"]/1024 for r in rows if r["seconds"] >= 10]
    first, last = rows[0], rows[-1]
    return dict(count=len(rows), seconds=last["seconds"], median_mib=median(stable),
                sample_max_mib=max(r["pss_kib"] for r in rows)/1024,
                draws_sec=(last["draws"]-first["draws"])/(last["seconds"]-first["seconds"]))


def check_version(v, folder):
    digest = json.loads((BUILD/folder/"resultado-android.json").read_bytes())["apk"]["sha256"]
    walk = report(f"stream307-{v}.json", digest)
    path = walk["streaming_test"]
    movement = walk["movement_test"]
    check(path["same_session"] and path["gpu_cache_reused"] and path["cpu_gpu_window_verified"]
          and path["initial_cells"] == path["final_cells"] == 9 and path["start_cell"] == [1, 2]
          and path["end_cell"] == [2, 2] and path["evicted_cells"] == path["uploaded_cells"] == 3
          and movement["server_position_verified"] and walk["back_cancels_session"], v)
    ends = [(movement["start_x"], movement["start_y"]), (walk["local_x"], walk["local_y"])]
    grounds = [pc_ground(*p) for p in ends]
    if v == 265:
        check(len(walk["pc_comparison"]) == 2, "missing heights")
        for pair, ground, row in zip(ends, grounds, walk["pc_comparison"]):
            check(pair == (row["x"], row["y"]) and abs(ground-row["android_height"]) <= .25
                  and row["shapes"] == 1334 and not row["blocks"], "terrain mismatch")
    run = report(f"comparison-{v}.json", digest)
    source = BUILD/("qa306" if v == 264 else "qa307")/f"samples-{v}.jsonl"
    rows = [json.loads(line) for line in source.read_bytes().splitlines()]
    check(rows[-1] == run["last_sample"] and rows[0]["seconds"] < 5, "sample history")
    check(all(r["map"] == "metin2_map_a1" and r["pid"] == rows[0]["pid"] and r["pss_kib"] > 0
              for r in rows), "map or process changed")
    for a, b in zip(rows, rows[1:]):
        check(0 < b["seconds"]-a["seconds"] < 20 and b["draws"] > a["draws"]
              and b["packets"] >= a["packets"], "discontinuous run")
    window = [r for r in rows if r["seconds"] < 90]
    check(len(window) >= 8 and rows[-1]["seconds"] >= 90, "insufficient coverage")
    if v == 265:
        check(rows[-1]["seconds"] >= 330 and run["menu_checks"] >= 1, "short run")
        check(all(r["cells"] == 9 and r["collision_shapes"] == 1334 for r in rows), "scene changed")
    return dict(sha256=digest, crossing=path, endpoints=ends, pc_heights=grounds,
                first_90=metrics(window), full=metrics(rows), menu_checks=run["menu_checks"])


if __name__ == "__main__":
    summary = {v: check_version(v, folder) for v, folder in [(264, "qa305"), (265, "qa307")]}
    (QA/"summary.json").write_text(json.dumps(summary, indent=2)+"\n", encoding="utf8")
    print(summary[264]["first_90"], summary[265]["first_90"], summary[265]["full"])
