#!/usr/bin/env python3
"""Read Wolper summaries locally. No network, modifications or player names."""
from collections import defaultdict
from datetime import datetime
import json
from pathlib import Path
from statistics import median
import sys

DEFAULT = Path.home()/".config/com.lowrezstudio.tempest/prefix-proton-444090/pfx/drive_c/users/steamuser/AppData/Roaming/Wolper/performance/matches"
folder = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT
if not folder.is_dir():
    raise SystemExit("Wolper history is unavailable")
profiles = defaultdict(list)
skipped = 0
for path in sorted(folder.glob("*.json"), reverse=True):
    if path.name.endswith(".timeline.json"):
        continue
    try:
        match = json.loads(path.read_text(encoding="utf-8-sig"))
        if match.get("targetFps") != 237 or match["seconds"] < 180 or match["boost"].get("changed") or match["boost"].get("profile") != 4:
            continue
        tag = match.get("proton")
        if not tag:
            label = "Untagged"
        else:
            samples = tag.get("foregroundSamples", 0)
            pinned = tag.get("pinnedSamples", 0)
            if not samples:
                pinning = "unsampled"
            elif not pinned:
                pinning = "Linux"
            elif pinned == samples:
                pinning = "pinned"
            else:
                pinning = "mixed"
            label = f"{tag['build']} / {pinning} / DXVK {tag.get('requestedFps',0) or 'unknown'}"
        values = (match["averageFps"], match["onePercentLow"], match["pointOnePercentLow"],
                  match["worstFrameMs"], match["hitches"][0]*60 / match["seconds"])
        if any(not isinstance(n, (int,float)) or n < 0 for n in values):
            raise ValueError("Invalid metric")
        profiles[label].append((match["finishedAt"], match.get("map"), values))
    except (OSError, KeyError, TypeError, IndexError, ValueError):
        skipped += 1


def report(label, recent):
    metrics = [median(column) for column in zip(*(row[2] for row in recent))]
    last = datetime.fromtimestamp(max(row[0] for row in recent)).date()
    print(f"| {label} | {len(recent)} | {last} | "+" | ".join(f"{n:.2f}" for n in metrics)+" |")


print("# Paladins performance history\n")
print("Each row shows medians of up to ten recent Wolper records with a 237 FPS target, Custom settings held constant within each record and at least three minutes sampled. Records can cover part of a match. Untagged records have no Linux build marker. The DXVK number is the requested cap.\n")
header="| Build and placement | Records | Latest | FPS | 1% low | 0.1% low | Worst frame (ms) | Hitches over 33.3 ms/min |\n|---|---:|---|---:|---:|---:|---:|---:|"
print(header)
for label, records in sorted(profiles.items()):
    report(label, records[:10])
if not any(label != "Untagged" for label in profiles):
    print("\nThere are no qualifying records from the new build yet.")
elif profiles.get("Untagged"):
    for label, records in sorted(profiles.items()):
        if label == "Untagged":
            continue
        common = set(r[1] for r in profiles["Untagged"]) & set(r[1] for r in records) - {None, ""}
        if common:
            print("\n## Matched map comparison\n")
            print("Each map contributes the same number of records on both sides. Other variables, including match intensity and shader warmup, may differ.\n")
            print(header)
            def same(rows, name):
                return [r for r in rows if r[1] == name][:10]
            pairs = [(same(profiles["Untagged"], name), same(records, name)) for name in sorted(common)]
            report("Untagged", [r for old, new in pairs for r in old[:len(new)]])
            report(label, [r for old, new in pairs for r in new[:len(old)]])
if skipped:
    print(f"\nSkipped {skipped} unreadable or incomplete files.")
print("\nHistorical comparisons alone cannot establish what caused a change in FPS.")
