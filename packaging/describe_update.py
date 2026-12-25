"""Écrit, à côté des programmes, les descriptions que lit src/host/Updater.cpp. Lancé par la CI.

python3 describe_update.py <dossier des programmes>
Variable GITHUB_RUN_NUMBER : le numéro de compilation.
"""
import hashlib
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PROGRAMS = {"version.json": "RekaAdvanced.exe", "version-linux.json": "RekaAdvanced-linux-x86_64"}

folder = Path(sys.argv[1])
version = re.search(r"project\(RekaAdvanced VERSION ([\d.]+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")).group(1)
notes = subprocess.check_output(["git", "-C", str(ROOT), "log", "-1", "--format=%s"], encoding="utf-8").strip()
for description, program in PROGRAMS.items():
    data = (folder / program).read_bytes()
    info = {"version": version, "build": int(os.environ["GITHUB_RUN_NUMBER"]), "file": program,
            "sha256": hashlib.sha256(data).hexdigest(), "size": len(data), "notes": notes}
    text = json.dumps(info, ensure_ascii=False, indent=2)
    (folder / description).write_text(text + "\n", encoding="utf-8")
    print(description, text)
