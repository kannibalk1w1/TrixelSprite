// TriSprite | Copyright (C) 2026  TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include <string>

// Optional timing log for performance reports.
//
// Set the environment variable TRISPRITE_PROFILE before starting:
//   TRISPRITE_PROFILE=1           print to stderr
//   TRISPRITE_PROFILE=<file path> append to that file
// Once per second it prints, for each measured step: number of samples,
// average, maximum and total. When the variable is not set, nothing is
// measured or printed.
namespace base {
namespace profiler {

  bool enabled();

  // Milliseconds on a steady clock.
  double now_ms();

  // A duration sample in milliseconds.
  void time(const char* name, double ms);

  // A value sample (pixel counts, rectangle counts, ...).
  void value(const char* name, double v);

  // A one-off context line (display setup, sprite size, ...).
  void info(const std::string& line);

  // Measures the time until the end of the scope.
  class Scope {
  public:
    explicit Scope(const char* name)
      : m_name(enabled() ? name: nullptr), m_t0(m_name ? now_ms(): 0.0) { }
    ~Scope() { if (m_name) time(m_name, now_ms() - m_t0); }
  private:
    const char* m_name;
    double m_t0;
  };

} // namespace profiler
} // namespace base

#define TS_PROFILE_CONCAT2(a, b) a##b
#define TS_PROFILE_CONCAT(a, b) TS_PROFILE_CONCAT2(a, b)
#define TS_PROFILE_SCOPE(name) \
  base::profiler::Scope TS_PROFILE_CONCAT(tsProfileScope, __LINE__)(name)
