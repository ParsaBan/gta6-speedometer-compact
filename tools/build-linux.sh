#!/bin/sh
# Builds and tests the Linux version. Needs only g++ 13 or newer.
#   tools/build-linux.sh [path to the game's exe, for the test against its code]
set -eu
cd "$(dirname "$0")/.."
out=${OUT:-build-linux}
mkdir -p "$out/speedometer"
# The two silenced warnings are about style, and a false alarm in GCC about std::optional.
flags="-std=c++20 -O2 -Wall -Wextra -Werror -Wno-missing-field-initializers -Wno-maybe-uninitialized
  -Isrc -isystem third_party/pengvin-mod"
rm -f "$out"/*.o "$out"/linux_test "$out"/speedometer/libspeedometer.so
jobs=
for f in src/core/*.cpp src/linux/*.cpp src/game/gauge_render.cpp src/game/image.cpp \
  src/game/map_icons.cpp src/game/minimap_driver.cpp src/game/mod.cpp src/game/player_vehicle.cpp \
  src/game/ring_hud.cpp src/game/road_limit.cpp; do
  # shellcheck disable=SC2086
  g++ $flags -fPIC -fvisibility=hidden -c "$f" -o "$out/$(basename "$f" .cpp).o" &
  jobs="$jobs $!"
done
# shellcheck disable=SC2086
g++ $flags tests/linux_test.cpp -ldl -o "$out/linux_test" &
jobs="$jobs $!"
failed=0
for j in $jobs; do wait "$j" || failed=1; done
[ $failed = 0 ] || exit 1
g++ -shared -static-libstdc++ -static-libgcc -Wl,-z,defs -Wl,-z,now -Wl,--exclude-libs,ALL -s \
  "$out"/*.o -o "$out/speedometer/libspeedometer.so"
cp linux/mod.toml LICENSE THIRD_PARTY_NOTICES.txt "$out/speedometer/"
"$out/linux_test" "$out/speedometer/libspeedometer.so" "${1:-}"
