#include "chrome/browser/veloq/interactions_host/veloq_interaction_config_store.h"

#include <utility>

#include "base/functional/bind.h"
#include "base/files/important_file_writer.h"
#include "base/files/file_util.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/values.h"
#include "base/task/thread_pool.h"

namespace veloq {

namespace {

base::DictValue ConfigToValue(const VeloqInteractionConfigStore::Config& c) {
  base::DictValue dict;
  dict.Set("gestures_enabled", c.gestures_enabled);
  dict.Set("selection_pill_enabled", c.selection_pill_enabled);
  dict.Set("hover_preconnect_enabled", c.hover_preconnect_enabled);
  base::ListValue dark_list;
  for (const auto& origin : c.smart_dark_enabled_origins)
    dark_list.Append(origin);
  dict.Set("smart_dark_enabled_origins", std::move(dark_list));
  base::DictValue snippets;
  for (const auto& [trigger, snippet] : c.slash_snippets)
    snippets.Set(trigger, snippet);
  dict.Set("slash_snippets", std::move(snippets));
  return dict;
}

VeloqInteractionConfigStore::Config ValueToConfig(const base::DictValue& d) {
  VeloqInteractionConfigStore::Config c;
  c.gestures_enabled = d.FindBool("gestures_enabled").value_or(true);
  c.selection_pill_enabled = d.FindBool("selection_pill_enabled").value_or(true);
  c.hover_preconnect_enabled =
      d.FindBool("hover_preconnect_enabled").value_or(true);
  if (const auto* list = d.FindList("smart_dark_enabled_origins")) {
    for (const auto& entry : *list) {
      if (const auto* s = entry.GetIfString())
        c.smart_dark_enabled_origins.insert(*s);
    }
  }
  if (const auto* dict = d.FindDict("slash_snippets")) {
    for (const std::pair<const std::string&, const base::Value&> entry : *dict) {
      const std::string& trigger = entry.first;
      const base::Value& value = entry.second;
      if (const auto* s = value.GetIfString())
        c.slash_snippets[trigger] = *s;
    }
  }
  return c;
}

}  // namespace

VeloqInteractionConfigStore::VeloqInteractionConfigStore(
    const base::FilePath& profile_path)
    : profile_path_(profile_path),
      config_path_(profile_path.Append(
          FILE_PATH_LITERAL("VeloqInteractionsConfig.json"))),
      clipvault_path_(profile_path.Append(
          FILE_PATH_LITERAL("VeloqClipVault.json"))),
      file_task_runner_(base::ThreadPool::CreateSequencedTaskRunner(
          {base::MayBlock(), base::TaskPriority::USER_VISIBLE,
           base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN})) {}

VeloqInteractionConfigStore::~VeloqInteractionConfigStore() = default;

void VeloqInteractionConfigStore::GetConfigForOrigin(
    const GURL& origin,
    ConfigCallback callback) {
  file_task_runner_->PostTaskAndReplyWithResult(
      FROM_HERE,
      base::BindOnce(&VeloqInteractionConfigStore::LoadConfig,
                     base::RetainedRef(this)),
      base::BindOnce(
          [](const GURL& origin, ConfigCallback callback,
             VeloqInteractionConfigStore::Config config) {
            bool smart_dark = config.smart_dark_enabled_origins.contains(
                origin.spec());
            std::move(callback).Run(config.gestures_enabled,
                                    config.selection_pill_enabled,
                                    config.hover_preconnect_enabled,
                                    smart_dark, config.slash_snippets);
          },
          origin, std::move(callback)));
}

void VeloqInteractionConfigStore::ToggleSmartDarkForOrigin(
    const GURL& origin) {
  file_task_runner_->PostTask(
      FROM_HERE,
      base::BindOnce(
          [](VeloqInteractionConfigStore* store) {
            store->LoadConfig();
          },
          base::RetainedRef(this)));
  file_task_runner_->PostTask(
      FROM_HERE,
      base::BindOnce(
          [](VeloqInteractionConfigStore* store, const GURL& origin) {
            base::AutoLock lock(store->lock_);
            const std::string spec = origin.spec();
            if (store->config_.smart_dark_enabled_origins.contains(spec)) {
              store->config_.smart_dark_enabled_origins.erase(spec);
            } else {
              store->config_.smart_dark_enabled_origins.insert(spec);
            }
            store->dirty_ = true;
          },
          base::RetainedRef(this), origin));
  ScheduleSave();
}

void VeloqInteractionConfigStore::UpdatePreferences(
    bool gestures_enabled,
    bool selection_pill_enabled,
    bool hover_preconnect_enabled) {
  file_task_runner_->PostTask(
      FROM_HERE,
      base::BindOnce(
          [](VeloqInteractionConfigStore* store, bool g, bool s, bool h) {
            base::AutoLock lock(store->lock_);
            store->config_.gestures_enabled = g;
            store->config_.selection_pill_enabled = s;
            store->config_.hover_preconnect_enabled = h;
            store->dirty_ = true;
          },
          base::RetainedRef(this), gestures_enabled, selection_pill_enabled,
          hover_preconnect_enabled));
  ScheduleSave();
}

bool VeloqInteractionConfigStore::GetSmartDarkForOriginSync(
    const GURL& origin) const {
  base::AutoLock lock(lock_);
  return config_.smart_dark_enabled_origins.contains(origin.spec());
}

std::map<std::string, std::string>
VeloqInteractionConfigStore::GetSlashSnippetsSync() const {
  base::AutoLock lock(lock_);
  return config_.slash_snippets;
}

bool VeloqInteractionConfigStore::gestures_enabled() const {
  base::AutoLock lock(lock_);
  return config_.gestures_enabled;
}

bool VeloqInteractionConfigStore::selection_pill_enabled() const {
  base::AutoLock lock(lock_);
  return config_.selection_pill_enabled;
}

bool VeloqInteractionConfigStore::hover_preconnect_enabled() const {
  base::AutoLock lock(lock_);
  return config_.hover_preconnect_enabled;
}

VeloqInteractionConfigStore::Config VeloqInteractionConfigStore::LoadConfig() {
  base::AutoLock lock(lock_);

  config_ = Config();

  if (base::PathExists(config_path_)) {
    std::string json;
    if (base::ReadFileToString(config_path_, &json)) {
      base::Value value = base::JSONReader::Read(json, base::JSON_PARSE_CHROMIUM_EXTENSIONS).value_or(base::Value());
      if (value.is_dict())
        config_ = ValueToConfig(value.GetDict());
    }
  }

  // Read-only merge: snippets edited in ClipVault work in Slash Snippets.
  if (base::PathExists(clipvault_path_)) {
    std::string json;
    if (base::ReadFileToString(clipvault_path_, &json)) {
      base::Value clip_value = base::JSONReader::Read(json, base::JSON_PARSE_CHROMIUM_EXTENSIONS).value_or(base::Value());
      if (const auto* dict = clip_value.GetIfDict()) {
        if (const auto* snippets = dict->FindDict("slash_snippets")) {
          for (const std::pair<const std::string&, const base::Value&> entry : *snippets) {
            const std::string& trigger = entry.first;
            const base::Value& snippet_value = entry.second;
            if (const auto* s = snippet_value.GetIfString()) {
              config_.slash_snippets[trigger] = *s;
            }
          }
        }
      }
    }
  }

  return config_;
}

void VeloqInteractionConfigStore::SaveConfigLocked() {
  base::AutoLock lock(lock_);
  std::string json;
  base::JSONWriter::Write(ConfigToValue(config_), &json);
  base::ImportantFileWriter::WriteFileAtomically(config_path_, json);
  dirty_ = false;
}

void VeloqInteractionConfigStore::ScheduleSave() {
  file_task_runner_->PostTask(
      FROM_HERE,
      base::BindOnce(&VeloqInteractionConfigStore::SaveConfigLocked,
                     base::RetainedRef(this)));
}

}  // namespace veloq
