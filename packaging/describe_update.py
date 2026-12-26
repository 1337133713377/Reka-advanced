"""Écrit, à côté des programmes, les descriptions que lit src/host/Updater.cpp. Lancé par la CI.

python3 describe_update.py <dossier des programmes> <numéro de version>
Variable GITHUB_RUN_NUMBER : le numéro de compilation.
"""
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PROGRAMS = {"version.json": "RekaAdvanced.exe", "version-linux.json": "RekaAdvanced-linux-x86_64"}

folder, version = Path(sys.argv[1]), sys.argv[2]
notes = subprocess.check_output(["git", "-C", str(ROOT), "log", "-1", "--format=%s"], encoding="utf-8").strip()
for description, program in PROGRAMS.items():
    data = (folder / program).read_bytes()
    if version.encode() not in data:
        sys.exit(f"{program} ne porte pas le numéro {version}")
    info = {"version": version, "build": int(os.environ["GITHUB_RUN_NUMBER"]), "file": program,
            "sha256": hashlib.sha256(data).hexdigest(), "size": len(data), "notes": notes}
    text = json.dumps(info, ensure_ascii=False, indent=2)
    (folder / description).write_text(text + "\n", encoding="utf-8")
    print(description, text)
