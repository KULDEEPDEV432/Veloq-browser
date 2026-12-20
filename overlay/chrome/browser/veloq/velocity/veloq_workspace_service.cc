// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/velocity/veloq_workspace_service.h"

#include <algorithm>
#include <optional>
#include <utility>

#include "base/files/file_util.h"
#include "base/files/important_file_writer.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/logging.h"
#include "base/task/thread_pool.h"
#include "base/values.h"

namespace veloq {

namespace {

void WriteWorkspacesToFileOnThreadPool(const base::FilePath& path,
                                       std::string json_data) {
  if (!base::ImportantFileWriter::WriteFileAtomically(path, json_data)) {
    LOG(ERROR) << "[VeloqWorkspace] Failed to write workspaces to "
               << path.value();
  }
}

}  // namespace

VeloqWorkspaceService::VeloqWorkspaceService(
    const base::FilePath& profile_path)
    : profile_path_(profile_path),
      file_path_(profile_path.Append(FILE_PATH_LITERAL("VeloqWorkspaces.json"))) {
  LoadWorkspacesSync();
}

VeloqWorkspaceService::~VeloqWorkspaceService() = default;

void VeloqWorkspaceService::InitDefaultWorkspaces() {
  workspaces_.clear();
  active_workspace_id_ = 1;

  WorkspaceInfo work;
  work.id = 1;
  work.name = "Work";
  work.accent_hex = "#4F8CFF";  // Sapphire
  workspaces_.push_back(std::move(work));

  WorkspaceInfo study;
  study.id = 2;
  study.name = "Study";
  study.accent_hex = "#10B981";  // Emerald
  workspaces_.push_back(std::move(study));

  WorkspaceInfo dev;
  dev.id = 3;
  dev.name = "Dev";
  dev.accent_hex = "#8B5CF6";  // Violet
  workspaces_.push_back(std::move(dev));

  WorkspaceInfo chill;
  chill.id = 4;
  chill.name = "Chill";
  chill.accent_hex = "#F59E0B";  // Amber
  workspaces_.push_back(std::move(chill));
}

void VeloqWorkspaceService::LoadWorkspacesSync() {
  std::string json_str;
  if (!base::ReadFileToString(file_path_, &json_str)) {
    InitDefaultWorkspaces();
    SaveWorkspacesAsync();
    return;
  }

  std::optional<base::Value> parsed =
      base::JSONReader::Read(json_str, base::JSON_PARSE_CHROMIUM_EXTENSIONS);
  if (!parsed.has_value() || !parsed->is_dict()) {
    InitDefaultWorkspaces();
    SaveWorkspacesAsync();
    return;
  }

  const base::DictValue& root = parsed->GetDict();
  active_workspace_id_ = root.FindInt("active_workspace_id").value_or(1);

  const base::ListValue* list = root.FindList("workspaces");
  if (!list || list->empty()) {
    InitDefaultWorkspaces();
    SaveWorkspacesAsync();
    return;
  }

  workspaces_.clear();
  for (const auto& item : *list) {
    if (!item.is_dict()) {
      continue;
    }
    const base::DictValue& dict = item.GetDict();
    WorkspaceInfo info;
    info.id = dict.FindInt("id").value_or(0);
    if (const std::string* name = dict.FindString("name")) {
      info.name = *name;
    }
    if (const std::string* accent = dict.FindString("accent_hex")) {
      info.accent_hex = *accent;
    }

    if (const base::ListValue* tabs = dict.FindList("tabs")) {
      for (const auto& t : *tabs) {
        if (t.is_int()) {
          info.tab_session_ids.push_back(t.GetInt());
        }
      }
    }

    if (const base::ListValue* urls = dict.FindList("saved_urls")) {
      for (const auto& u : *urls) {
        if (u.is_string()) {
          GURL url(u.GetString());
          if (url.is_valid()) {
            info.saved_urls.push_back(std::move(url));
          }
        }
      }
    }

    if (info.id > 0) {
      workspaces_.push_back(std::move(info));
    }
  }

  if (workspaces_.empty()) {
    InitDefaultWorkspaces();
    SaveWorkspacesAsync();
  }
}

void VeloqWorkspaceService::SaveWorkspacesAsync() {
  base::DictValue root;
  root.Set("active_workspace_id", active_workspace_id_);

  base::ListValue list;
  for (const auto& ws : workspaces_) {
    base::DictValue dict;
    dict.Set("id", ws.id);
    dict.Set("name", ws.name);
    dict.Set("accent_hex", ws.accent_hex);

    base::ListValue tabs;
    for (int tid : ws.tab_session_ids) {
      tabs.Append(tid);
    }
    dict.Set("tabs", std::move(tabs));

    base::ListValue urls;
    for (const auto& u : ws.saved_urls) {
      urls.Append(u.spec());
    }
    dict.Set("saved_urls", std::move(urls));

    list.Append(std::move(dict));
  }

  root.Set("workspaces", std::move(list));

  std::optional<std::string> json_str = base::WriteJson(root);
  if (!json_str.has_value()) {
    return;
  }

  base::ThreadPool::PostTask(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
      base::BindOnce(&WriteWorkspacesToFileOnThreadPool, file_path_,
                     std::move(*json_str)));
}

int VeloqWorkspaceService::GetActiveWorkspaceId() const {
  return active_workspace_id_;
}

bool VeloqWorkspaceService::SwitchWorkspace(int id) {
  if (id == active_workspace_id_) {
    return true;
  }
  const WorkspaceInfo* ws = GetWorkspace(id);
  if (!ws) {
    return false;
  }
  active_workspace_id_ = id;
  SaveWorkspacesAsync();
  NotifyObservers();
  return true;
}

const std::vector<WorkspaceInfo>& VeloqWorkspaceService::GetWorkspaces() const {
  return workspaces_;
}

const WorkspaceInfo* VeloqWorkspaceService::GetWorkspace(int id) const {
  for (const auto& ws : workspaces_) {
    if (ws.id == id) {
      return &ws;
    }
  }
  return nullptr;
}

bool VeloqWorkspaceService::AssignTabToWorkspace(int tab_id, int workspace_id) {
  if (tab_id <= 0) {
    return false;
  }
  WorkspaceInfo* target_ws = nullptr;
  for (auto& ws : workspaces_) {
    if (ws.id == workspace_id) {
      target_ws = &ws;
      break;
    }
  }
  if (!target_ws) {
    return false;
  }

  // Remove tab from any other workspace it was in
  for (auto& ws : workspaces_) {
    auto it = std::find(ws.tab_session_ids.begin(), ws.tab_session_ids.end(),
                        tab_id);
    if (it != ws.tab_session_ids.end()) {
      ws.tab_session_ids.erase(it);
    }
  }

  target_ws->tab_session_ids.push_back(tab_id);
  SaveWorkspacesAsync();
  NotifyObservers();
  return true;
}

bool VeloqWorkspaceService::RemoveTab(int tab_id) {
  bool removed = false;
  for (auto& ws : workspaces_) {
    auto it = std::find(ws.tab_session_ids.begin(), ws.tab_session_ids.end(),
                        tab_id);
    if (it != ws.tab_session_ids.end()) {
      ws.tab_session_ids.erase(it);
      removed = true;
    }
  }
  if (removed) {
    SaveWorkspacesAsync();
    NotifyObservers();
  }
  return removed;
}

int VeloqWorkspaceService::GetWorkspaceForTab(int tab_id) const {
  for (const auto& ws : workspaces_) {
    auto it = std::find(ws.tab_session_ids.begin(), ws.tab_session_ids.end(),
                        tab_id);
    if (it != ws.tab_session_ids.end()) {
      return ws.id;
    }
  }
  return active_workspace_id_;
}

bool VeloqWorkspaceService::RenameWorkspace(int id, const std::string& name) {
  if (name.empty()) {
    return false;
  }
  for (auto& ws : workspaces_) {
    if (ws.id == id) {
      ws.name = name;
      SaveWorkspacesAsync();
      NotifyObservers();
      return true;
    }
  }
  return false;
}

bool VeloqWorkspaceService::AddSavedUrl(int workspace_id, const GURL& url) {
  if (!url.is_valid()) {
    return false;
  }
  for (auto& ws : workspaces_) {
    if (ws.id == workspace_id) {
      auto it = std::find(ws.saved_urls.begin(), ws.saved_urls.end(), url);
      if (it == ws.saved_urls.end()) {
        ws.saved_urls.push_back(url);
        SaveWorkspacesAsync();
        NotifyObservers();
        return true;
      }
      return false;
    }
  }
  return false;
}

bool VeloqWorkspaceService::RemoveSavedUrl(int workspace_id, const GURL& url) {
  for (auto& ws : workspaces_) {
    if (ws.id == workspace_id) {
      auto it = std::find(ws.saved_urls.begin(), ws.saved_urls.end(), url);
      if (it != ws.saved_urls.end()) {
        ws.saved_urls.erase(it);
        SaveWorkspacesAsync();
        NotifyObservers();
        return true;
      }
      return false;
    }
  }
  return false;
}

void VeloqWorkspaceService::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}

void VeloqWorkspaceService::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

void VeloqWorkspaceService::NotifyObservers() {
  for (auto& obs : observers_) {
    obs.OnWorkspaceChanged(active_workspace_id_, workspaces_);
  }
}

}  // namespace veloq
