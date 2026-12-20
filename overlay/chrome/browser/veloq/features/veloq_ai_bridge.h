// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_FEATURES_VELOQ_AI_BRIDGE_H_
#define CHROME_BROWSER_VELOQ_FEATURES_VELOQ_AI_BRIDGE_H_

#include <memory>
#include <string>

#include "base/functional/callback.h"
#include "base/memory/weak_ptr.h"
#include "base/values.h"
#include "url/gurl.h"

namespace content {
class WebContents;
}  // namespace content

namespace network {
class SharedURLLoaderFactory;
class SimpleURLLoader;
}  // namespace network

namespace veloq {

class VeloqAiBridge {
 public:
  using TextCallback = base::OnceCallback<void(const std::string&)>;
  using OllamaCallback =
      base::OnceCallback<void(bool success, const std::string& response)>;

  VeloqAiBridge();
  ~VeloqAiBridge();

  VeloqAiBridge(const VeloqAiBridge&) = delete;
  VeloqAiBridge& operator=(const VeloqAiBridge&) = delete;

  // Extracts readable DOM content or YouTube video cues from active WebContents
  // and formats a tailored prompt for |task_type| ("summarize", "hinglish",
  // "youtube_digest", "fix_grammar").
  void GetPageDigest(content::WebContents* web_contents,
                     const std::string& task_type,
                     TextCallback callback);

  // Queries local Ollama daemon (http://127.0.0.1:11434/api/chat) using
  // SimpleURLLoader.
  void QueryLocalOllama(
      scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
      const std::string& model,
      const std::string& prompt,
      OllamaCallback callback);

  void Query(scoped_refptr<network::SharedURLLoaderFactory> factory,
             const std::string& provider,
             const std::string& model,
             const std::string& key,
             const std::string& base_url,
             const std::string& prompt,
             OllamaCallback callback);

  // Generates web handoff URLs for Gemini, ChatGPT, Claude, and Perplexity.
  static std::string GetAiHandoffUrl(const std::string& provider,
                                     const std::string& prompt);

  // Assembles structured prompt based on content and task type.
  static std::string BuildTaskPrompt(const std::string& task_type,
                                     const std::string& title,
                                     const GURL& url,
                                     const std::string& content);

 private:
  void OnDomTextExtracted(const std::string& task_type,
                          const std::string& title,
                          const GURL& url,
                          TextCallback callback,
                          base::Value result);

  void OnResponse(std::string provider, std::optional<std::string> body);

  std::unique_ptr<network::SimpleURLLoader> pending_loader_;
  OllamaCallback pending_callback_;

  base::WeakPtrFactory<VeloqAiBridge> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_FEATURES_VELOQ_AI_BRIDGE_H_
