# GTA 6 Speedometer

> **This is a fork.** The original mod is
> [UriFuentes/gta6-speedometer](https://github.com/UriFuentes/gta6-speedometer) by UriFuentes, and
> most of the work here is theirs. This version (`0.3.2-lmb1`) is based on their 0.3.2.

## What is different from the original

- **Smaller ring**, restyled and the same height as the speed limit sign.
- **The sign has its own place** to the left of the ring and fades in there. In the original it slides
  out from behind the ring.
- **See-through over minimap icons.** The ring and the sign each fade while an icon is under them, so
  the icon stays readable. This is worked out from the game's icon data and can sometimes be wrong; the
  speedometer is then see-through, or solid, when it did not need to be.
- **Two new settings,** `FadeOverIcons` and `IconOpacity`, which can be changed while you play.
- **For developers:** MinHook and GoogleTest are pinned to exact commits, the build script finds any
  Visual Studio 2022, and `tools/port-check.py` checks the mod against another game build.

[docs/PORTING.md](docs/PORTING.md) has the details. For the original look, or ready-made downloads, use
[the original mod](https://github.com/UriFuentes/gta6-speedometer).

## The mod

A speed ring in **mph** in the bottom right corner of the minimap while you drive. The bar turns pink
when you go over the road's speed limit.

There are two versions. Pick one:

| File | What you get |
| --- | --- |
| `SpeedometerLimit.asi` | the speed ring, and a speed limit sign beside it that appears when you are within 5 mph of the limit or over it |
| `Speedometer.asi` | the speed ring only |

## Install

1. Close the game.
2. [Build the mod](#build-it-yourself). This fork has no ready-made download.
3. Copy one of the two `.asi` files into your runner's `mods` folder:

   | Runner | Folder |
   | --- | --- |
   | Darner | `%LOCALAPPDATA%\darner\mods` |
   | Vodka Continued | in the launcher: **Mods > Folders > Open folder** |
   | Larp More Better | the `mods` folder next to `larp-launcher.exe` (make it if it is missing) |

4. Start the game and get in a car.

Use only one of the two versions at a time.

**To remove it,** delete the `.asi` file. Your saves are never touched.

## Dependencies

**To use it:**

- The Xbox Series X version of the game, build 1.0.2.1.
- A runner that loads `.asi` mods. Larp More Better 0.8.1 does this itself, so **VISE is not needed**
  there. A runner that does not load `.asi` files needs a separate loader.

There is nothing else to install: MinHook is built into the `.asi`, and so is the Visual C++ runtime.

**To build it:**

| Dependency | Version | Used for |
| --- | --- | --- |
| Visual Studio 2022 or its Build Tools, with C++ and its CMake tools | CMake 3.28 or newer | compiling |
| Git | any recent | fetching the two libraries below |
| [MinHook](https://github.com/TsudaKageyu/minhook) | 1.3.4, fetched by the build | hooking the game's functions; part of the mod |
| [GoogleTest](https://github.com/google/googletest) | 1.15.2, fetched by the build | tests only; not part of the mod |
| Python 3 | optional | only for `tools/port-check.py` |

## Does it work with my runner?

You need the Xbox Series X version of the game, build **1.0.2.1**. On any other build the mod does
nothing.

This fork has only been used in game with Larp More Better 0.8.1. The table is the original mod's.

| Runner | Status of the original |
| --- | --- |
| Darner | Works. Version 0.3.0 was tested in game; later versions only change the start-up checks. |
| Vodka Continued 1.1.4 | Made to work, both Native and Legacy. Checked against its source code, not tested in game yet. |
| Larp More Better 0.9.1 | Made to work from 0.3.2. Checked against its source code, not tested in game yet. |
| VODKA (the original) | Should work the same way as Vodka Continued's Legacy mode. Not tested in game. |
| PengVIn | Does not work. PengVIn runs on Linux and this is a Windows mod. |

If nothing shows up, open `Speedometer\Speedometer.log` in the `mods` folder. It says why.

## Good to know

- Planes and helicopters keep the game's own altimeter, so the speed is not shown there.
- The ring is full at 120 mph.
- Off the road there is no speed limit, so there is no sign and the bar stays teal.

## Move it, or change the fading

The first run creates `Speedometer\Speedometer.ini` in the `mods` folder:

    [Speedometer]
    MarginRight=-1
    MarginBottom=-1
    FadeOverIcons=1
    IconOpacity=35

`-1` is the normal place. Any other number is a distance from the minimap's edge in the game's UI
units. Saving the file moves the speedometer while you play.

`FadeOverIcons` turns the see-through effect over minimap icons on (`1`) or off (`0`). `IconOpacity` is
how solid the ring or the sign stays over an icon, in percent.

## How it works

The first time you drive, the mod adds three widgets of the game's own kinds to the minimap's frame:
a shape that the mod paints, and two texts that copy the font of the minimap's altimeter text. After
that it only shows, hides and updates them. The game's own widgets are not changed.

The speed limit is the one the game stores for the road you are on, rounded to 5 mph. Junctions have
no limit of their own, so the last one is kept for 3 seconds.

If the ring cannot be added or never appears, the mod writes "57 mph" into the idle altimeter text
instead. It hooks two functions, and refuses to start if any function it uses does not hold the code
it expects.

## Build it yourself

You need Visual Studio 2022 or its Build Tools, with C++ and CMake. The first build downloads MinHook
and GoogleTest from GitHub.

    powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Config Release

The two `.asi` files end up in `build\Release`.

## Credits

The original mod is [gta6-speedometer](https://github.com/UriFuentes/gta6-speedometer) by
[UriFuentes](https://github.com/UriFuentes), under the MIT License. This fork keeps that
[license](LICENSE).

The idea of using the idle altimeter text, the player-vehicle pointer and the velocity offsets come
from [nvianin/GTA-VI-Minimap-Speedometer](https://github.com/nvianin/GTA-VI-Minimap-Speedometer)
(MIT). See `THIRD_PARTY_NOTICES.txt`.

This is an unofficial fan project, not affiliated with Rockstar Games or Take-Two Interactive. It
contains no game files.
