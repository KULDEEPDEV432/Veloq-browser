// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/velocity/veloq_velocity_engine.h"

#include <string>

#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"

namespace veloq {

namespace {

// Real Chromium stock preference keys
constexpr char kMetricsReportingEnabled[] =
    "user_experience_metrics.reporting_enabled";
constexpr char kBackgroundModeEnabled[] = "background_mode.enabled";
constexpr char kNetworkPredictionOptions[] = "net.network_prediction_options";
constexpr char kDnsOverHttpsMode[] = "dns_over_https.mode";
constexpr char kDnsOverHttpsFallback[] =
    "dns_over_https.automatic_mode_fallback_to_doh";
constexpr char kMemorySaverModeState[] =
    "performance_tuning.high_efficiency_mode.state";
constexpr char kMemorySaverTimeBeforeDiscardInMinutes[] =
    "performance_tuning.high_efficiency_mode.time_before_discard_in_minutes";
constexpr char kMemorySaverAggressiveness[] =
    "performance_tuning.high_efficiency_mode.aggressiveness";

void SafeSetBoolean(PrefService* prefs, const char* name, bool value) {
  if (prefs->FindPreference(name)) {
    prefs->SetBoolean(name, value);
  }
}

void SafeSetInteger(PrefService* prefs, const char* name, int value) {
  if (prefs->FindPreference(name)) {
    prefs->SetInteger(name, value);
  }
}

void SafeSetString(PrefService* prefs, const char* name, const std::string& value) {
  if (prefs->FindPreference(name)) {
    prefs->SetString(name, value);
  }
}

}  // namespace

void VeloqVelocityEngine::RegisterProfilePrefs(PrefRegistrySimple* registry) {
  registry->RegisterBooleanPref(prefs::kVelocityHoverPreconnect, true);
  registry->RegisterIntegerPref(prefs::kVelocityAggressiveDiscardMinutes, 15);
  registry->RegisterBooleanPref(prefs::kVelocityZeroTelemetry, true);
  registry->RegisterIntegerPref(prefs::kVelocityActiveWorkspaceId, 1);
}

void VeloqVelocityEngine::ApplyVelocityDefaults(PrefService* prefs) {
  if (!prefs) {
    return;
  }

  // 1. Debloat & Zero Telemetry: disable background reporting noise
  SafeSetBoolean(prefs, kMetricsReportingEnabled, false);
  SafeSetBoolean(prefs, prefs::kVelocityZeroTelemetry, true);

  // Default to Veloq Airy Light Glass theme unless user explicitly chose otherwise.
  if (prefs->FindPreference("browser.theme.color_scheme2") &&
      !prefs->HasPrefPath("browser.theme.color_scheme2")) {
    prefs->SetInteger("browser.theme.color_scheme2", 1 /* kLight */);
  }

  // 2. Window close cleanup: do not keep browser processes alive in the background
  SafeSetBoolean(prefs, kBackgroundModeEnabled, false);

  // 3. Network velocity: disable unused prediction noise and tune DoH resolution
  SafeSetInteger(prefs, kNetworkPredictionOptions, 2 /* disabled */);
  SafeSetString(prefs, kDnsOverHttpsMode, "automatic");
  SafeSetBoolean(prefs, kDnsOverHttpsFallback, true);
  SafeSetBoolean(prefs, prefs::kVelocityHoverPreconnect, true);

  // 4. Memory Saver: aggressive 15-minute inactive tab discarding (state 2 = on timer)
  SafeSetInteger(prefs, kMemorySaverModeState, 2 /* kEnabledOnTimer */);
  SafeSetInteger(prefs, kMemorySaverTimeBeforeDiscardInMinutes, 15);
  SafeSetInteger(prefs, kMemorySaverAggressiveness, 2 /* kAggressive */);
  SafeSetInteger(prefs, prefs::kVelocityAggressiveDiscardMinutes, 15);
}

}  // namespace veloq
