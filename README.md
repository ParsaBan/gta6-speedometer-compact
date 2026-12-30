# Speedometer

A mod based on [UriFuentes/gta6-speedometer](https://github.com/UriFuentes/gta6-speedometer), which puts
a mph ring and the road's speed limit on the minimap. UriFuentes made it and did most of the work; I
wanted it smaller and out of the way of the map icons.

What I changed:

- The ring is about a third smaller, the same height as the limit sign.
- The sign sits to the left of the ring and fades in. It used to slide out from behind it.
- The ring and sign go see-through when a map icon is under them. It guesses wrong now and then.
- `FadeOverIcons` and `IconOpacity` settings.

## Install

Windows builds: close the game, download `SpeedometerLimit.zip` from [releases](../../releases/latest)
and put the `.asi` in your `mods` folder. Delete it to uninstall. You don't need VISE if your build
loads `.asi` mods itself.

Linux builds: not yet.

If nothing shows up in a car, check `mods\Speedometer\Speedometer.log`.

## Settings

`mods\Speedometer\Speedometer.ini` is created on first run. You can edit it while playing.

    MarginRight=-1      distance from the minimap's edge, -1 for the default
    MarginBottom=-1
    FadeOverIcons=1     0 to keep it solid
    IconOpacity=35      percent, how solid it stays over an icon

The sign shows up within 5 mph of the limit, and the ring turns pink above it.

## Building

Needs Visual Studio 2022 with C++ and CMake 3.28+, and Git. The build downloads
[MinHook](https://github.com/TsudaKageyu/minhook) 1.3.4, which is compiled into the mod, and
[GoogleTest](https://github.com/google/googletest) 1.15.2 for the tests.

    powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Config Release

## Credits

[UriFuentes](https://github.com/UriFuentes/gta6-speedometer) for the original mod, and
[nvianin](https://github.com/nvianin/GTA-VI-Minimap-Speedometer) for the altimeter text idea and the
vehicle offsets it builds on. MIT licensed, see [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).
