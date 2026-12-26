#!/usr/bin/env python3
"""Export mazes from game/levels.js to the Unreal project. Usage: export_levels.py [count]"""
import json
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[2]
text = (root / "game/levels.js").read_text()
levels = json.loads(text[text.index("["):text.rindex("]") + 1])
count = int(sys.argv[1]) if len(sys.argv) > 1 else 5
keys = ("id", "time", "start", "walls", "bombs", "solution")
data = [{k: level[k] for k in keys} for level in levels[:count]]
(root / "unreal/Content/Data/levels.json").write_text(json.dumps(data) + "\n")
print(f"Exported {len(data)} levels")
