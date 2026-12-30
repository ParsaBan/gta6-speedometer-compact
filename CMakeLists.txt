cmake_minimum_required(VERSION 3.28)
project(Speedometer LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT: the shipped .asi must not need the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "" FORCE)
add_compile_options(/W4 /permissive- /utf-8)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)

include(cmake/deps.cmake)

add_library(sp_mod STATIC
  src/core/speed.cpp
  src/core/layout.cpp
  src/core/shape_path.cpp
  src/core/gauge.cpp
  src/core/limit_sign.cpp
  src/core/cover.cpp
  src/game/safe_mem.cpp
  src/game/image.cpp
  src/game/hookset.cpp
  src/game/player_vehicle.cpp
  src/game/minimap_driver.cpp
  src/game/road_limit.cpp
  src/game/map_icons.cpp
  src/game/gauge_render.cpp
  src/game/ring_hud.cpp
  src/game/mod.cpp
  src/plugin/log.cpp
  src/plugin/config.cpp)
target_include_directories(sp_mod PUBLIC src)
target_link_libraries(sp_mod PUBLIC minhook user32)

# The same mod twice: the ring alone, and the ring with the speed limit sign.
foreach(name Speedometer SpeedometerLimit)
  add_library(${name} SHARED src/plugin/dllmain.cpp)
  target_link_libraries(${name} PRIVATE sp_mod)
  set_target_properties(${name} PROPERTIES SUFFIX ".asi" PREFIX "")
endforeach()
target_compile_definitions(SpeedometerLimit PRIVATE SPEEDOMETER_LIMIT_SIGN)

enable_testing()
add_executable(sp_tests tests/image_test.cpp tests/hookset_test.cpp tests/speed_test.cpp
  tests/layout_test.cpp tests/player_vehicle_test.cpp tests/minimap_driver_test.cpp
  tests/addresses_test.cpp tests/config_test.cpp tests/shape_path_test.cpp tests/gauge_test.cpp
  tests/limit_sign_test.cpp tests/road_limit_test.cpp tests/ring_hud_test.cpp
  tests/gauge_render_test.cpp tests/cover_test.cpp tests/map_icons_test.cpp)
target_link_libraries(sp_tests PRIVATE sp_mod GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(sp_tests DISCOVERY_MODE PRE_TEST)
