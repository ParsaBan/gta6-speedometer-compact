#pragma once
#include <cstdint>

#include "pengvin_mod.h"

// The loader's services. Set once at start-up; after hostClose() every use fails softly, because
// the game may still call into the mod while it shuts down.
void hostOpen(const pengvin_host_api_t* host);
void hostClose();

// Holds the services in place while they are used. False when they are gone.
class HostUse {
 public:
  HostUse();
  ~HostUse();
  HostUse(const HostUse&) = delete;
  HostUse& operator=(const HostUse&) = delete;
  explicit operator bool() const { return host_ != nullptr; }
  const pengvin_host_api_t* operator->() const { return host_; }

 private:
  const pengvin_host_api_t* host_;
};

// Runs fn(arg). False if it hit bad memory, or could not be run.
bool runGuarded(void (*fn)(std::uintptr_t), std::uintptr_t arg);
