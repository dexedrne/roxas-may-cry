# Roxas May Cry

Play Roxas’s Kingdom Hearts II Final Mix campaign as **Roxas** or **unhooded KH3 Xion**. Both looks use Roxas’s moveset. The Steam PC mod covers the late game, The World That Never Was, the ending, and the postgame.

![Roxas May Cry](docs/img/roxas-may-cry.webp)

## download

**[Download Roxas May Cry 1.3.4](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.3.4.zip)** (543 MiB). [GitHub mirror, release notes and SHA-256](https://github.com/dexedrne/roxas-may-cry/releases/tag/v1.3.4)

**Air combos at 30 FPS** — Base form attacks now connect with the hanging cargo in Port Royal in our replay tests. The middle hit can still miss some moving enemies. You can keep your current save and frame rate.

**Olympus Coliseum** — Riku now starts with 300 base HP scaled to the battle level. The Tutorial HP option still controls only the opening duel. To retry Olympus, load a save from before the fight.

This full ZIP includes the 927e2 startup fix. Yen Sid's Tower grants Light & Dark, Dual Shot and Final Arcana. The second Twilight Town visit gives Bladeless, The End and Magic Hour in place of a duplicate Light & Dark. These rewards apply when you reach the event. They do not apply retroactively to existing saves.

**Missing a Limit after collecting its item?** In 1.3.4, load your existing save and return to normal field control outside a Drive Form. Enter Light & Dark and check Limits. The game restores missing abilities for owned Limit items. Save to a separate slot.

**Already have 1.3.1, 1.3.2 or 1.3.3?** Back up your saves. Import the [2.04 MiB upgrade](https://github.com/dexedrne/roxas-may-cry/releases/download/v1.3.4/RMC-1.3.4-upgrade.zip) in OpenKH and place it above your full mod. Enable only those two entries. Disable earlier upgrades and the air combo test patch, then select **Build and Run**. This installs the same game files as the full 1.3.4 ZIP.

At New Game / Load, press **F2** or **RB/R1** to open the new Windows settings dialog. The in-game settings menu and save-point character picker are still available. The Chakram Charm description now names Axel.

## playable looks

| Look | Campaign moveset |
| --- | --- |
| Roxas | Roxas |
| Xion, unhooded KH3 | Roxas |

Switch looks at save points or in the cheats menu. Both looks play the same campaign and use the Roxas May Cry title screen. Story cutscenes keep Roxas.

For Xion’s own ground and aerial combos or Axel’s chakrams, play the Friends Are Everything mode in Friends May Cry. It builds on this campaign and adds Arena Practice and Network Versus. [Friends May Cry install guide](https://dexedrne.github.io/friends-may-cry/#install-with-openkh) · [Windows Arena Preview 49](https://github.com/dexedrne/dexedrne.github.io/releases/tag/v0.1.6-preview.49)

## install

Import `roxasmaycry-1.3.4.zip` as a local ZIP in OpenKH Mods Manager, select KH2 PC, enable Roxas May Cry, then build and launch with Panacea enabled. Disable older entries, all separate overlays, NMC and Friends May Cry. Enable 1.3.4 alone. Back up your saves before switching builds.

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

## build 1.3.4

Build the native DLL against your supported Steam executable, then repack the published 1.2.9 ZIP. The packager verifies the base archive hash and checks the OpenKH manifest against the retained files.

```sh
make -C src/rmc-native RMC_TWO_LOOKS=1 SOURCE_DATE_EPOCH=1796075000 KH_EXE=/path/to/kh2fm.exe all test
python3 tools/build-two-look-edition.py roxasmaycry-1.2.9.zip \
  src/rmc-native/run-native-two-looks/rmc-native.dll roxasmaycry-1.3.4.zip
```

The link timestamp above reproduces the shipped DLL byte for byte. Tests covered Riku’s HP in both encounters and switching looks. In four 30 FPS desktop replays at Port Royal, the cargo reacted to the first three aerial swings in every run. The 60 FPS control kept the same hit timing. OpenKH built all 6,395 PC targets from the 1.3.4 ZIP, and each matched its source. Wine loaded the DLL and resolved both Panacea exports. A live Steam gameplay pass is still pending. [Archive for the older 1.2.9 release](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.2.9.zip)

## credits

- Jun (makaihana975 @ deviantart) for 3D Keyblade modelling.
- title art and logos by dexedrne.

## a note from me

i've burnt an unbelievable amount of time, money and my own health on this. it's here, it's free, no paywall, no early access. thanks for playing.

## license

The source code in this repository is licensed under the [MIT License](LICENSE). You can use, modify, and share it as long as you keep the copyright and license notice. The [fonts](fonts/) use the SIL Open Font License.
