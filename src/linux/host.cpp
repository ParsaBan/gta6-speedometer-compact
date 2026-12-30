#include "linux/host.h"

#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>

#include "game/hookset.h"
#include "game/safe_mem.h"
#include "plugin/log.h"

namespace {

std::atomic<const pengvin_host_api_t*> gHost{nullptr};
std::atomic<int> gUsers{0};

struct Copy {
  void* dst;
  const void* src;
  std::size_t n;
};

}  // namespace

HostUse::HostUse() {
  gUsers.fetch_add(1);
  host_ = gHost.load();
}
HostUse::~HostUse() { gUsers.fetch_sub(1); }

void hostOpen(const pengvin_host_api_t* host) { gHost.store(host); }

void hostClose() {
  gHost.store(nullptr);
  for (int i = 0; i < 500 && gUsers.load() != 0; ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

bool runGuarded(void (*fn)(std::uintptr_t), std::uintptr_t arg) {
  const HostUse host;
  if (!host) return false;
  std::uint32_t signal = 0;
  std::uintptr_t at = 0;
  return host->memory_ext.run_guarded(host->memory_ext.ctx, fn, arg, &signal, &at);
}

bool safeCopy(void* dst, const void* src, std::size_t n) {
  const Copy c{dst, src, n};
  return runGuarded(
      [](std::uintptr_t arg) {
        const Copy& copy = *reinterpret_cast<const Copy*>(arg);
        std::memcpy(copy.dst, copy.src, copy.n);
      },
      reinterpret_cast<std::uintptr_t>(&c));
}

void logLine(std::string_view line) {
  const HostUse host;
  if (!host) return;
  host->log(host->ctx, PENGVIN_LOG_INFO,
            {reinterpret_cast<const std::uint8_t*>(line.data()), line.size()});
}

bool HookSet::install(std::uintptr_t base, std::size_t imageSize, std::span<const HookSpec> specs) {
  const HostUse host;
  if (!host || initialised_ || specs.empty()) return false;
  initialised_ = true;
  for (const HookSpec& s : specs) {
    const std::uintptr_t target = base + s.rva;
    if (s.rva + s.prologue.size() > imageSize ||
        !host->hooks.install_detour(host->hooks.ctx, target, s.prologue.data(), s.prologue.size(),
                                    reinterpret_cast<std::uintptr_t>(s.detour),
                                    reinterpret_cast<std::uintptr_t*>(s.original))) {
      logLine("hook refused at rva " + std::to_string(s.rva));
      removeAll();
      return false;
    }
    targets_.push_back(reinterpret_cast<void*>(target));
  }
  return true;
}

bool HookSet::removeAll() {
  const HostUse host;
  bool ok = static_cast<bool>(host);
  for (void* t : targets_)
    ok = ok && host->hooks.remove_detour(host->hooks.ctx, reinterpret_cast<std::uintptr_t>(t));
  targets_.clear();
  initialised_ = false;
  return ok;
}
