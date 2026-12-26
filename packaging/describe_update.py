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
MAX_NEWS = 12


def news(root: Path = ROOT) -> str:
    """Ce que montre la fenêtre de mise à jour : le titre du commit publié, ou ceux des commits qu'une fusion apporte au programme."""
    def titles(*arguments: str) -> list[str]:
        out = subprocess.check_output(["git", "-C", str(root), "log", "--format=%s", *arguments], encoding="utf-8")
        return [title for line in out.splitlines() if (title := line.replace("[skip ci]", "").strip())]

    head = titles("-1")
    parents = subprocess.check_output(["git", "-C", str(root), "log", "-1", "--format=%P"], encoding="utf-8").split()
    if len(parents) > 1 and head and head[0].startswith("Merge "):  # « Merge pull request #2 from… » ne dit rien à personne
        merged = titles("--reverse", "--no-merges", f"{parents[0]}..HEAD", "--", "src", "assets", "third_party")
        if len(merged) == 1:
            return merged[0]
        if merged:
            return "\n".join(f"• {title}" for title in merged[:MAX_NEWS])
    return "".join(head)


def main() -> None:
    folder, version = Path(sys.argv[1]), sys.argv[2]
    notes = news()
    for description, program in PROGRAMS.items():
        data = (folder / program).read_bytes()
        if version.encode() not in data:
            sys.exit(f"{program} ne porte pas le numéro {version}")
        info = {"version": version, "build": int(os.environ["GITHUB_RUN_NUMBER"]), "file": program,
                "sha256": hashlib.sha256(data).hexdigest(), "size": len(data), "notes": notes}
        text = json.dumps(info, ensure_ascii=False, indent=2)
        (folder / description).write_text(text + "\n", encoding="utf-8")
        print(description, text)


if __name__ == "__main__":
    main()
