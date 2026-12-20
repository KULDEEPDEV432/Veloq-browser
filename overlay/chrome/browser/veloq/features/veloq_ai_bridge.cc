// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/features/veloq_ai_bridge.h"

#include <utility>

#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/strings/escape.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/values.h"
#include "chrome/common/chrome_isolated_world_ids.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "net/base/url_util.h"
#include "net/http/http_response_headers.h"
#include "net/http/http_util.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "services/network/public/cpp/simple_url_loader.h"
#include "services/network/public/mojom/url_response_head.mojom.h"

namespace veloq {

namespace {

constexpr net::NetworkTrafficAnnotationTag kAiTrafficAnnotation =
    net::DefineNetworkTrafficAnnotation("veloq_chat_provider", R"(
        semantics {
          sender: "Veloq Multi-AI Bridge"
          description: "Sends a user prompt and optionally selected page context to their chosen AI provider."
          trigger: "User clicks AI Assist / Ollama in Veloq browser."
          data: "User-selected prompt or page digest."
          destination: OTHER
          destination_other: "Configured AI provider or loopback Ollama service."
        }
        policy {
          cookies_allowed: NO
          setting: "Can be disabled via Veloq Settings."
          policy_exception_justification: "User initiated request."
        })");

const char16_t kDomExtractionScript[] =
    uR"(
(function() {
  try {
    var isYouTube = window.location.hostname.includes('youtube.com') &&
                    window.location.pathname.includes('/watch');
    if (isYouTube) {
      var ytTitle = document.querySelector('h1.ytd-watch-metadata, #title h1')?.innerText || document.title;
      var ytChannel = document.querySelector('#channel-name, ytd-channel-name')?.innerText || '';
      var ytDesc = document.querySelector('#description-inline-expander, #description')?.innerText || '';
      return 'YouTube Video: ' + ytTitle + '\nChannel: ' + ytChannel + '\n\nDescription:\n' + ytDesc.slice(0, 4000);
    }

    var mainArticle = document.querySelector('article, main, [role="main"]');
    var rawText = (mainArticle ? mainArticle.innerText : document.body.innerText) || '';
    return rawText.replace(/\s+/g, ' ').trim().slice(0, 8000);
  } catch(e) {
    return document.title || '';
  }
})()
)";

}  // namespace

VeloqAiBridge::VeloqAiBridge() = default;

VeloqAiBridge::~VeloqAiBridge() = default;

void VeloqAiBridge::GetPageDigest(content::WebContents* web_contents,
                                  const std::string& task_type,
                                  TextCallback callback) {
  if (!web_contents ||
      !web_contents->GetLastCommittedURL().SchemeIsHTTPOrHTTPS() ||
      !web_contents->GetPrimaryMainFrame()) {
    std::move(callback).Run("No active page loaded to analyze.");
    return;
  }

  std::string title = base::UTF16ToUTF8(web_contents->GetTitle());
  GURL url = web_contents->GetLastCommittedURL();

  auto* main_frame = web_contents->GetPrimaryMainFrame();
  main_frame->ExecuteJavaScriptInIsolatedWorld(
      std::u16string(kDomExtractionScript),
      base::BindOnce(&VeloqAiBridge::OnDomTextExtracted,
                     weak_factory_.GetWeakPtr(), task_type, title, url,
                     std::move(callback)),
      ISOLATED_WORLD_ID_CHROME_INTERNAL);
}

void VeloqAiBridge::OnDomTextExtracted(const std::string& task_type,
                                       const std::string& title,
                                       const GURL& url,
                                       TextCallback callback,
                                       base::Value result) {
  std::string content;
  if (result.is_string()) {
    content = result.GetString();
  }

  if (content.empty()) {
    content = title;
  }

  std::string prompt = BuildTaskPrompt(task_type, title, url, content);
  std::move(callback).Run(prompt);
}

// static
std::string VeloqAiBridge::BuildTaskPrompt(const std::string& task_type,
                                           const std::string& title,
                                           const GURL& url,
                                           const std::string& content) {
  if (task_type == "summarize") {
    return "Please provide a concise, high-yield bulleted summary of the "
           "following webpage content.\n\n"
           "Title: " +
           title +
           "\n"
           "URL: " +
           url.spec() +
           "\n\n"
           "Content:\n" +
           content;
  }

  if (task_type == "hinglish") {
    return "Please explain the following content in natural, fluent Hinglish "
           "(conversational Hindi written in Latin script mixed with English "
           "technical terms). Keep it engaging, clear, and informative.\n\n"
           "Title: " +
           title +
           "\n"
           "URL: " +
           url.spec() +
           "\n\n"
           "Content:\n" +
           content;
  }

  if (task_type == "youtube_digest") {
    return "Analyze this YouTube video page and extract key takeaways, core "
           "arguments, timestamps if available, and final conclusions.\n\n"
           "Title: " +
           title +
           "\n"
           "URL: " +
           url.spec() +
           "\n\n"
           "Content:\n" +
           content;
  }

  if (task_type == "fix_grammar") {
    return "Please proofread, polish, and fix the grammar, clarity, and tone "
           "of the following text while preserving its original meaning:\n\n" +
           content;
  }

  // Default fallback prompt
  return "Analyze and summarize the following content:\n\n"
         "Title: " +
         title + "\n\n" + content;
}

void VeloqAiBridge::QueryLocalOllama(
    scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
    const std::string& model,
    const std::string& prompt,
    OllamaCallback callback) {
  Query(std::move(url_loader_factory), "ollama", model, {}, {}, prompt,
        std::move(callback));
}

void VeloqAiBridge::Query(
    scoped_refptr<network::SharedURLLoaderFactory> factory,
    const std::string& provider,
    const std::string& model,
    const std::string& key,
    const std::string& base_url,
    const std::string& prompt,
    OllamaCallback callback) {
  if (pending_loader_) {
    std::move(callback).Run(false, "Another AI request is in progress.");
    return;
  }
  if (!factory || prompt.empty()) {
    std::move(callback).Run(false, "Enter a prompt and try again.");
    return;
  }
  auto request = std::make_unique<network::ResourceRequest>();
  request->method = "POST";
  request->credentials_mode = network::mojom::CredentialsMode::kOmit;
  request->redirect_mode = network::mojom::RedirectMode::kError;
  base::DictValue body;
  if (provider != "ollama" &&
      (key.empty() || !net::HttpUtil::IsValidHeaderValue(key))) {
    std::move(callback).Run(
        false,
        "Configure a valid API key for this provider in Veloq preferences.");
    return;
  }
  if (provider != "ollama" && model.empty()) {
    std::move(callback).Run(
        false, "Configure the provider model in Veloq preferences.");
    return;
  }
  if (provider == "gemini") {
    if (model.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRST"
                                "UVWXYZ0123456789-._") != std::string::npos) {
      std::move(callback).Run(false, "Enter a Gemini model ID.");
      return;
    }
    request->url =
        GURL("https://generativelanguage.googleapis.com/v1beta/models/" +
             model + ":generateContent");
    request->headers.SetHeader("x-goog-api-key", key);
    base::ListValue parts;
    parts.Append(base::DictValue().Set("text", prompt));
    base::ListValue contents;
    contents.Append(
        base::DictValue().Set("role", "user").Set("parts", std::move(parts)));
    body.Set("contents", std::move(contents));
  } else {
    if (provider == "ollama") {
      GURL endpoint(base_url.empty() ? "http://127.0.0.1:11434" : base_url);
      if (!endpoint.SchemeIsHTTPOrHTTPS() || !net::IsLocalhost(endpoint) ||
          endpoint.has_username() || endpoint.has_password() || endpoint.has_query() ||
          endpoint.has_ref()) {
        std::move(callback).Run(false, "Enter a loopback URL for local Ollama.");
        return;
      }
      request->url = endpoint.Resolve("/api/chat");
    } else if (provider == "openai") {
      GURL endpoint(base_url.empty() ? "https://api.openai.com/v1" : base_url);
      if (!endpoint.is_valid() || endpoint.has_username() ||
          endpoint.has_password() || endpoint.has_query() ||
          endpoint.has_ref() ||
          !(endpoint.SchemeIs("https") ||
            (endpoint.SchemeIs("http") && net::IsLocalhost(endpoint)))) {
        std::move(callback).Run(
            false,
            "Configure an HTTPS API base URL or a loopback HTTP server.");
        return;
      }
      request->url =
          GURL(endpoint.spec() + (endpoint.path().ends_with("/") ? "" : "/") +
               "chat/completions");
      request->headers.SetHeader("Authorization", "Bearer " + key);
    } else {
      std::move(callback).Run(
          false, "Select Ollama, Gemini or an OpenAI-compatible provider.");
      return;
    }
    base::ListValue messages;
    messages.Append(
        base::DictValue().Set("role", "user").Set("content", prompt));
    body.Set("messages", std::move(messages));
    body.Set("model", model.empty() ? "llama3.2" : model);
    body.Set("stream", false);
  }
  auto json = base::WriteJson(body);
  if (!json) {
    std::move(callback).Run(false, "Could not encode the prompt.");
    return;
  }
  pending_loader_ = network::SimpleURLLoader::Create(std::move(request),
                                                     kAiTrafficAnnotation);
  pending_loader_->AttachStringForUpload(*json, "application/json");
  pending_loader_->SetTimeoutDuration(base::Seconds(60));
  pending_callback_ = std::move(callback);
  pending_loader_->DownloadToString(
      factory.get(),
      base::BindOnce(&VeloqAiBridge::OnResponse, weak_factory_.GetWeakPtr(),
                     provider),
      4 * 1024 * 1024);
}

void VeloqAiBridge::OnResponse(std::string provider,
                               std::optional<std::string> body) {
  auto cb = std::move(pending_callback_);
  auto loader = std::move(pending_loader_);
  if (!body) {
    if (loader->ResponseInfo() && loader->ResponseInfo()->headers) {
      std::move(cb).Run(
          false, "Provider returned HTTP " +
                     base::NumberToString(
                         loader->ResponseInfo()->headers->response_code()) +
                     ". Check the model, API key and provider quota.");
    } else {
      std::move(cb).Run(false, provider == "ollama"
                                   ? "Ollama is unreachable. Start ollama "
                                     "serve and check the installed model."
                                   : "Provider is unreachable. Check the API "
                                     "base URL and connection.");
    }
    return;
  }
  auto root =
      base::JSONReader::ReadDict(*body, base::JSON_PARSE_CHROMIUM_EXTENSIONS);
  std::string reply;
  if (root) {
    if (provider == "gemini") {
      auto* list = root->FindList("candidates");
      if (list && !list->empty() && list->front().is_dict()) {
        if (auto* parts =
                list->front().GetDict().FindListByDottedPath("content.parts")) {
          for (const auto& part : *parts) {
            if (part.is_dict()) {
              if (auto* text = part.GetDict().FindString("text")) {
                reply += *text;
              }
            }
          }
        }
      }
    } else {
      const base::DictValue* d = &*root;
      if (provider == "openai") {
        auto* choices = d->FindList("choices");
        d = choices && !choices->empty() ? choices->front().GetIfDict()
                                         : nullptr;
      }
      if (d) {
        if (auto* text = d->FindStringByDottedPath("message.content")) {
          reply = *text;
        }
      }
    }
  }
  std::move(cb).Run(!reply.empty(),
                    reply.empty()
                        ? "The provider returned no text for this request."
                        : reply);
}

// static
std::string VeloqAiBridge::GetAiHandoffUrl(const std::string& provider,
                                           const std::string& prompt) {
  std::string encoded = base::EscapeQueryParamValue(prompt, true);
  std::string lower_provider = base::ToLowerASCII(provider);

  if (lower_provider == "free") {
    return "https://www.google.com/search?udm=50&q=" + encoded;
  }
  if (lower_provider == "gemini") {
    return "https://gemini.google.com/app?prompt=" + encoded;
  }
  if (lower_provider == "chatgpt") {
    return "https://chatgpt.com/?q=" + encoded;
  }
  if (lower_provider == "claude") {
    return "https://claude.ai/new?q=" + encoded;
  }
  if (lower_provider == "perplexity") {
    return "https://www.perplexity.ai/search?q=" + encoded;
  }

  return "https://www.google.com/search?q=" + encoded;
}

}  // namespace veloq
