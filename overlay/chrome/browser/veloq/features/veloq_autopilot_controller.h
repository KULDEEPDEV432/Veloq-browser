// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_FEATURES_VELOQ_AUTOPILOT_CONTROLLER_H_
#define CHROME_BROWSER_VELOQ_FEATURES_VELOQ_AUTOPILOT_CONTROLLER_H_

#include <memory>
#include <string>
#include <vector>

#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "base/timer/timer.h"
#include "chrome/browser/veloq/features/veloq_features.mojom.h"
#include "url/gurl.h"

namespace content {
class WebContents;
}  // namespace content

namespace veloq {

class VeloqAutopilotController {
 public:
  class Observer : public base::CheckedObserver {
   public:
    virtual void OnAutopilotStateChanged(const mojom::AutopilotState& state) = 0;
  };

  VeloqAutopilotController();
  ~VeloqAutopilotController();

  VeloqAutopilotController(const VeloqAutopilotController&) = delete;
  VeloqAutopilotController& operator=(const VeloqAutopilotController&) = delete;

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

  // Changes operating mode ("auto", "gaming", "safepay", "focus").
  void SetMode(const std::string& mode);

  // Current state snapshot including real working-set RAM.
  const std::string& mode() const { return current_mode_; }
  using StateCallback = base::OnceCallback<void(mojom::AutopilotStatePtr)>;
  void GetState(StateCallback callback);

  // Focus Session Management (Pomodoro 25-minute timer)
  bool StartFocusSession(int32_t duration_minutes = 25);
  bool StopFocusSession();
  bool IsFocusSessionActive() const;
  int32_t GetFocusRemainingSec() const;

  // Focus Blocklist Configuration
  void SetFocusBlocklist(const std::vector<std::string>& domains);
  std::vector<std::string> GetFocusBlocklist() const;
  bool IsUrlBlockedInFocus(const GURL& url) const;

  // SafePay Banking & UPI Domain Detection
  static bool IsSafePayDomain(const GURL& url);

  // Tab Freezing and Resource Optimization for Gaming / Aggressive modes
  int32_t FreezeBackgroundTabs(
      const std::vector<content::WebContents*>& tabs);
  void UnfreezeTabs(const std::vector<content::WebContents*>& tabs);

  // Real browser process working-set RAM in megabytes
  static uint64_t ReadProcessWorkingSetRamMb();

 private:
  void OnFocusTimerTick();
  void NotifyObservers();

  std::string current_mode_ = "auto";
  int32_t frozen_tabs_count_ = 0;
  int32_t focus_remaining_sec_ = 0;

  base::RepeatingTimer focus_timer_;
  std::vector<std::string> focus_blocklist_;

  base::ObserverList<Observer> observers_;
  base::WeakPtrFactory<VeloqAutopilotController> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_FEATURES_VELOQ_AUTOPILOT_CONTROLLER_H_
