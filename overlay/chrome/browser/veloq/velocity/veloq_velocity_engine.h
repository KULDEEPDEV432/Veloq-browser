// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_VELOCITY_VELOQ_VELOCITY_ENGINE_H_
#define CHROME_BROWSER_VELOQ_VELOCITY_VELOQ_VELOCITY_ENGINE_H_

class PrefRegistrySimple;
class PrefService;

namespace veloq {

namespace prefs {
inline constexpr char kVelocityHoverPreconnect[] =
    "veloq.velocity.hover_preconnect";
inline constexpr char kVelocityAggressiveDiscardMinutes[] =
    "veloq.velocity.aggressive_discard_minutes";
inline constexpr char kVelocityZeroTelemetry[] =
    "veloq.velocity.zero_telemetry";
inline constexpr char kVelocityActiveWorkspaceId[] =
    "veloq.velocity.active_workspace_id";
}  // namespace prefs

// Optimizes Chromium browser performance, disables telemetry & background bloat,
// and configures aggressive memory saving and high-velocity network defaults.
class VeloqVelocityEngine {
 public:
  // Registers Veloq velocity & workspace user preferences in the profile registry.
  static void RegisterProfilePrefs(PrefRegistrySimple* registry);

  // Applies high-speed runtime velocity defaults on the given PrefService:
  // - Zero telemetry/metrics reporting
  // - Disables persistent background mode after window close
  // - Aggressive memory saver tuning (15 min discard)
  // - DoH-friendly fast async DNS
  // - Hover-preconnect tuning
  static void ApplyVelocityDefaults(PrefService* prefs);
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_VELOCITY_VELOQ_VELOCITY_ENGINE_H_
