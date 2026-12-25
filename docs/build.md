# Build 1.3.5

What you need:

- make, Python 3.11 or newer and binutils
- clang and lld with Wine's headers and libraries, or MinGW-w64
- `KINGDOM HEARTS II FINAL MIX.exe` from your own Steam copy, called `kh2fm.exe` below. The build stops if it is another version.
- the [1.2.9 zip](https://rmc-download.dexedrne.workers.dev/roxasmaycry-1.2.9.zip) (856 MiB)

Run this from the repo root:

```sh
make -C src/rmc-native RMC_TWO_LOOKS=1 SOURCE_DATE_EPOCH=1796075000 KH_EXE=/path/to/kh2fm.exe all test
python3 tools/build-two-look-edition.py roxasmaycry-1.2.9.zip \
  src/rmc-native/run-native-two-looks/rmc-native.dll roxasmaycry-1.3.5.zip
```

The first command builds the DLL and runs its tests. The second checks the hash of the 1.2.9 zip, applies the 1.3.5 changes and packs the new one.

- Use the fresh DLL from `run-native-two-looks`. The copy under `dll/` belongs to an older build.
- The fixed link timestamp makes the DLL reproducible.
- The Hollow Bastion tests cover both variants of the fight and check that the tutorial option, Olympus and other rooms keep their behavior.

## from your own game instead

`tools/build-rmc.py` builds the older 1.2.4 mod from your own game and your own copy of the original PC mod. [standalone/](../standalone/) builds part of the campaign from the Steam collection alone. Both list their options with `--help`.
