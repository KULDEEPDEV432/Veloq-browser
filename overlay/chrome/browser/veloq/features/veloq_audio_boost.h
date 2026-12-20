// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_FEATURES_VELOQ_AUDIO_BOOST_H_
#define CHROME_BROWSER_VELOQ_FEATURES_VELOQ_AUDIO_BOOST_H_

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "chrome/browser/veloq/features/veloq_features.mojom.h"

namespace content {
class WebContents;
}  // namespace content

namespace veloq {

class VeloqAudioBoost {
 public:
  class Observer : public base::CheckedObserver {
   public:
    virtual void OnTabAudioListChanged() = 0;
  };

  VeloqAudioBoost();
  ~VeloqAudioBoost();

  VeloqAudioBoost(const VeloqAudioBoost&) = delete;
  VeloqAudioBoost& operator=(const VeloqAudioBoost&) = delete;

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

  // Tab registration & tracking
  void SyncTabs(const std::map<int32_t,content::WebContents*>& contents);

  // Retrieves all active/audible tabs with their current audio settings
  std::vector<mojom::TabAudioInfoPtr> GetTabAudioList();

  // Applies audio amplification (0% to 300%) via AudioContext GainNode injection
  bool SetTabAudioGain(int32_t tab_id, int32_t gain_percent);

  // Syncs native WebContents audio muting
  bool SetTabAudioMute(int32_t tab_id, bool mute);

 private:
  struct TabAudioEntry {
    int32_t tab_id = 0;
    base::WeakPtr<content::WebContents> web_contents;
    std::string title;
    std::string domain;
    int32_t gain_percent = 100;
    bool muted = false;

    mojom::TabAudioInfoPtr ToMojo() const;
  };

  void ApplyGainNodeScript(content::WebContents* web_contents,
                           int32_t gain_percent);
  void NotifyObservers();

  std::map<int32_t, TabAudioEntry> tabs_;
  base::ObserverList<Observer> observers_;

  base::WeakPtrFactory<VeloqAudioBoost> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_FEATURES_VELOQ_AUDIO_BOOST_H_
