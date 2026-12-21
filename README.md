# Roxas May Cry

Play Roxas’s Kingdom Hearts II Final Mix campaign as **Roxas** or **unhooded KH3 Xion**. Both looks use Roxas’s moveset. The Steam PC mod covers the late game, The World That Never Was, the ending, and the postgame.

![Roxas May Cry](docs/img/roxas-may-cry.webp)

## download

**[Download Roxas May Cry 1.3.5 (543 MiB)](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.3.5.zip)** · [GitHub mirror](https://github.com/dexedrne/roxas-may-cry/releases/download/v1.3.5/roxasmaycry-1.3.5.zip) · [Release notes and SHA-256](https://github.com/dexedrne/roxas-may-cry/releases/tag/v1.3.5)

If you already have **1.3.5-preview.2**, you have the same game files. No reinstall is needed.

**Zexion in the Land of Dragons** — The Windows Steam player who reported the crash beat Zexion and received Book of Shadows on the tested build. This workaround skips the victory scene and reward popup, grants the recipe automatically and returns you to the Throne Room save point. Keep your pre-fight save. Save in a **new slot**, then choose **World Map**.

**Drive Forms** — Light & Dark and Bladeless have updated aerial attack timing. Both landed their opening attacks in the 30 FPS Soldier tests. Hit counts can vary, and Bladeless used a different finisher in one replay.

**Hollow Bastion** — Riku now starts with 300 base HP scaled to the battle level in both variants of the fight. The Tutorial HP option still applies only to the opening duel. To test the change, load a save from before the Hollow Bastion fight.

**Air combos at 30 FPS** — Base form attacks now connect with the hanging cargo in Port Royal in our replay tests. The middle hit can still miss some moving enemies. You can keep your current save and frame rate.

**Olympus Coliseum** — Riku now starts with 300 base HP scaled to the battle level. The Tutorial HP option still controls only the opening duel. To retry Olympus, load a save from before the fight.

This full ZIP includes the 927e2 startup fix. Yen Sid's Tower grants Light & Dark, Dual Shot and Final Arcana. The second Twilight Town visit gives Bladeless, The End and Magic Hour in place of a duplicate Light & Dark. These rewards apply when you reach the event. They do not apply retroactively to existing saves.

**Missing a Limit after collecting its item?** Load your existing save and return to normal field control outside a Drive Form. Enter Light & Dark and check Limits. The game restores missing abilities for owned Limit items. Save to a separate slot.

At New Game / Load, press **F2** or **RB/R1** to open the new Windows settings dialog. The in-game settings menu and save-point character picker are still available. The Chakram Charm description now names Axel.

## playable looks

| Look | Campaign moveset |
| --- | --- |
| Roxas | Roxas |
| Xion, unhooded KH3 | Roxas |

Switch looks at save points or in the cheats menu. Both looks play the same campaign and use the Roxas May Cry title screen. Story cutscenes keep Roxas.

For Xion’s own ground and aerial combos or Axel’s chakrams, play the Friends Are Everything mode in Friends May Cry. It builds on this campaign and adds Arena Practice and Network Versus. [Friends May Cry install guide](https://dexedrne.github.io/friends-may-cry/#install-with-openkh) · [Windows Arena Preview 49](https://github.com/dexedrne/dexedrne.github.io/releases/tag/v0.1.6-preview.49)

## install

You need the Steam KH 1.5+2.5 collection and OpenKH. Back up your saves. Select KH2 PC and enable Panacea in OpenKH Mods Manager. Choose one option.

- **Full install** — Import [roxasmaycry-1.3.5.zip](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.3.5.zip) as a local ZIP. Enable only **Roxas May Cry 1.3.5**. Disable older builds, test patches, upgrades, NMC and Friends May Cry.
- **Upgrade from full 1.3.1 through 1.3.4** — Import the [5.37 MiB upgrade](https://github.com/dexedrne/roxas-may-cry/releases/download/v1.3.5/RMC-1.3.5-upgrade.zip) and place it above your full mod. Enable only those two entries.

Select **Build and Run**. GitHub’s source code archives are for developers.

## what's in it

- the late game, the Summit duel, the Organization encounters and the castle ascent, finished and fixed. the Betwixt reward includes Awakened and Bond of Flame.
- holo-missions: the computer in Merlin's House runs the Day 25, Day 96 and Day 193 missions, with first clears, replays and rewards.
- modes: Critical and Less Than Nothing. Less Than Nothing is the hardest, with no potions, no Cure and enemies that barely pause.
- look switching keeps the same movement, attacks, and equipped weapon as Roxas. Legacy hooded Xion saves open as unhooded Xion. Legacy Axel and HD Roxas saves open as Roxas. Save difficulty is retained.
- Roxas May Cry title art and logo by dexedrne.
- settings and cheats: infinite HP, MP and Drive, EXP and drop multipliers, names and logos. open with RB/R1 or F2 at New Game / Load, or hold L3 or Shift while opening camp.
- ending: the PS2 resistance and one-HP rules, pause-to-skip and the results screen.
- postgame: the Cavern of Remembrance, the Absent Silhouettes, the data fights and Mushroom XIII.
- menu, pause screen, HUD and save point fixes for every look.

## build 1.3.5

Build the native DLL against your supported Steam executable, then repack the published 1.2.9 ZIP. Use the freshly built DLL from `run-native-two-looks`. The copy under `dll/` belongs to an older build. The packager verifies the base archive hash and checks the OpenKH manifest against the retained files.

```sh
make -C src/rmc-native RMC_TWO_LOOKS=1 SOURCE_DATE_EPOCH=1796075000 KH_EXE=/path/to/kh2fm.exe all test
python3 tools/build-two-look-edition.py roxasmaycry-1.2.9.zip \
  src/rmc-native/run-native-two-looks/rmc-native.dll roxasmaycry-1.3.5.zip
```

The fixed link timestamp makes the DLL reproducible. The Hollow Bastion tests cover both encounter variants and check that the tutorial option, Olympus and other rooms keep their existing behavior. [Archive for the older 1.2.9 release](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.2.9.zip)

## credits

- Jun (makaihana975 @ deviantart) for 3D Keyblade modelling.
- title art and logos by dexedrne.

## a note from me

i've burnt an unbelievable amount of time, money and my own health on this. it's here, it's free, no paywall, no early access. thanks for playing.

## license

The source code in this repository is licensed under the [MIT License](LICENSE). You can use, modify, and share it as long as you keep the copyright and license notice. The [fonts](fonts/) use the SIL Open Font License.
