"""Repack the published Roxas May Cry 1.2.9 archive as the two-look edition."""
import argparse
import hashlib
from pathlib import Path
import re
from shutil import copyfileobj
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile


BASE_SHA256 = "6258924899f6b6ebb8e4a1baf774e9b89eb1e8a5d443d59b6a9032cc2a990739"
REMOVED_LOOKS = re.compile(r"/looks/(axel|roxas-hd|xion-hooded)/", re.IGNORECASE)
COPY_RULE = re.compile(r"- name: ([^\n]+)\n  method: copy\n  source:\n  - name: ([^\n]+)\n")
DLL = "dll/rmc-native.dll"


def canonical(name):
    return name.replace("\\", "/")


def retained(name):
    return not REMOVED_LOOKS.search("/" + canonical(name))


def manifest(source):
    _, rules = source.split("assets:\n", 1)
    result = ['title: Roxas May Cry\ngame: kh2\n',
              'description: "Version 1.3.0. Play Roxas\'s campaign as Roxas or unhooded KH3 Xion. '
              'Both looks share Roxas\'s moveset. Critical and Less Than Nothing."\nassets:\n']
    expected = set()
    end = 0
    for match in COPY_RULE.finditer(rules):
        if match.start() != end:
            raise ValueError("unsupported OpenKH manifest entry")
        end = match.end()
        name, donor = match.groups()
        if retained(name) and retained(donor):
            result.append(match.group())
            expected.add(canonical(donor))
    if end != len(rules):
        raise ValueError("unsupported trailing OpenKH manifest entry")
    return "".join(result), expected


def build(base, dll, output):
    with base.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != BASE_SHA256:
            raise ValueError("expected the published Roxas May Cry 1.2.9 ZIP")
    binary = dll.read_bytes()
    if not binary.startswith(b"MZ"):
        raise ValueError("expected the native Windows DLL built with RMC_TWO_LOOKS=1")
    if output.exists():
        raise ValueError("choose a new output ZIP")
    with TemporaryDirectory(dir=output.parent) as workspace:
        pending = Path(workspace) / "release.zip"
        with ZipFile(base) as original, ZipFile(pending, "w", ZIP_DEFLATED, compresslevel=6) as target:
            new_manifest, expected = manifest(original.read("mod.yml").decode("utf-8"))
            members = {info.filename for info in original.infolist() if retained(info.filename)}
            if expected != members - {"mod.yml", "icon.png", "preview.png"}:
                raise ValueError("filtered archive and OpenKH manifest disagree")
            for info in original.infolist():
                name = info.filename
                if name not in members:
                    continue
                if name == "mod.yml":
                    target.writestr(name, new_manifest)
                elif name == DLL:
                    target.writestr(name, binary)
                else:
                    with original.open(info) as src, target.open(name, "w") as dst:
                        copyfileobj(src, dst)
        output.hardlink_to(pending)
    print(f"{output}: {len(members)} entries")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("base", "dll", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    try:
        build(args.base, args.dll, args.output)
    except (OSError, ValueError) as error:
        parser.exit(1, f"Build failed: {error}\n")
