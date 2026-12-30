# Speedometer Compact

A mod based on [UriFuentes/gta6-speedometer](https://github.com/UriFuentes/gta6-speedometer), which puts
a speed ring and the road's speed limit on the minimap. UriFuentes made it and did most of the work; I
wanted it smaller and out of the way of the map icons.

![The ring and sign while driving, near the limit, over the limit, and see-through over a map icon](preview.png)

What I changed:

- The ring is about a third smaller, the same height as the limit sign.
- The sign sits to the left of the ring and fades in. It used to slide out from behind it.
- The ring and sign go see-through when a map icon is under them. It guesses wrong now and then.
- You can turn off the speedometer or the speed limit sign and keep just the other.
- Settings for the see-through effect, size, colors, and when the sign and the color change show up.
- mph or km/h from one setting, with the same download. The original has it too.
- A Linux version.

## Install

Download the Windows or Linux zip from [releases](../../releases/latest).

Windows builds: put `SpeedometerLimit.asi` in your `mods` folder. You don't need VISE if your build
loads `.asi` mods itself.

Linux builds: put the `speedometer` folder in your `mods` folder and switch it on in the launcher's
Mods tab. This is for PengVIn's native mods and needs glibc 2.38 or newer. It passes its tests but
nobody has tried it in the game yet, so let me know how it goes.

## Settings

On Windows they're in `mods\Speedometer\Speedometer.ini`, created on first run, and you can edit it
while playing. On Linux they're in the pause menu under Mods, with a list of colors
to pick from.

    Units=mph           kmh for km/h, changes the speed and the limit
    RoundLimits=0       1 to round km/h limits to the nearest 10
    ShowSpeedometer=1   0 to hide the ring
    ShowSpeedLimit=1    0 to hide the sign
    AlwaysShowLimit=0   1 to keep the sign up, not just near the limit
    LimitLeeway=0       how far over the limit before the ring changes color
    Size=100            percent, 50 to 200
    RingColor=23E6CF    any RRGGBB color
    OverColor=FF5F98    the color over the limit
    MarginRight=-1      distance from the minimap's edge, -1 for the default
    MarginBottom=-1
    FadeOverIcons=1     0 to keep it solid
    IconOpacity=35      percent, how solid it stays over an icon

With the ring off, the sign moves into its place. If you're updating, new settings are added to your
ini and yours are kept.

Limits come from the game, which stores one for each road. In km/h they're converted exactly, so 70 mph
shows as 113. With `RoundLimits=1` it shows as 110, and the ring turns pink above 110.

Normally the sign shows up within 5 mph (8 km/h) of the limit, and the ring turns pink above it. If
nothing shows up in a car, check the log: `mods\Speedometer\Speedometer.log`, or `mods/.pengvin/logs/speedometer.log`.

## Building

Windows needs Visual Studio 2022 with C++ and CMake 3.28+, and Git. The build downloads
[MinHook](https://github.com/TsudaKageyu/minhook) 1.3.4, which is compiled into the mod, and
[GoogleTest](https://github.com/google/googletest) 1.15.2 for the tests.

    powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Config Release

Linux only needs g++ 13+. PengVIn's mod header is included.

    sh tools/build-linux.sh

## Credits

[UriFuentes](https://github.com/UriFuentes/gta6-speedometer) for the original mod, and
[nvianin](https://github.com/nvianin/GTA-VI-Minimap-Speedometer) for the altimeter text idea and the
vehicle offsets it builds on. MIT licensed, see [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).
