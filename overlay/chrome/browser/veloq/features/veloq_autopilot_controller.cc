// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/features/veloq_autopilot_controller.h"

#include <algorithm>

#include "base/functional/bind.h"
#include "base/process/process_metrics.h"
#include "base/strings/string_util.h"
#include "base/task/thread_pool.h"
#include "content/public/browser/visibility.h"
#include "content/public/browser/web_contents.h"

namespace veloq {

namespace {

// Curated list of Indian and global banking / payment gateways
const char* const kSafePayKeywords[] = {
    "upi",        "razorpay",   "paytm",        "phonepe",     "hdfcbank",
    "icicibank",  "sbi.co.in",  "onlinesbi",    "axisbank",    "kotak",
    "pnbindia",   "bankofbaroda","stripe.com",   "paypal.com",  "billdesk",
    "cashfree",   "cred.club",  "canarabank",   "unionbankofindia"
};

}  // namespace

VeloqAutopilotController::VeloqAutopilotController() {
  // Default focus distraction blocklist
  focus_blocklist_ = {
      "twitter.com", "x.com",       "facebook.com", "instagram.com",
      "reddit.com",  "tiktok.com",  "youtube.com",  "twitch.tv"
  };
}

VeloqAutopilotController::~VeloqAutopilotController() {
  focus_timer_.Stop();
}

void VeloqAutopilotController::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}

void VeloqAutopilotController::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

void VeloqAutopilotController::SetMode(const std::string& mode) {
  std::string lower = base::ToLowerASCII(mode);
  if (lower == "gaming" || lower == "safepay" || lower == "focus" ||
      lower == "auto") {
    current_mode_ = lower;
  } else {
    current_mode_ = "auto";
  }

  if (current_mode_ == "focus" && !IsFocusSessionActive()) {
    StartFocusSession(25);
  } else if (current_mode_ != "focus" && IsFocusSessionActive()) {
    StopFocusSession();
  } else {
    NotifyObservers();
  }
}

void VeloqAutopilotController::GetState(StateCallback callback) {
  auto state = mojom::AutopilotState::New();
  state->mode = current_mode_;
  state->frozen_tabs = frozen_tabs_count_;
  state->focus_remaining_sec = focus_remaining_sec_;
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&ReadProcessWorkingSetRamMb),
      base::BindOnce(
          [](mojom::AutopilotStatePtr state, StateCallback cb,
             uint64_t ram_mb) {
            state->ram_mb = ram_mb;
            std::move(cb).Run(std::move(state));
          },
          std::move(state), std::move(callback)));
}

bool VeloqAutopilotController::StartFocusSession(int32_t duration_minutes) {
  if (duration_minutes <= 0) {
    duration_minutes = 25;
  }
  focus_remaining_sec_ = duration_minutes * 60;

  focus_timer_.Start(
      FROM_HERE, base::Seconds(1),
      base::BindRepeating(&VeloqAutopilotController::OnFocusTimerTick,
                          weak_factory_.GetWeakPtr()));

  current_mode_ = "focus";
  NotifyObservers();
  return true;
}

bool VeloqAutopilotController::StopFocusSession() {
  focus_timer_.Stop();
  focus_remaining_sec_ = 0;
  if (current_mode_ == "focus") {
    current_mode_ = "auto";
  }
  NotifyObservers();
  return true;
}

bool VeloqAutopilotController::IsFocusSessionActive() const {
  return focus_timer_.IsRunning() && focus_remaining_sec_ > 0;
}

int32_t VeloqAutopilotController::GetFocusRemainingSec() const {
  return focus_remaining_sec_;
}

void VeloqAutopilotController::OnFocusTimerTick() {
  if (focus_remaining_sec_ > 0) {
    focus_remaining_sec_--;
  }

  if (focus_remaining_sec_ <= 0) {
    StopFocusSession();
  } else {
    NotifyObservers();
  }
}

void VeloqAutopilotController::SetFocusBlocklist(
    const std::vector<std::string>& domains) {
  focus_blocklist_ = domains;
}

std::vector<std::string> VeloqAutopilotController::GetFocusBlocklist() const {
  return focus_blocklist_;
}

bool VeloqAutopilotController::IsUrlBlockedInFocus(const GURL& url) const {
  if (!IsFocusSessionActive() || !url.is_valid()) {
    return false;
  }

  std::string host = base::ToLowerASCII(url.host());
  for (const auto& blocked : focus_blocklist_) {
    std::string lower_blocked = base::ToLowerASCII(blocked);
    if (host == lower_blocked ||
        base::EndsWith(host, "." + lower_blocked,
                       base::CompareCase::INSENSITIVE_ASCII)) {
      return true;
    }
  }
  return false;
}

// static
bool VeloqAutopilotController::IsSafePayDomain(const GURL& url) {
  if (!url.is_valid()) {
    return false;
  }

  std::string host = base::ToLowerASCII(url.host());
  for (const char* keyword : kSafePayKeywords) {
    if (host.find(keyword) != std::string::npos) {
      return true;
    }
  }
  return false;
}

int32_t VeloqAutopilotController::FreezeBackgroundTabs(
    const std::vector<content::WebContents*>& tabs) {
  int32_t newly_frozen = 0;
  for (content::WebContents* tab : tabs) {
    if (!tab) {
      continue;
    }
    // Only freeze tabs that are hidden and not audible
    if (tab->GetVisibility() == content::Visibility::HIDDEN &&
        !tab->IsCurrentlyAudible()) {
      tab->SetPageFrozen(true);
      newly_frozen++;
    }
  }

  frozen_tabs_count_ = newly_frozen;
  NotifyObservers();
  return newly_frozen;
}

void VeloqAutopilotController::UnfreezeTabs(
    const std::vector<content::WebContents*>& tabs) {
  for (content::WebContents* tab : tabs) {
    if (tab) {
      tab->SetPageFrozen(false);
    }
  }
  frozen_tabs_count_ = 0;
  NotifyObservers();
}

// static
uint64_t VeloqAutopilotController::ReadProcessWorkingSetRamMb() {
  auto metrics = base::ProcessMetrics::CreateCurrentProcessMetrics();
  auto memory_info = metrics->GetMemoryInfo();
  if (!memory_info.has_value()) {
    return 0;
  }
  return static_cast<uint64_t>(memory_info->resident_set_bytes / (1024 * 1024));
}

void VeloqAutopilotController::NotifyObservers() {
  GetState(base::BindOnce(
      [](base::WeakPtr<VeloqAutopilotController> self,
         mojom::AutopilotStatePtr state) {
        if (self && state->mode == self->mode() &&
            state->focus_remaining_sec == self->focus_remaining_sec_) {
          for (auto& observer : self->observers_) {
            observer.OnAutopilotStateChanged(*state);
          }
        }
      },
      weak_factory_.GetWeakPtr()));
}

}  // namespace veloq
