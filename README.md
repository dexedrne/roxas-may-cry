# Roxas May Cry

Play Roxas’s Kingdom Hearts II Final Mix campaign as **Roxas** or **unhooded KH3 Xion**. Both looks use Roxas’s moveset. The Steam PC mod covers the late game, The World That Never Was, the ending, and the postgame.

![Roxas May Cry](docs/img/roxas-may-cry.webp)

## download

**[Download Roxas May Cry 1.3.0](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.3.0.zip)** (544 MiB)

## playable looks

| Look | Campaign moveset |
| --- | --- |
| Roxas | Roxas |
| Xion, unhooded KH3 | Roxas |

Switch looks at save points or in the cheats menu. Both looks play the same campaign and use the Roxas May Cry title screen. Story cutscenes keep Roxas.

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
make -C src/rmc-native RMC_TWO_LOOKS=1 KH_EXE=/path/to/kh2fm.exe all check-character
python3 tools/build-two-look-edition.py roxasmaycry-1.2.9.zip \
  src/rmc-native/run-native-two-looks/rmc-native.dll roxasmaycry-1.3.0.zip
```

The DLL cross-build, same-moveset switch fixture, and ZIP checks passed. The 1.3.0 build still needs an OpenKH install and Windows gameplay pass. [Archive for the older 1.2.9 release](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.2.9.zip)

## Friends May Cry

![Friends May Cry](docs/img/friends-may-cry.webp)

Friends May Cry is the separate project for the broader playable roster and Arena. Its Arena Pack includes the assets for Friends Are Everything, Network Versus, and Combo Dummy and requires a matching Friends May Cry native runtime. [Friends May Cry on GitHub](https://github.com/dexedrne/friends-may-cry) · [Arena Pack on vyvanse.beer](https://vyvanse.beer/kh-mods/#friends-may-cry)

## known issues

- Limit and Light & Dark forms in Timeless River still need a Windows gameplay pass.

## credits

- Jun (makaihana975 @ deviantart) for 3D Keyblade modelling.
- title art and logos by dexedrne.

## a note from me

i've burnt an unbelievable amount of time, money and my own health on this. it's here, it's free, no paywall, no early access. thanks for playing.

## license

our code is MIT ([LICENSE](LICENSE)). the fonts keep their SIL Open Font Licenses ([fonts/](fonts)).
