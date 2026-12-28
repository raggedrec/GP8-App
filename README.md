# Rack Eight

A digital version of a 1987 guitar effects rack, as an app and as a plugin for Mac and Windows. Guitar in, processed sound out, live. Each original circuit is calculated part by part from its schematic, not copied from recordings. What is still an estimate, or simplified for now, is listed in the guide.

**Status: stage 4 of 5.** The whole rack works: all eight effects in stereo, the front panel with its keys and dial, the 128 factory patches, your own patches, and pedals over MIDI. The app can also back up the patches of a real one. "Rack Eight" is a placeholder name.

- **Try it:** [docs/TRYING-IT.md](docs/TRYING-IT.md)
- **The design, and what comes next:** [docs/superpowers/specs/2026-12-24-gp8-digital-unit-design.md](docs/superpowers/specs/2026-12-24-gp8-digital-unit-design.md)

This is an independent project. It is not affiliated with, endorsed by or sponsored by Roland Corporation. Roland and GP-8 are trademarks of their owner, and are named here only to say what the circuits are based on.

## Where things are

| Folder | What it holds |
|---|---|
| `circuits/` | The circuits as text. The app and ngspice (a standard circuit simulator) read the same files |
| `engine/` | Solves a circuit, one sample at a time. During the build it also writes program code of its own for each circuit, which is several times faster |
| `unit/` | The rack: circuits joined together, knobs, switches, and every estimate in `UnitSettings.h` |
| `plugin/` | The app, the plugin, the patches and the panel. `FrontPanel` is what the keys do, `RackEditor` only draws it. `RackMessages`, `RealRack` and `RealRackWindow` back up a real rack over MIDI. The factory patches are in `factory-patches.csv`, the product name in `Branding.h` |
| `tests/` | Checks against Roland's service notes, against ngspice, and of everything a player can do |
| `tools/` | `make_reference.py` runs ngspice. `bench.cpp` measures computer load. `build_on_mac.sh` builds, tests and installs everything on a Mac. `write_code.cpp` writes each circuit's code |

## Building and testing

You need CMake 3.22 or later and a C++20 compiler. JUCE and Catch2 are downloaded for you.

```bash
cmake -S . -B build && cmake --build build --config Release --parallel
```

```bash
ctest --test-dir build -C Release --output-on-failure
```

On a Mac, this does all of it and then installs the app and both plugins. It needs Apple's command line tools (`xcode-select --install`) and [CMake](https://cmake.org/download).

```bash
bash tools/build_on_mac.sh
```

On Linux, install the packages listed in `.github/workflows/checks.yml` first. For the engine and the unit alone, which build much faster, add `-DBUILD_PLUGIN=OFF`.

With ngspice installed, this checks the circuit files against Roland's published figures. Use `--write` instead to redo the reference values that the tests compare with.

```bash
python3 tools/make_reference.py --check
```

Two checks of the backup run only by hand. The first copies a pretend rack over the computer's own MIDI, on a Mac or on Linux. The second compares a real rack's backup with the factory's charts.

```bash
build/plugin_tests "[.midi]"
```

```bash
RACK_EIGHT_BACKUP=patches.syx build/plugin_tests "[.backup]"
```

The Mac and Windows downloads are built on GitHub whenever `VERSION.txt` changes. They are under **Artifacts** of the newest run of the `Apps` workflow for 90 days. JUCE has its own licence: see <https://juce.com/get-juce/>.
