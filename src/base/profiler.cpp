// TriSprite | Copyright (C) 2026  TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "base/profiler.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>

namespace base {
namespace profiler {

namespace {

struct Stat {
  bool isTime = true;
  long n = 0;
  double sum = 0, max = 0;
};

struct State {
  std::mutex mutex;
  std::map<std::string, Stat> stats;
  double lastPrint = 0;
  FILE* out = nullptr;
};

State& state()
{
  static State s;
  return s;
}

FILE* output()
{
  State& s = state();
  if (!s.out) {
    const char* v = std::getenv("TRISPRITE_PROFILE");
    if (v && std::strcmp(v, "1") != 0 && *v)
      s.out = std::fopen(v, "a");
    if (!s.out)
      s.out = stderr;
  }
  return s.out;
}

// Prints and resets the stats when a second has passed. Needs the mutex.
void maybePrint(State& s, double now)
{
  if (s.lastPrint == 0) {
    s.lastPrint = now;
    return;
  }
  const double elapsed = now - s.lastPrint;
  if (elapsed < 1000.0)
    return;

  FILE* f = output();
  std::fprintf(f, "[profile] %.2f s\n", elapsed / 1000.0);
  for (auto& kv : s.stats) {
    const Stat& st = kv.second;
    if (st.n == 0)
      continue;
    if (st.isTime)
      std::fprintf(f, "  %-26s n=%5ld  avg=%8.3f ms  max=%8.3f ms  total=%8.1f ms\n",
                   kv.first.c_str(), st.n, st.sum / st.n, st.max, st.sum);
    else
      std::fprintf(f, "  %-26s n=%5ld  avg=%10.1f     max=%10.1f     sum=%12.0f\n",
                   kv.first.c_str(), st.n, st.sum / st.n, st.max, st.sum);
  }
  std::fflush(f);
  s.stats.clear();
  s.lastPrint = now;
}

void add(const char* name, double v, bool isTime)
{
  State& s = state();
  const double now = now_ms();
  std::lock_guard<std::mutex> lock(s.mutex);
  Stat& st = s.stats[name];
  st.isTime = isTime;
  ++st.n;
  st.sum += v;
  st.max = std::max(st.max, v);
  maybePrint(s, now);
}

} // anonymous namespace

bool enabled()
{
  static const bool on = [] {
    const char* v = std::getenv("TRISPRITE_PROFILE");
    return v && *v && std::strcmp(v, "0") != 0;
  }();
  return on;
}

double now_ms()
{
  using namespace std::chrono;
  return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

void time(const char* name, double ms)
{
  if (enabled())
    add(name, ms, true);
}

void value(const char* name, double v)
{
  if (enabled())
    add(name, v, false);
}

void info(const std::string& line)
{
  if (!enabled())
    return;
  State& s = state();
  std::lock_guard<std::mutex> lock(s.mutex);
  FILE* f = output();
  std::fprintf(f, "[profile] %s\n", line.c_str());
  std::fflush(f);
}

} // namespace profiler
} // namespace base
