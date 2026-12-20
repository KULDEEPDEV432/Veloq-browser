// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/features/veloq_audio_boost.h"

#include <algorithm>
#include <iomanip>
#include <sstream>

#include "base/strings/stringprintf.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/common/chrome_isolated_world_ids.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"

namespace veloq {

mojom::TabAudioInfoPtr VeloqAudioBoost::TabAudioEntry::ToMojo() const {
  auto info = mojom::TabAudioInfo::New();
  info->tab_id = tab_id;
  info->title = title;
  info->domain = domain;
  info->gain_percent = gain_percent;
  info->muted = muted;
  return info;
}

VeloqAudioBoost::VeloqAudioBoost() = default;

VeloqAudioBoost::~VeloqAudioBoost() = default;

void VeloqAudioBoost::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}

void VeloqAudioBoost::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

void VeloqAudioBoost::SyncTabs(
    const std::map<int32_t, content::WebContents*>& contents) {
  std::erase_if(tabs_, [&](const auto& entry) {
    return !contents.contains(entry.first);
  });
  for (auto [id, tab] : contents) {
    auto& entry = tabs_[id];
    if (entry.web_contents.get() != tab) {
      entry.tab_id = id;
      entry.web_contents = tab->GetWeakPtr();
      entry.gain_percent = 100;
    }
  }
}

std::vector<mojom::TabAudioInfoPtr> VeloqAudioBoost::GetTabAudioList() {
  std::vector<mojom::TabAudioInfoPtr> result;
  result.reserve(tabs_.size());

  for (auto& [id, entry] : tabs_) {
    // Refresh live title and URL if WebContents is alive
    if (entry.web_contents) {
      entry.title = base::UTF16ToUTF8(entry.web_contents->GetTitle());
      entry.domain = entry.web_contents->GetLastCommittedURL().host();
      entry.muted = entry.web_contents->IsAudioMuted();
    }
    result.push_back(entry.ToMojo());
  }

  return result;
}

bool VeloqAudioBoost::SetTabAudioGain(int32_t tab_id, int32_t gain_percent) {
  auto it = tabs_.find(tab_id);
  if (it == tabs_.end() || !it->second.web_contents) {
    return false;
  }

  // Clamp gain strictly between 0% (silence) and 300% (3x volume boost)
  int32_t clamped_gain = std::clamp(gain_percent, 0, 300);
  it->second.gain_percent = clamped_gain;

  ApplyGainNodeScript(it->second.web_contents.get(), clamped_gain);
  NotifyObservers();
  return true;
}

bool VeloqAudioBoost::SetTabAudioMute(int32_t tab_id, bool mute) {
  auto it = tabs_.find(tab_id);
  if (it == tabs_.end() || !it->second.web_contents) {
    return false;
  }

  it->second.muted = mute;
  it->second.web_contents->SetAudioMuted(mute);
  NotifyObservers();
  return true;
}

void VeloqAudioBoost::ApplyGainNodeScript(content::WebContents* web_contents,
                                          int32_t gain_percent) {
  if (!web_contents) {
    return;
  }

  double gain_multiplier = static_cast<double>(gain_percent) / 100.0;

  std::ostringstream ss;
  ss << std::fixed << std::setprecision(2) << gain_multiplier;
  std::string gain_str = ss.str();

  std::string script = base::StringPrintf(R"(
(function(gainVal) {
  try {
    if (!window.__veloqAudioBooster) {
      window.__veloqAudioBooster = {
        gainNode: null,
        audioCtx: null,
        elements: new WeakSet(),
        currentGain: 1.0,
        init: function() {
          if (this.audioCtx && this.gainNode) return true;
          var AudioContextClass = window.AudioContext || window.webkitAudioContext;
          if (!AudioContextClass) return false;
          try {
            this.audioCtx = new AudioContextClass();
            this.gainNode = this.audioCtx.createGain();
            this.gainNode.connect(this.audioCtx.destination);
            return true;
          } catch (e) {
            return false;
          }
        },
        applyToElement: function(el, g) {
          if (!el) return;
          var isHooked = this.elements.has(el);
          if (g > 1.0 && !isHooked) {
            if (this.init()) {
              try {
                var source = this.audioCtx.createMediaElementSource(el);
                source.connect(this.gainNode);
                this.elements.add(el);
                isHooked = true;
              } catch (e) {}
            }
          }
          if (isHooked && this.audioCtx && this.gainNode) {
            if (this.audioCtx.state === 'suspended') {
              try { this.audioCtx.resume(); } catch (e) {}
            }
            try { el.volume = 1.0; } catch (e) {}
            try {
              this.gainNode.gain.setTargetAtTime(g, this.audioCtx.currentTime, 0.015);
            } catch (e) {
              this.gainNode.gain.value = g;
            }
          } else {
            var clampedVol = Math.max(0.0, Math.min(1.0, g));
            try { el.volume = clampedVol; } catch (e) {}
          }
        },
        setGain: function(g) {
          this.currentGain = g;
          if (this.audioCtx && this.gainNode) {
            if (this.audioCtx.state === 'suspended') {
              try { this.audioCtx.resume(); } catch (e) {}
            }
            try {
              this.gainNode.gain.setTargetAtTime(g, this.audioCtx.currentTime, 0.015);
            } catch (e) {
              this.gainNode.gain.value = g;
            }
          }
          var media = document.querySelectorAll('video, audio');
          for (var i = 0; i < media.length; i++) {
            this.applyToElement(media[i], g);
          }
        }
      };
      document.addEventListener('play', function(ev) {
        var b = window.__veloqAudioBooster;
        if (b && Math.abs(b.currentGain - 1.0) > 0.005 &&
            ev.target && (ev.target.tagName === 'VIDEO' || ev.target.tagName === 'AUDIO')) {
          b.applyToElement(ev.target, b.currentGain);
        }
      }, true);
    }
    window.__veloqAudioBooster.setGain(gainVal);
  } catch (err) {}
})(%s);
)",
                                          gain_str.c_str());

  std::u16string script16 = base::UTF8ToUTF16(script);
  web_contents->ForEachRenderFrameHost([&](content::RenderFrameHost* rfh) {
    if (rfh && rfh->IsRenderFrameLive()) {
      rfh->ExecuteJavaScriptInIsolatedWorld(
          script16, base::NullCallback(), ISOLATED_WORLD_ID_CHROME_INTERNAL);
    }
  });
}

void VeloqAudioBoost::NotifyObservers() {
  for (auto& observer : observers_) {
    observer.OnTabAudioListChanged();
  }
}

}  // namespace veloq
