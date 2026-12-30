// Loads the built library the way the loader does and drives it through the game's own code, read
// from the file on disk. The game is never started. The parts that need a running game (making
// widgets, its heap, its roads) are stood in for; the painting is the game's.
//   linux_test <libspeedometer.so> [game exe]
#include <dlfcn.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "game/abi.h"
#include "game/addresses.h"
#include "game/image.h"
#include "pengvin_mod.h"

namespace {

#define CHECK(x) \
  do { \
    if (!(x)) { \
      std::printf("FAILED line %d: %s\n", __LINE__, #x); \
      std::exit(1); \
    } \
  } while (0)

std::string gLog;
std::map<std::uintptr_t, std::uintptr_t> gDetours;
std::vector<std::int64_t> gStored;  // each setting at its default; its id is its place, from 1
pengvin_config_id_t store(std::int64_t v) { gStored.push_back(v); return static_cast<pengvin_config_id_t>(gStored.size()); }
int gOriginalTicks = 0, gRefuseHook = -1;
std::map<std::string, pengvin_config_bool_fn> gSetBool;
std::map<std::string, pengvin_config_int_fn> gSetInt;
std::map<std::string, pengvin_config_choice_fn> gSetChoice;

// The loader's fault guard.
thread_local sigjmp_buf* gGuard = nullptr;
int gFaults = 0;
void onFault(int s) {
  if (!gGuard) {
    std::printf("FAILED: unguarded fault, signal %d\n", s);
    _exit(1);
  }
  ++gFaults;
  siglongjmp(*gGuard, s);
}
bool guarded(std::uintptr_t, pengvin_guarded_fn fn, std::uintptr_t arg, std::uint32_t* sig, std::uintptr_t*) {
  sigjmp_buf here, *before = gGuard;
  gGuard = &here;
  const int s = sigsetjmp(here, 1);
  if (s == 0) fn(arg);
  gGuard = before;
  *sig = s;
  return s == 0;
}

GAME_ABI void originalTick(void*) { ++gOriginalTicks; }

pengvin_host_api_t makeHost(std::uintptr_t base) {
  pengvin_host_api_t h{};
  h.abi_version = PENGVIN_MOD_ABI_VERSION;
  h.size = offsetof(pengvin_host_api_t, gpu_ext);  // the oldest loader it accepts
  h.title_base = base;
  h.title_image_size = kTitleSizeOfImage;
  h.log = [](std::uintptr_t, pengvin_log_level_t, pengvin_utf8_t m) {
    gLog.append(reinterpret_cast<const char*>(m.data), m.len).push_back('\n');
  };
  h.config.register_int = [](std::uintptr_t, pengvin_utf8_t key, pengvin_utf8_t, pengvin_utf8_t, std::int64_t normal,
                             std::int64_t, std::int64_t, std::int64_t, pengvin_config_int_fn f, std::uintptr_t) {
    gSetInt[std::string(reinterpret_cast<const char*>(key.data), key.len)] = f;
    return store(normal);
  };
  h.config.register_bool = [](std::uintptr_t, pengvin_utf8_t key, pengvin_utf8_t, pengvin_utf8_t, bool normal,
                              pengvin_config_bool_fn f, std::uintptr_t) {
    gSetBool[std::string(reinterpret_cast<const char*>(key.data), key.len)] = f;
    return store(normal);
  };
  h.config.register_choice = [](std::uintptr_t, pengvin_utf8_t key, pengvin_utf8_t, pengvin_utf8_t, const pengvin_utf8_t*,
                                std::size_t n, std::uint32_t normal, pengvin_config_choice_fn f, std::uintptr_t) {
    CHECK(normal < n);
    gSetChoice[std::string(reinterpret_cast<const char*>(key.data), key.len)] = f;
    return store(normal);
  };
  h.config.get_int = [](std::uintptr_t, pengvin_config_id_t id) { return gStored.at(id - 1); };
  h.config.get_bool = [](std::uintptr_t, pengvin_config_id_t id) { return gStored.at(id - 1) != 0; };
  h.config.get_choice = [](std::uintptr_t, pengvin_config_id_t id) { return static_cast<std::uint32_t>(gStored.at(id - 1)); };
  h.memory_ext.run_guarded = guarded;
  h.hooks.install_detour = [](std::uintptr_t, std::uintptr_t at, const std::uint8_t* want, std::size_t n,
                              std::uintptr_t to, std::uintptr_t* original) {
    if (static_cast<int>(gDetours.size()) == gRefuseHook) return false;
    CHECK(n >= 5 && n <= 32 && std::memcmp(reinterpret_cast<void*>(at), want, n) == 0);
    gDetours[at] = to;
    *original = reinterpret_cast<std::uintptr_t>(&originalTick);
    return true;
  };
  h.hooks.remove_detour = [](std::uintptr_t, std::uintptr_t at) { return gDetours.erase(at) == 1; };
  return h;
}

constexpr std::uintptr_t kBase = 0x140000000;
std::uint8_t* image() { return reinterpret_cast<std::uint8_t*>(kBase); }

template <class T>
T& at(void* p, std::size_t offset) { return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(p) + offset); }

void mapGame(const char* path) {
  std::ifstream f(path, std::ios::binary);
  CHECK(f);
  std::vector<char> h(0x1000);
  f.read(h.data(), h.size());
  const auto pe = at<std::uint32_t>(h.data(), 0x3C);
  const auto sections = at<std::uint16_t>(h.data(), pe + 6);
  const auto first = pe + 24 + at<std::uint16_t>(h.data(), pe + 20);
  CHECK(mmap(image(), at<std::uint32_t>(h.data(), pe + 24 + 56), PROT_READ | PROT_WRITE | PROT_EXEC,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE | MAP_NORESERVE, -1, 0) == image());
  std::memcpy(image(), h.data(), h.size());
  for (int i = 0; i < sections; ++i) {
    char* s = h.data() + first + 40 * i;
    f.seekg(at<std::uint32_t>(s, 20));
    f.read(reinterpret_cast<char*>(image() + at<std::uint32_t>(s, 12)),
           std::min(at<std::uint32_t>(s, 16), at<std::uint32_t>(s, 8)));
    f.clear();
  }
}

void standIn(const rva::Fn& f, void* to) {
  std::uint8_t jump[12]{0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
  std::memcpy(jump + 2, &to, 8);
  std::memcpy(image() + f.rva, jump, sizeof jump);
}

void* fresh(std::size_t n = 0x400) { return std::calloc(1, n); }

void* gPath = nullptr;
int gPaints = 0;
void* gNode = nullptr;  // the road under the car
std::map<void*, std::string> gTexts;

GAME_ABI void* newWidget() { return fresh(); }
GAME_ABI std::uint8_t insertChild(void* panel, void* child, std::uint32_t) {
  auto& count = at<std::uint32_t>(panel, widget::kChildCount);
  CHECK(count < at<std::uint32_t>(panel, widget::kChildCapacity));
  at<void**>(panel, widget::kChildren)[count++] = child;
  at<void*>(child, widget::kParent) = panel;
  return 1;
}
GAME_ABI void markDirty(void* w, std::uint32_t bits) { at<std::uint32_t>(w, widget::kDirty) |= bits; }
GAME_ABI void setVisible(void* w, std::uint8_t v) { at<std::uint8_t>(w, widget::kVisible) = at<std::uint8_t>(w, widget::kShown) = v; }
GAME_ABI void setText(void* w, const char* s) { gTexts[w] = s; at<float>(w, widget::kSize) = at<float>(w, widget::kSize + 4) = 20; }
GAME_ABI void setOpacity(void* w, std::uint8_t v) { at<std::uint8_t>(w, widget::kOpacity) = v; }
GAME_ABI void nothing(void*) {}
GAME_ABI void* heapEnter(void* saved, std::uint32_t) { std::memset(saved, 0, 8); return nullptr; }
GAME_ABI void heapLeave(std::uintptr_t) {}
GAME_ABI void* heapAlloc(std::uint64_t, std::uint64_t n) { return fresh(n); }
GAME_ABI std::uintptr_t route(std::uint32_t) { return 0x1000000; }
volatile std::uintptr_t gBadAddress = 8;
GAME_ABI std::uintptr_t badRoute(std::uint32_t) { return *reinterpret_cast<volatile std::uintptr_t*>(gBadAddress); }
GAME_ABI std::uintptr_t roadNode(std::uintptr_t) { return reinterpret_cast<std::uintptr_t>(gNode); }
GAME_ABI void setNodePath(void*, void* p) { if (p) { gPath = p; ++gPaints; } }
GAME_ABI std::uint8_t nodeValid(void*) { return 1; }
GAME_ABI void widgetRender(void*, void*) {}
GAME_ABI void* shapeAlloc(void*, std::uint64_t n, void*) { return fresh(n); }
GAME_ABI void* shapeRealloc(void*, void* p, std::uint64_t n) { return std::realloc(p, n); }
GAME_ABI void shapeFree(void*, void* p) { std::free(p); }
GAME_ABI void* shapeAllocNear(void*, void* owner, std::uint64_t n) { return owner ? fresh(n) : nullptr; }

template <class F>
void* p(F f) { return reinterpret_cast<void*>(f); }

void standIns() {
  standIn(rva::kNewShape, p(&newWidget));
  standIn(rva::kNewText, p(&newWidget));
  standIn(rva::kInsertChild, p(&insertChild));
  standIn(rva::kMarkDirty, p(&markDirty));
  standIn(rva::kSetVisible, p(&setVisible));
  standIn(rva::kSetText, p(&setText));
  standIn(rva::kSetOpacity, p(&setOpacity));
  standIn(rva::kInvalidateLayout, p(&nothing));
  standIn(rva::kHeapEnter, p(&heapEnter));
  standIn(rva::kHeapLeave, p(&heapLeave));
  standIn(rva::kHeapAlloc, p(&heapAlloc));
  standIn(rva::kVehicleRoute, p(&route));
  standIn(rva::kRouteRoadNode, p(&roadNode));
  standIn(rva::kSetNodePath, p(&setNodePath));
  standIn(rva::kNodeValid, p(&nodeValid));
  standIn(rva::kWidgetRender, p(&widgetRender));
  static void* vt[32]{};
  vt[0x50 / 8] = p(&shapeAlloc);
  vt[0x58 / 8] = p(&shapeRealloc);
  vt[0x60 / 8] = p(&shapeFree);
  vt[0x70 / 8] = p(&shapeAllocNear);
  static void* allocator = vt;
  at<void*>(image(), rva::kShapeAllocator) = &allocator;
}

}  // namespace

int main(int argc, char** argv) {
  CHECK(argc >= 2);
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  struct sigaction act {};
  act.sa_handler = onFault;
  act.sa_flags = SA_NODEFER;
  sigaction(SIGSEGV, &act, nullptr);
  sigaction(SIGBUS, &act, nullptr);

  void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
  if (!lib) std::printf("%s\n", dlerror());
  CHECK(lib);
  const auto entry = reinterpret_cast<bool (*)(const pengvin_host_api_t*, pengvin_mod_callbacks_t*)>(
      dlsym(lib, PENGVIN_MOD_ENTRY_SYMBOL));
  CHECK(entry);
  pengvin_mod_callbacks_t calls{};
  calls.size = sizeof calls;

  // Not our game: it must refuse and leave nothing behind.
  static std::uint8_t other[0x1000]{};
  pengvin_host_api_t host = makeHost(reinterpret_cast<std::uintptr_t>(other));
  CHECK(!entry(&host, &calls) && gDetours.empty() && !calls.shutdown);
  host.abi_version = 2;
  CHECK(!entry(&host, &calls));
  CHECK(!entry(nullptr, &calls));
  std::puts("ok: refuses an unknown game and an unknown loader");
  if (argc < 3 || !*argv[2]) {
    std::puts("SKIPPED: the rest needs the game's exe");
    return 0;
  }

  mapGame(argv[2]);
  host = makeHost(kBase);
  gRefuseHook = 1;
  CHECK(!entry(&host, &calls) && gDetours.empty());  // the first hook is taken out again
  gRefuseHook = -1;
  gLog.clear();
  CHECK(entry(&host, &calls) && calls.shutdown && gDetours.size() == 2);
  CHECK(gLog.find("hooks installed") != std::string::npos);
  std::puts("ok: every game function matches, both hooks in");
  standIns();

  // A minimap frame with the game's text in it, and a car.
  void *cm = fresh(), *text = fresh(), *inner = fresh(), *panel = fresh();
  at<void*>(cm, minimap::kAltimeterText) = text;
  at<void*>(text, widget::kParent) = inner;
  at<void*>(inner, widget::kParent) = panel;
  at<void*>(panel, widget::kChildren) = fresh(8);
  at<std::uint32_t>(panel, widget::kChildCount) = at<std::uint32_t>(panel, widget::kChildCapacity) = 1;
  at<void**>(panel, widget::kChildren)[0] = inner;
  at<float>(panel, widget::kSize) = 764;
  at<float>(panel, widget::kSize + 4) = 496;
  at<std::uint8_t>(panel, widget::kShown) = 1;
  const auto tick = reinterpret_cast<void (GAME_ABI*)(void*)>(gDetours.at(kBase + rva::kMinimapTick.rva));
  tick(cm);  // on foot
  CHECK(gOriginalTicks == 1 && at<std::uint32_t>(panel, widget::kChildCount) == 1);

  void *car = fresh(), *inst = fresh(), *body = fresh();
  at<std::uint32_t>(car, 0x9C) = 0x40001;
  at<void*>(car, 0x38) = inst;
  at<void*>(inst, 0x28) = body;
  at<float>(body, 0x80) = 22.352f;  // 50 mph
  gNode = fresh();
  at<std::uint16_t>(gNode, road_node::kSpeedLimit) = 0x4D07;  // 45 mph
  at<void*>(image(), rva::kPlayerVehicle) = car;
  tick(cm);
  CHECK(at<std::uint32_t>(panel, widget::kChildCount) == 4);
  void** kids = at<void**>(panel, widget::kChildren);
  CHECK(kids[0] == inner && gTexts[kids[2]] == "50" && gTexts[kids[3]] == "mph");
  CHECK(gLog.find("road limit 45 mph") != std::string::npos);
  std::puts("ok: speed, limit and widgets");

  // The game repaints the ring through the vtable the mod gave it.
  at<float>(kids[1], widget::kSize) = 129;
  at<float>(kids[1], widget::kSize + 4) = 66;
  const auto paint = [&] {
    reinterpret_cast<void (GAME_ABI*)(void*, void*)>(at<void**>(kids[1], 0)[31])(kids[1], fresh());
  };
  paint();
  CHECK(gPaints == 1 && at<std::uint64_t>(gPath, 0x20) > 0 && at<std::uint64_t>(gPath, 0x38) > 0 &&
        at<std::uint64_t>(gPath, 0x70) > 0);  // fills, strokes, commands
  tick(cm);
  CHECK(gLog.find("ring on screen") != std::string::npos);
  std::puts("ok: painted by the game's own code");

  // An icon under the ring fades it, and the setting turns that off. The camera puts the arrow in
  // the middle and x, y straight onto the screen.
  auto* view = static_cast<std::uint8_t*>(std::calloc(1, 0x1A000));
  for (int i = 0; i < 4; ++i)
    at<float>(view, map_camera::kView + 20 * i) = at<float>(view, map_camera::kProjection + 20 * i) = 1;
  auto* icons = static_cast<std::uint8_t*>(std::calloc(map_icon::kMaxRecords, map_icon::kStride));
  at<float>(icons, map_icon::kPosition) = 2 * (764 - 93.5f - 33) / 764 - 1;
  at<float>(icons, map_icon::kPosition + 4) = 1 - 2 * (496 - 93.5f - 33) / 496;
  at<float>(icons, map_icon::kRangeSq) = 90000;
  at<std::uint8_t>(icons, map_icon::kKind) = map_icon::kKindEdge;
  at<void*>(image(), rva::kIconPool) = icons;
  at<void*>(cm, minimap::kViewport) = view;
  const auto run = [&](int ms) {
    for (int i = 0; i < ms / 10; ++i) {
      tick(cm);
      usleep(10000);
    }
  };
  run(1200);
  const int faded = at<std::uint8_t>(kids[2], widget::kOpacity);
  gSetBool.at("fade_over_icons")(0, 9, false);
  run(1200);
  const int solid = at<std::uint8_t>(kids[2], widget::kOpacity);
  std::printf("opacity over an icon %d%%, with fading off %d%%\n", faded, solid);
  CHECK(faded == 35 && solid == 100);
  gSetInt.at("margin_right")(0, 1, 200);
  tick(cm);
  CHECK(at<float>(kids[1], widget::kMargins + 8) == 200);
  std::puts("ok: fading and live settings");

  // Each part can be switched off, and back on, while driving.
  const auto visible = [&](int i) { return at<std::uint8_t>(kids[i], widget::kVisible) == 1; };
  const auto fills = [&] { paint(); return at<std::uint64_t>(gPath, 0x20); };
  CHECK(visible(1) && visible(2) && visible(3) && fills() == 2);  // plate and disc
  gSetBool.at("show_speed_limit")(0, 9, false);
  tick(cm);
  CHECK(visible(1) && visible(2) && fills() == 1);
  gSetBool.at("show_speedometer")(0, 9, false);
  tick(cm);
  CHECK(!visible(1) && !visible(2) && !visible(3));
  gSetBool.at("show_speed_limit")(0, 9, true);
  run(600);
  CHECK(visible(1) && !visible(2) && !visible(3) && fills() == 1);
  gSetBool.at("show_speedometer")(0, 9, true);
  tick(cm);
  CHECK(visible(1) && visible(2) && visible(3) && fills() == 2);
  std::puts("ok: speedometer and speed limit on and off");

  gSetBool.at("use_kmh")(0, 1, true);
  tick(cm);
  CHECK(gTexts[kids[2]] == "80" && gTexts[kids[3]] == "km/h");
  CHECK(gLog.find("road limit 72 km/h") != std::string::npos);
  gSetBool.at("round_limits")(0, 1, true);
  tick(cm);
  CHECK(gLog.find("road limit 70 km/h") != std::string::npos);
  gSetBool.at("round_limits")(0, 1, false);
  gSetBool.at("use_kmh")(0, 1, false);
  tick(cm);
  CHECK(gTexts[kids[2]] == "50" && gTexts[kids[3]] == "mph");
  std::puts("ok: km/h, rounded limits, and back");

  // The last stroke painted is the bar. The car does 50 on a 45 road.
  const auto bar = [&] {
    paint();
    const auto n = at<std::uint64_t>(gPath, 0x38);
    return at<std::uint32_t>(at<void*>(gPath, 0x30), (n - 1) * 0x28 + 0x10);
  };
  run(100);
  CHECK(bar() == 0xFFFF5F98);
  gSetChoice.at("over_color")(0, 1, 5);
  tick(cm);
  CHECK(bar() == 0xFFFF9F2E);
  gSetInt.at("limit_leeway")(0, 1, 5);
  gSetChoice.at("ring_color")(0, 1, 2);
  run(500);
  CHECK(bar() == 0xFF4AA8FF);
  gSetInt.at("size")(0, 1, 150);
  tick(cm);
  CHECK(at<float>(kids[1], widget::kFixedSize) == 129 * 1.5f && at<std::int16_t>(kids[2], widget::kPointSize) == 39);
  at<float>(body, 0x80) = 4.4704f;  // 10 mph
  run(1200);
  CHECK(fills() == 1);
  gSetBool.at("always_show_limit")(0, 1, true);
  run(400);
  CHECK(fills() == 2);
  std::puts("ok: colors, leeway, size and always-on sign");

  // Bad memory anywhere is survived.
  standIn(rva::kVehicleRoute, p(&badRoute));
  at<void*>(inst, 0x28) = reinterpret_cast<void*>(0x123450000);
  const int faults = gFaults;
  tick(cm);
  CHECK(gFaults > faults);
  std::puts("ok: bad pointers are caught");

  at<void*>(image(), rva::kPlayerVehicle) = nullptr;
  tick(cm);
  CHECK(!at<std::uint8_t>(kids[1], widget::kVisible));
  calls.shutdown(calls.user);
  CHECK(gDetours.empty());
  tick(cm);  // a last call that was already on its way
  paint();
  std::puts("ok: hidden on foot, clean stop\nall passed");
}
