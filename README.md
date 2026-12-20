# Roxas May Cry

Play Roxas’s Kingdom Hearts II Final Mix campaign as **Roxas** or **unhooded KH3 Xion**. Both looks use Roxas’s moveset. The Steam PC mod covers the late game, The World That Never Was, the ending, and the postgame.

![Roxas May Cry](docs/img/roxas-may-cry.webp)

## download

**[Download Roxas May Cry 1.3.0](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.3.0.zip)** (544 MiB). [GitHub release, mirror and SHA-256](https://github.com/dexedrne/roxas-may-cry/releases/tag/v1.3.0)

**1.3.0 startup fix** — [Download the 927e2 overlay](https://github.com/dexedrne/roxas-may-cry/releases/download/v1.3.0/RMC-927e2-overlay.zip). Import it as a second ZIP, place it above 1.3.0 and enable only those two mods. Rebuild if the initialization popup appeared or Cheats and Change Character were missing.

**[1.3.1 Preview 1](https://github.com/dexedrne/roxas-may-cry/releases/tag/v1.3.1-preview.1)** includes the startup fix and experimental Drive rewards. Enable this full ZIP alone. Yen Sid's Tower adds Final Arcana alongside Light & Dark and Dual Shot. The second Twilight Town visit gives Bladeless, The End and Magic Hour in place of a duplicate Light & Dark. Completed events do not replay. Back up saves before testing.

## playable looks

| Look | Campaign moveset |
| --- | --- |
| Roxas | Roxas |
| Xion, unhooded KH3 | Roxas |

Switch looks at save points or in the cheats menu. Both looks play the same campaign and use the Roxas May Cry title screen. Story cutscenes keep Roxas.

For Xion’s own ground and aerial combos or Axel’s chakrams, play the Friends Are Everything mode in Friends May Cry. It builds on this campaign and adds Arena Practice and Network Versus. [Friends May Cry install guide](https://dexedrne.github.io/friends-may-cry/#install-with-openkh) · [Windows Arena Preview 49](https://github.com/dexedrne/dexedrne.github.io/releases/tag/v0.1.6-preview.49)

## install

Import `roxasmaycry-1.3.0.zip` as a local ZIP in OpenKH Mods Manager, select KH2 PC, enable Roxas May Cry, then build and launch with Panacea enabled. When upgrading, disable the 1.2.9 mod entry before enabling 1.3.0. Back up your saves before switching builds.

You need the Steam KH 1.5+2.5 collection. The zip has everything else.

## what's in it

- the late game, the Summit duel, the Organization encounters and the castle ascent, finished and fixed. the Betwixt reward includes Awakened and Bond of Flame.
- holo-missions: the computer in Merlin's House runs the Day 25, Day 96 and Day 193 missions, with first clears, replays and rewards.
- modes: Critical and Less Than Nothing. Less Than Nothing is the hardest, with no potions, no Cure and enemies that barely pause. the standard build has Beginner, Standard, Critical and Less Than Nothing.
- look switching keeps the same movement, attacks, and equipped weapon as Roxas. Legacy hooded Xion saves open as unhooded Xion. Legacy Axel and HD Roxas saves open as Roxas. Save difficulty is retained.
- Roxas May Cry title art and logo by dexedrne.
- settings and cheats: infinite HP, MP and Drive, EXP and drop multipliers, names and logos. open with RB/R1 or F2 at New Game / Load, or hold L3 or Shift while opening camp.
- ending: the PS2 resistance and one-HP rules, pause-to-skip and the results screen.
- postgame: the Cavern of Remembrance, the Absent Silhouettes, the data fights and Mushroom XIII.
- menu, pause screen, HUD and save point fixes for every look.

## build 1.3.0

Build the native DLL against your supported Steam executable, then repack the published 1.2.9 ZIP. The packager verifies the base archive hash and checks the OpenKH manifest against the retained files.

```sh
make -C src/rmc-native RMC_TWO_LOOKS=1 SOURCE_DATE_EPOCH=1796075000 KH_EXE=/path/to/kh2fm.exe all check-character
python3 tools/build-two-look-edition.py roxasmaycry-1.2.9.zip \
  src/rmc-native/run-native-two-looks/rmc-native.dll roxasmaycry-1.3.0.zip
```

The link timestamp above reproduces the shipped DLL byte for byte. The same-moveset switch fixture passed. OpenKH built all 6,395 PC targets from the 1.3.0 ZIP, and each matched its source. Wine loaded the DLL and resolved both Panacea exports. A live Steam gameplay pass is still pending. [Archive for the older 1.2.9 release](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.2.9.zip)

## credits

- Jun (makaihana975 @ deviantart) for 3D Keyblade modelling.
- title art and logos by dexedrne.

## a note from me

i've burnt an unbelievable amount of time, money and my own health on this. it's here, it's free, no paywall, no early access. thanks for playing.

## license

The source code in this repository is licensed under the [MIT License](LICENSE). You can use, modify, and share it as long as you keep the copyright and license notice. The [fonts](fonts/) use the SIL Open Font License.
