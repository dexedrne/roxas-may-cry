"""Repack the published Roxas May Cry 1.2.9 archive as the two-look edition."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
from shutil import copyfileobj
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

from text import reword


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
    result = ['title: Roxas May Cry 1.3.5-preview.2\ngame: kh2\n',
              'description: "Version 1.3.5-preview.2. Play Roxas\'s campaign as Roxas or unhooded KH3 Xion. '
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


# Event number, program offset, reward list offset, original and new treasure IDs.
# Keep Light & Dark and Dual Shot at the tower. Give Bladeless on the return visit.
REWARDS = {
    "ard/us/tt28.ard": (2, 0x778, 0x7a8, (304, 543, 610), (304, 543, 610, 611)),
    "ard/us/tt08.ard": (0x74, 0x1de8, 0x1e1c, (265, 543), (265, 262, 612, 613)),
}


def update_rewards(data, event, program, award, old, new):
    # The base ZIP is hash-pinned. Check the event and AreaSettings before growing them.
    buf = bytearray(data)
    def read(fmt, at):
        return struct.unpack_from("<" + fmt, buf, at)
    def grow(at, extra):
        struct.pack_into("<I", buf, at, read("I", at)[0] + extra)
    number, size = read("HH", program)
    if (number != event or read("HH", program + 12) != (12, 13)
            or read("HH" + "I"*len(old), award) != (6, len(old), *old)):
        raise ValueError("unexpected Twilight Town event")
    delta = 4 * (len(new) - len(old))
    struct.pack_into("<H", buf, program + 2, size + delta)
    struct.pack_into("<H", buf, program + 14, 13 + delta // 4)
    for pos in range(16, 16 + 16 * read("I", 4)[0], 16):
        tag, offset, length = read("4sII", pos + 4)
        if tag == b"evt\0" and offset <= program < offset + length:
            end = offset + length
            grow(pos + 12, delta)
            break
    else:
        raise ValueError("missing event member")
    # Preserve the alignment of every later BAR member.
    for pos in range(16, 16 + 16 * read("I", 4)[0], 16):
        if end <= read("I", pos + 8)[0] < len(data):
            grow(pos + 8, 16)
    buf[end:end] = bytes(16 - delta)
    buf[award:award+4+4*len(old)] = struct.pack("<HH4I", 6, 4, *new)
    return buf


# First damaging contact in each motion. Base finishers 732 and 736 share data.
AERIAL_CONTACTS = {
    "obj/P_EX100.mset": ((724, b"Air1", 14), (728, b"Air2", 12), (732, b"AFn1", 16), (768, b"Spir", 8)),
    "obj/P_EX100_KH1F.mset": ((724, b"Air1", 8), (728, b"Air2", 12), (732, b"Over", 20)),
    "obj/P_EX100_MAGF.mset": ((724, b"Air1", 3), (728, b"Air2", 6), (732, b"AirF", 24)),
}


def update_aerial_contacts(data, bank="obj/P_EX100.mset"):
    # End the non-damaging contact two motion ticks before the first hit.
    buf = bytearray(data)
    contact = struct.pack("<hhBBhh", 0, -1, 10, 2, 156, 27)
    for slot, name, first_hit in AERIAL_CONTACTS[bank]:
        kind, tag, offset, size = struct.unpack_from("<I4sII", data, 16 + 16 * slot)
        if (kind != 17 or tag != name or offset + size > len(data)
                or data.count(contact, offset, offset + size) != 1):
            raise ValueError(f"unexpected aerial contact in motion {slot}")
        pos = data.index(contact, offset, offset + size)
        struct.pack_into("<h", buf, pos + 2, first_hit - 2)
    return buf


def zexion_victory(data):
    # The pinned MU13 battle program awards treasure 546 and sets flag 0x2022.
    # Remove only the result scene command. Leave the intro and replay programs alone.
    entry = 0x60
    kind, tag, start, size = struct.unpack_from("<I4sII", data, entry)
    if (kind, tag, start, size) != (13, b"evt\0", 0x4b4, 0x168) or start + size > len(data):
        raise ValueError("unexpected MU13 event table")
    scene = start + 24
    if (struct.unpack_from("<HH", data, start) != (0x4f, 60)
            or struct.unpack_from("<6H", data, start + 12) != (12, 11, 16, 0xffff, 2, 0x2022)
            or struct.unpack_from("<HH4sHHI", data, scene) != (0, 3, b"726\0", 6, 1, 546)):
        raise ValueError("unexpected Zexion victory script")
    buf = bytearray(data)
    struct.pack_into("<H", buf, start + 2, 52)  # program bytes
    struct.pack_into("<H", buf, start + 14, 9)  # AreaSettings words
    struct.pack_into("<I", buf, entry + 12, size - 8)
    # Keep all following BAR members at their original offsets.
    buf[scene:start + size] = data[scene + 8:start + size] + bytes(8)
    return buf


def palace_return(data):
    # MU11 applies the second story flag before jumping. Use the save entrance
    # in the cleared palace so the player can save before leaving the world.
    program = 0x8c0
    jump = program + 28
    if (struct.unpack_from("<12H4s", data, program) !=
            (11, 56, 12, 10, 0, 0xffff, 2, 0x2023, 5, 2, 0, 2, b"216\0")
            or struct.unpack_from("<8H", data, jump) != (1, 0, 4, 8, 0, 0, 0, 0xffff)):
        raise ValueError("unexpected MU11 completion script")
    buf = bytearray(data)
    struct.pack_into("<6H", buf, jump + 4, 1, 8, 11, 99, 0, 1)
    return buf


def build(base, dll, output):
    with base.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != BASE_SHA256:
            raise ValueError("expected the published Roxas May Cry 1.2.9 ZIP")
    binary = dll.read_bytes()
    if not binary.startswith(b"MZ"):
        raise ValueError("expected the native Windows DLL built with RMC_TWO_LOOKS=1")
    # The native plugin already applies these patches. Shipping the old DLLs breaks startup.
    root = Path(__file__).resolve().parents[1]
    pins = json.loads((root / "standalone/stage2/native.json").read_text())
    replacements = {DLL: binary}
    for name in ("dll/KH2Moose.dll", "dll/KH2Tweaks_Refactor.dll", "dll/NeverlandFly.dll"):
        data = (root / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != pins[name]:
            raise ValueError(f"unexpected compatibility DLL: {name}")
        replacements[name] = data
    if output.exists():
        raise ValueError("choose a new output ZIP")
    with TemporaryDirectory(dir=output.parent) as workspace:
        pending = Path(workspace) / "release.zip"
        with ZipFile(base) as original, ZipFile(pending, "w", ZIP_DEFLATED, compresslevel=6) as target:
            new_manifest, expected = manifest(original.read("mod.yml").decode("utf-8"))
            # Chakram Charm still named Chicken Little and the Axel hint repeated its last line.
            replacements["msg/us/sys.bar"] = reword(original.read("msg/us/sys.bar"), [
                (15227, "673944080e863358174f1844f05e4f1bf791287995c333b93519533d2d3c425d", 68, 14, "2eb19ea5"),
                (17819, "23ff09cec11519ee84ac8e9faabd2edfadffd4d8cc38c38773f36bd3cd44ce10", 58, 17, ""),
            ])
            for bank in AERIAL_CONTACTS:
                replacements[bank] = update_aerial_contacts(original.read(bank), bank)
            replacements["ard/us/mu13.ard"] = zexion_victory(original.read("ard/us/mu13.ard"))
            replacements["ard/us/mu11.ard"] = palace_return(original.read("ard/us/mu11.ard"))
            for name, rule in REWARDS.items():
                replacements[name] = update_rewards(original.read(name), *rule)
            members = {info.filename for info in original.infolist() if retained(info.filename)}
            if expected != members - {"mod.yml", "icon.png", "preview.png"}:
                raise ValueError("filtered archive and OpenKH manifest disagree")
            for info in original.infolist():
                name = info.filename
                if name not in members:
                    continue
                if name == "mod.yml":
                    target.writestr(name, new_manifest)
                elif name in replacements:
                    target.writestr(name, replacements[name])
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
