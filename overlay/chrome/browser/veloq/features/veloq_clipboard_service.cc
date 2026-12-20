// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/features/veloq_clipboard_service.h"

#include <algorithm>
#include <regex>
#include <utility>

#include "base/files/file_util.h"
#include "base/files/important_file_writer.h"
#include "base/functional/bind.h"
#include "base/i18n/time_formatting.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/no_destructor.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/thread_pool.h"
#include "base/time/time.h"
#include "base/values.h"
#include "net/base/url_util.h"
#include "ui/base/clipboard/clipboard.h"
#include "ui/base/clipboard/clipboard_buffer.h"
#include "ui/base/clipboard/clipboard_monitor.h"
#include "ui/base/clipboard/scoped_clipboard_writer.h"

namespace veloq {

namespace {

constexpr size_t kMaxClipHistory = 100;
constexpr int32_t kDefaultOtpExpirySec = 300;  // 5 minutes

const base::NoDestructor<std::regex> kOtpPattern(
    R"((?:^|\b)(?:otp|code|pin|verification(?:\s+code)?|one-time(?:\s+password)?)\b[^\d]{1,8}([0-9]{4,8})\b)",
    std::regex_constants::icase);

bool IsOtpPattern(const std::string& text, std::string* extracted_code = nullptr) {
  std::string trimmed;
  base::TrimWhitespaceASCII(text, base::TRIM_ALL, &trimmed);
  if (trimmed.length() >= 4 && trimmed.length() <= 8 &&
      std::all_of(trimmed.begin(), trimmed.end(), ::isdigit)) {
    if (extracted_code) {
      *extracted_code = trimmed;
    }
    return true;
  }

  std::smatch match;
  if (std::regex_search(trimmed, match, *kOtpPattern)) {
    if (extracted_code) {
      *extracted_code = match[1].str();
    }
    return true;
  }
  return false;
}

bool IsCodeSyntax(const std::string& text) {
  if (text.find("function ") != std::string::npos ||
      text.find("const ") != std::string::npos ||
      text.find("let ") != std::string::npos ||
      text.find("var ") != std::string::npos ||
      text.find("=>") != std::string::npos ||
      text.find("class ") != std::string::npos ||
      text.find("def ") != std::string::npos ||
      text.find("#include ") != std::string::npos ||
      text.find("import ") != std::string::npos ||
      text.find("public:") != std::string::npos ||
      text.find("private:") != std::string::npos ||
      text.find("std::") != std::string::npos ||
      text.find("console.log") != std::string::npos ||
      text.find("return ") != std::string::npos ||
      text.find("SELECT ") != std::string::npos) {
    return true;
  }
  if (text.find('{') != std::string::npos &&
      text.find('}') != std::string::npos &&
      text.find('\n') != std::string::npos) {
    return true;
  }
  return false;
}

std::string ReadFileToStringThread(const base::FilePath& path) {
  std::string content;
  base::ReadFileToString(path, &content);
  return content;
}

void WriteFileAtomicallyThread(const base::FilePath& path,
                               const std::string& data) {
  base::ImportantFileWriter::WriteFileAtomically(path, data);
}

}  // namespace

mojom::ClipItemPtr VeloqClipboardService::InternalClip::ToMojo() const {
  auto item = mojom::ClipItem::New();
  item->id = id;
  item->text = text;
  item->category = category;
  item->timestamp_ms = timestamp_ms;
  item->expires_in_sec = expires_in_sec;
  item->pinned = pinned;
  item->in_queue = in_queue;
  return item;
}

VeloqClipboardService::VeloqClipboardService() = default;

VeloqClipboardService::~VeloqClipboardService() {
  ui::ClipboardMonitor::GetInstance()->RemoveObserver(this);
}

void VeloqClipboardService::Init(const base::FilePath& profile_path) {
  profile_path_ = profile_path;
  vault_file_path_ =
      profile_path_.Append(FILE_PATH_LITERAL("VeloqClipVault.json"));

  ui::ClipboardMonitor::GetInstance()->AddObserver(this);

  // Set up periodic timer to purge expired OTPs
  otp_expiry_timer_.Start(
      FROM_HERE, base::Seconds(10),
      base::BindRepeating(&VeloqClipboardService::CheckExpiredClips,
                          weak_factory_.GetWeakPtr()));

  LoadFromDisk();
}

void VeloqClipboardService::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}

void VeloqClipboardService::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

void VeloqClipboardService::OnClipboardDataChanged() {
  if (is_internal_write_) {
    is_internal_write_ = false;
    return;
  }

  auto* clipboard = ui::Clipboard::GetForCurrentThread();
  if (!clipboard) {
    return;
  }

  clipboard->ReadText(
      ui::ClipboardBuffer::kCopyPaste,
      std::nullopt,
      base::BindOnce(&VeloqClipboardService::OnReadTextComplete,
                     weak_factory_.GetWeakPtr()));
}

void VeloqClipboardService::OnReadTextComplete(std::u16string raw_text16) {
  std::string text = base::UTF16ToUTF8(raw_text16);

  if (text.empty()) {
    return;
  }

  ProcessIncomingText(text);
}

void VeloqClipboardService::ProcessIncomingText(const std::string& text) {
  // Deduplicate consecutive identical copies
  if (!clips_.empty() && clips_.front().text == text) {
    return;
  }

  int32_t expires_in_sec = -1;
  std::string category = ClassifyText(text, &expires_in_sec);

  InternalClip clip;
  int64_t now_ms = base::Time::Now().InMillisecondsSinceUnixEpoch();
  clip.id = base::NumberToString(now_ms) + "_" +
            base::NumberToString(next_id_counter_++);
  clip.text = text;
  clip.category = category;
  clip.timestamp_ms = now_ms;
  clip.expires_in_sec = expires_in_sec;
  clip.pinned = false;
  clip.in_queue = false;

  clips_.push_front(std::move(clip));

  // Cap size at kMaxClipHistory, preserving pinned clips when possible
  if (clips_.size() > kMaxClipHistory) {
    auto oldest_unpinned = clips_.end();
    for (auto it = clips_.rbegin(); it != clips_.rend(); ++it) {
      if (!it->pinned) {
        oldest_unpinned = (it + 1).base();
        break;
      }
    }
    if (oldest_unpinned != clips_.end()) {
      clips_.erase(oldest_unpinned);
    } else {
      clips_.pop_back();
    }
  }

  ScheduleSave();
  NotifyObservers();
}

std::string VeloqClipboardService::ClassifyText(
    const std::string& text,
    int32_t* out_expires_in_sec) {
  *out_expires_in_sec = -1;

  if (IsOtpPattern(text)) {
    *out_expires_in_sec = kDefaultOtpExpirySec;
    return "otp";
  }

  GURL url(text);
  if (url.is_valid() && (url.SchemeIsHTTPOrHTTPS() || url.SchemeIs("ftp") ||
                         url.SchemeIs("veloq"))) {
    return "link";
  }

  if (IsCodeSyntax(text)) {
    return "code";
  }

  return "text";
}

void VeloqClipboardService::CheckExpiredClips() {
  int64_t now_ms = base::Time::Now().InMillisecondsSinceUnixEpoch();
  bool changed = false;

  auto it = clips_.begin();
  while (it != clips_.end()) {
    if (it->expires_in_sec > 0 && !it->pinned) {
      int64_t elapsed_sec = (now_ms - it->timestamp_ms) / 1000;
      if (elapsed_sec >= it->expires_in_sec) {
        it = clips_.erase(it);
        changed = true;
        continue;
      }
    }
    ++it;
  }

  if (changed) {
    ScheduleSave();
    NotifyObservers();
  }
}

std::vector<mojom::ClipItemPtr> VeloqClipboardService::GetClips() {
  std::vector<mojom::ClipItemPtr> result;
  result.reserve(clips_.size());
  for (const auto& clip : clips_) {
    result.push_back(clip.ToMojo());
  }
  return result;
}

bool VeloqClipboardService::DeleteClip(const std::string& id) {
  auto it = std::find_if(clips_.begin(), clips_.end(),
                         [&id](const InternalClip& c) { return c.id == id; });
  if (it != clips_.end()) {
    clips_.erase(it);
    ScheduleSave();
    NotifyObservers();
    return true;
  }
  return false;
}

bool VeloqClipboardService::ClearClips() {
  // Retain only pinned items
  clips_.erase(
      std::remove_if(clips_.begin(), clips_.end(),
                     [](const InternalClip& c) { return !c.pinned; }),
      clips_.end());
  ScheduleSave();
  NotifyObservers();
  return true;
}

bool VeloqClipboardService::TogglePinClip(const std::string& id) {
  for (auto& clip : clips_) {
    if (clip.id == id) {
      clip.pinned = !clip.pinned;
      ScheduleSave();
      NotifyObservers();
      return true;
    }
  }
  return false;
}

bool VeloqClipboardService::ToggleQueueClip(const std::string& id) {
  for (auto& clip : clips_) {
    if (clip.id == id) {
      clip.in_queue = !clip.in_queue;
      NotifyObservers();
      return true;
    }
  }
  return false;
}

std::string VeloqClipboardService::PasteMergedQueue() {
  // Collect all queued clips ordered in FIFO sequence (oldest copied first)
  std::vector<InternalClip> queued;
  for (const auto& clip : clips_) {
    if (clip.in_queue) {
      queued.push_back(clip);
    }
  }

  if (queued.empty()) {
    return std::string();
  }

  std::sort(queued.begin(), queued.end(),
            [](const InternalClip& a, const InternalClip& b) {
              return a.timestamp_ms < b.timestamp_ms;
            });

  std::string merged_text;
  for (size_t i = 0; i < queued.size(); ++i) {
    if (i > 0) {
      merged_text += "\n";
    }
    merged_text += queued[i].text;
  }

  // Write merged text directly to OS clipboard
  WriteTextToClipboard(merged_text);

  // Clear in_queue status
  for (auto& clip : clips_) {
    clip.in_queue = false;
  }
  NotifyObservers();

  return merged_text;
}

bool VeloqClipboardService::ClearQueue() {
  bool changed = false;
  for (auto& clip : clips_) {
    if (clip.in_queue) {
      clip.in_queue = false;
      changed = true;
    }
  }
  if (changed) {
    NotifyObservers();
  }
  return true;
}

// static
GURL VeloqClipboardService::SanitizeUrl(const GURL& raw_url) {
  if (!raw_url.is_valid() || !raw_url.has_query()) {
    return raw_url;
  }

  std::string new_query;
  for (net::QueryIterator it(raw_url); !it.IsAtEnd(); it.Advance()) {
    std::string key(it.GetKey());
    std::string lower_key = base::ToLowerASCII(key);

    // Filter out common tracking / telemetry query parameters
    if (base::StartsWith(lower_key, "utm_") || lower_key == "fbclid" ||
        lower_key == "gclid" || lower_key == "gclsrc" || lower_key == "si" ||
        lower_key == "igshid" || lower_key == "mc_eid" ||
        lower_key == "msclkid" || lower_key == "yclid" ||
        lower_key == "_hsenc" || lower_key == "_hsmi" ||
        lower_key == "mc_cid") {
      continue;
    }

    if (!new_query.empty()) {
      new_query += "&";
    }
    new_query += key;
    std::string value(it.GetValue());
    if (!value.empty() || it.GetUnescapedValue() != key) {
      new_query += "=" + value;
    }
  }

  GURL::Replacements replacements;
  if (new_query.empty()) {
    replacements.ClearQuery();
  } else {
    replacements.SetQueryStr(new_query);
  }
  return raw_url.ReplaceComponents(replacements);
}

std::string VeloqClipboardService::SanitizeAndCopyUrl(
    const std::string& raw_url_str) {
  GURL raw_url(raw_url_str);
  GURL clean_url = SanitizeUrl(raw_url);
  std::string result = clean_url.is_valid() ? clean_url.spec() : raw_url_str;
  WriteTextToClipboard(result);
  return result;
}

std::string VeloqClipboardService::GetScratchpad() const {
  return scratchpad_;
}

bool VeloqClipboardService::SetScratchpad(const std::string& content) {
  scratchpad_ = content;
  ScheduleSave();
  return true;
}

std::map<std::string, std::string> VeloqClipboardService::GetSnippets() const {
  return snippets_;
}

bool VeloqClipboardService::SaveSnippet(const std::string& trigger,
                                       const std::string& replacement) {
  if (trigger.empty()) {
    return false;
  }
  snippets_[trigger] = replacement;
  ScheduleSave();
  return true;
}

bool VeloqClipboardService::DeleteSnippet(const std::string& trigger) {
  auto it = snippets_.find(trigger);
  if (it != snippets_.end()) {
    snippets_.erase(it);
    ScheduleSave();
    return true;
  }
  return false;
}

void VeloqClipboardService::WriteTextToClipboard(const std::string& text) {
  is_internal_write_ = true;
  ui::ScopedClipboardWriter writer(ui::ClipboardBuffer::kCopyPaste);
  writer.WriteText(base::UTF8ToUTF16(text));
}

void VeloqClipboardService::ScheduleSave() {
  SaveToDisk();
}

void VeloqClipboardService::SaveToDisk() {
  if (vault_file_path_.empty()) {
    return;
  }

  base::DictValue root;
  root.Set("version", 1);
  root.Set("scratchpad", scratchpad_);

  base::DictValue snippets_dict;
  for (const auto& [k, v] : snippets_) {
    snippets_dict.Set(k, v);
  }
  root.Set("snippets", std::move(snippets_dict));

  base::ListValue clips_list;
  for (const auto& c : clips_) {
    base::DictValue clip_dict;
    clip_dict.Set("id", c.id);
    clip_dict.Set("text", c.text);
    clip_dict.Set("category", c.category);
    clip_dict.Set("timestamp_ms", static_cast<double>(c.timestamp_ms));
    clip_dict.Set("expires_in_sec", c.expires_in_sec);
    clip_dict.Set("pinned", c.pinned);
    clips_list.Append(std::move(clip_dict));
  }
  root.Set("clips", std::move(clips_list));

  std::string json_output;
  if (base::JSONWriter::Write(root, &json_output)) {
    base::ThreadPool::PostTask(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
        base::BindOnce(&WriteFileAtomicallyThread, vault_file_path_,
                       std::move(json_output)));
  }
}

void VeloqClipboardService::LoadFromDisk() {
  if (vault_file_path_.empty()) {
    return;
  }

  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&ReadFileToStringThread, vault_file_path_),
      base::BindOnce(&VeloqClipboardService::OnLoadedFromDisk,
                     weak_factory_.GetWeakPtr()));
}

void VeloqClipboardService::OnLoadedFromDisk(const std::string& json_data) {
  if (json_data.empty()) {
    return;
  }

  auto parsed = base::JSONReader::Read(json_data, base::JSON_PARSE_CHROMIUM_EXTENSIONS);
  if (!parsed || !parsed->is_dict()) {
    return;
  }

  const base::DictValue& root = parsed->GetDict();

  const std::string* scratchpad = root.FindString("scratchpad");
  if (scratchpad) {
    scratchpad_ = *scratchpad;
  }

  const base::DictValue* snippets_dict = root.FindDict("snippets");
  if (snippets_dict) {
    snippets_.clear();
    for (auto entry : *snippets_dict) {
      if (entry.second.is_string()) {
        snippets_[entry.first] = entry.second.GetString();
      }
    }
  }

  const base::ListValue* clips_list = root.FindList("clips");
  if (clips_list) {
    clips_.clear();
    for (const auto& item : *clips_list) {
      if (!item.is_dict()) {
        continue;
      }
      const base::DictValue& d = item.GetDict();
      InternalClip clip;
      const std::string* id = d.FindString("id");
      const std::string* text = d.FindString("text");
      const std::string* category = d.FindString("category");
      std::optional<double> ts = d.FindDouble("timestamp_ms");
      std::optional<int> exp = d.FindInt("expires_in_sec");
      std::optional<bool> pinned = d.FindBool("pinned");

      if (id && text && category) {
        clip.id = *id;
        clip.text = *text;
        clip.category = *category;
        clip.timestamp_ms = ts.value_or(0);
        clip.expires_in_sec = exp.value_or(-1);
        clip.pinned = pinned.value_or(false);
        clip.in_queue = false;
        clips_.push_back(std::move(clip));
      }
    }
  }

  NotifyObservers();
}

void VeloqClipboardService::NotifyObservers() {
  for (auto& observer : observers_) {
    observer.OnClipboardVaultUpdated();
  }
}

}  // namespace veloq
