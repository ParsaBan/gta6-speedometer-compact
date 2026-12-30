# What this version changes, and how to move it to another build

Based on [UriFuentes/gta6-speedometer](https://github.com/UriFuentes/gta6-speedometer) 0.3.2 (commit
609a8fa, MIT).

## What changed

| Change | Where |
| --- | --- |
| Ring shrunk to the limit sign's height (66 units) and restyled | `src/core/gauge.h`, `gauge.cpp` |
| Sign has its own place left of the ring, 6 units apart; it fades in instead of sliding out from behind the ring | `gauge.cpp` |
| The ring and the sign each turn see-through while an icon is under them | `src/core/cover.*`, `RingHud::fade` in `src/game/ring_hud.cpp` |
| Reading where the minimap's icons are | `src/game/map_icons.*`, `map_camera` and `map_icon` in `src/game/addresses.h` |
| `FadeOverIcons` (1/0) and `IconOpacity` (percent) settings, re-read while playing | `src/plugin/config.*`, `src/game/mod.cpp` |
| MinHook and GoogleTest pinned to the exact commits that were read through | `cmake/deps.cmake` |
| Linux version | `src/linux/`, `linux/`, `src/game/abi.h`, `tools/build-linux.sh` |
| Build script finds any Visual Studio 2022; check for other game builds | `tools/build.ps1`, `tools/port-check.py` |

The sign still follows upstream's rule: shown within 5 mph (8 km/h) of the limit or over it.

## Windows and Linux

`src/core` and `src/game` are shared. The game is the same Windows code on both, so on Linux every
function pointer to or from it is marked `GAME_ABI`.

| | Windows | Linux |
| --- | --- | --- |
| Loaded as | `.asi` | `.so` with a `mod.toml`, PengVIn's native mod interface, version 1.1 |
| Hooks | MinHook | the loader's `install_detour` |
| Bad memory | `__try` | the loader's `run_guarded` |
| Settings | `Speedometer.ini` | the loader's Mods menu |
| Log | `Speedometer.log` | the loader's log for the mod |

If the mod writes `unexpected code at rva ...` to the log and does nothing, the loader has replaced a
function it uses. `src/game/vodka_owned.h` and `codeMatches` in `image.cpp` handle the known cases.

## Another game version

1. `python tools/port-check.py <game exe>`. It lists the functions that
   moved and, where it can, their new addresses.
2. Put the new addresses in `src/game/addresses.h`. A function whose code changed has to be found
   and read again; do not just paste its new bytes.
3. Find the data addresses again (below).
4. `powershell -File tools\build.ps1 -Config Release` and `tools/build-linux.sh <game exe>` build
   and run all tests. Add the new
   executable's path to `tests/addresses_test.cpp` so the test checks it too.
5. Look at it in game: ring in a car, sign near the limit, fading over an icon.

If only the icon part is wrong, the speedometer still works and just stays solid. Set
`FadeOverIcons=0` until it is fixed.

## The icon data, and how each was found

The icons are not widgets: the game draws them into the map's picture. So the mod takes the icons'
world positions and projects them with the map's own camera.

**The camera** is in the minimap's viewport object (`CMinimap + 0x1C0`):

| Offset | What | How to find it again |
| --- | --- | --- |
| `+0x19AB8` | player position, 3 floats | compare with where you stand; changes as you walk |
| `+0x19C10` | view matrix, row vectors (`v * M`) | 4x4 floats that turn with the camera; next to its inverse |
| `+0x19C50` | projection matrix | the next 64 bytes; constant while the zoom is |

Proof: the player's position must land on the arrow, at (382, 340) in the 764 x 496 frame. The map
itself starts 80 units inside the frame. All icons are drawn at the player's height, not their own.

**The icons** are an array of 0x150-byte records. The pointer to it is at RVA `0x074E1750`
(`rva::kIconPool`). To find it again: park next to a safehouse, search memory for its x and y as
floats (the first one is at -466.6, 1231.9), and keep the hit whose neighbours 0x150 bytes apart also
hold positions. The record's number at `+0x144` gives the array's start; then search the game's data
section for a pointer to that. No code refers to the pointer's address directly.

| Offset | What | Evidence |
| --- | --- | --- |
| `+0xD0` | position, 3 floats | projects onto the drawn icon |
| `+0xF0` | plate colour, RGBA | `404040FF` icons are never drawn (not available) |
| `+0x104` | squared distance to the player | equals the measured distance |
| `+0x10C` | squared range in which it shows | 22600 = 150 m, 90000 = 300 m, 1e24 = no limit |
| `+0x114` | flags | `0x10`: only drawn while on the map. `0x80`: kept at the edge from farther away |
| `+0x115` | kind | with flag `0x10` and neither `0x08` nor `0x10` here, a dot that is hardly ever drawn. `0x10` with a range over 200 m: kept at the map's edge |
| `+0x144` | the record's own number | equals its place in the array when in use |

An icon kept at the edge sits where the line from the arrow to the icon leaves the map. The compass
N follows the same rule, for a point far to the north.

Checked against 36 recorded pictures of the minimap while walking and driving. These are guesses
fitted to those pictures rather than read from the game's code:

- icons farther than about 800 m are not kept at the edge (one was drawn at 702 m, none at 837 m);
- safehouses (no `0x80`) are kept at the edge up to about 300 m (drawn at 233 m, not at 315 m);
- icons past 95% of their range have faded out.

Known misses in those pictures: one shop was predicted but not drawn; two short-range icons were kept
at the edge and one dot (a van) was drawn, though not predicted. A wrong guess only means
that the speedometer is see-through, or solid, when it did not need to be.

**Opacity:** `kSetOpacity` (`0x0194F690`) takes a widget and a percentage. It writes `+0x157` and
marks the widget for repainting. The painted ring and sign do not use it: their colours are scaled.
