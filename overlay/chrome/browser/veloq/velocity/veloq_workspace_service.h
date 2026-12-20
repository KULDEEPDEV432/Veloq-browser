// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_VELOCITY_VELOQ_WORKSPACE_SERVICE_H_
#define CHROME_BROWSER_VELOQ_VELOCITY_VELOQ_WORKSPACE_SERVICE_H_

#include <string>
#include <vector>

#include "base/files/file_path.h"
#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "url/gurl.h"

namespace veloq {

struct WorkspaceInfo {
  int id = 0;
  std::string name;
  std::string accent_hex;
  std::vector<int> tab_session_ids;
  std::vector<GURL> saved_urls;
};

// Manages persistent, isolated Workspaces (Work, Study, Dev, Chill) for Veloq.
// Tab assignments, active workspace, and saved URLs are persisted asynchronously
// to VeloqWorkspaces.json under the user's profile directory.
class VeloqWorkspaceService {
 public:
  class Observer : public base::CheckedObserver {
   public:
    virtual void OnWorkspaceChanged(
        int active_workspace_id,
        const std::vector<WorkspaceInfo>& workspaces) {}
    ~Observer() override = default;
  };

  explicit VeloqWorkspaceService(const base::FilePath& profile_path);
  ~VeloqWorkspaceService();

  VeloqWorkspaceService(const VeloqWorkspaceService&) = delete;
  VeloqWorkspaceService& operator=(const VeloqWorkspaceService&) = delete;

  // Active workspace querying & switching
  int GetActiveWorkspaceId() const;
  bool SwitchWorkspace(int id);

  // Workspaces collection
  const std::vector<WorkspaceInfo>& GetWorkspaces() const;
  const WorkspaceInfo* GetWorkspace(int id) const;

  // Tab management
  bool AssignTabToWorkspace(int tab_id, int workspace_id);
  bool RemoveTab(int tab_id);
  int GetWorkspaceForTab(int tab_id) const;

  // Workspace configuration
  bool RenameWorkspace(int id, const std::string& name);
  bool AddSavedUrl(int workspace_id, const GURL& url);
  bool RemoveSavedUrl(int workspace_id, const GURL& url);

  // Observer registration
  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

 private:
  void InitDefaultWorkspaces();
  void LoadWorkspacesSync();
  void SaveWorkspacesAsync();
  void NotifyObservers();

  base::FilePath profile_path_;
  base::FilePath file_path_;

  int active_workspace_id_ = 1;
  std::vector<WorkspaceInfo> workspaces_;

  base::ObserverList<Observer> observers_;
  base::WeakPtrFactory<VeloqWorkspaceService> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_VELOCITY_VELOQ_WORKSPACE_SERVICE_H_
