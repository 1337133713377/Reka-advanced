"""Le numéro de version, qui augmente à chaque version publiée. Lancé par la CI.

python3 version.py prochaine [en-ligne/version.json] [tag]   affiche le numéro à donner aux programmes
python3 version.py augmente <numéro> [en-ligne/version.json]  échoue si ce numéro n'est pas plus grand que celui en ligne

Le numéro écrit dans CMakeLists.txt sert de départ. S'il est déjà publié, le dernier chiffre de la version en ligne est
augmenté de un. Pour passer à 0.1.0 ou à 1.0.0, il suffit donc de l'écrire dans CMakeLists.txt, ou de poser un tag.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read(text):
    """« v0.2.0 » devient (0, 2, 0) ; None si ce n'est pas un numéro."""
    match = re.fullmatch(r"v?(\d+)\.(\d+)\.(\d+)", text.strip())
    return tuple(int(part) for part in match.groups()) if match else None


def write(version):
    return ".".join(str(part) for part in version)


def written_in_cmake():
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    return read(re.search(r"project\(RekaAdvanced VERSION ([\d.]+)", text).group(1))


def online(path):
    """Rien en ligne : None. Une description illisible est une erreur, sinon le numéro pourrait reculer."""
    if not path or not Path(path).is_file():
        return None
    found = read(json.loads(Path(path).read_text(encoding="utf-8"))["version"])
    if found is None:
        raise ValueError(f"numéro illisible dans {path}")
    return found


def following(base, published, tag=""):
    if tagged := read(tag):
        return tagged
    if published is None or base > published:
        return base
    return published[:2] + (published[2] + 1,)


def main(arguments):
    action, rest = arguments[0], arguments[1:] + [""] * 2
    if action == "prochaine":
        print(write(following(written_in_cmake(), online(rest[0]), rest[1])))
        return 0
    if action == "augmente":
        wanted, published = read(rest[0]), online(rest[1])
        if wanted is None or (published is not None and wanted <= published):
            print(f"la version {rest[0]} n'est pas plus grande que {write(published) if published else '?'}, déjà en ligne", file=sys.stderr)
            return 1
        return 0
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
