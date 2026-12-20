// Copyright 2026 The Veloq Authors
#include <map>

#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/no_destructor.h"
#include "base/strings/string_util.h"
#include "base/time/time.h"
#include "chrome/browser/veloq/features/veloq_features_handler.h"
#include "mojo/public/cpp/bindings/clone_traits.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/data_decoder/public/cpp/data_decoder.h"
#include "services/data_decoder/public/cpp/safe_xml_parser.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "services/network/public/cpp/simple_url_loader.h"
#include "third_party/re2/src/re2/re2.h"

namespace veloq {
namespace {
using Articles = std::vector<mojom::NewsArticlePtr>;
struct Feed {
  base::TimeTicks fetched;
  Articles articles;
};
auto& Feeds() {
  static base::NoDestructor<std::map<std::string, Feed>> feeds;
  return *feeds;
}
struct Weather {
  base::TimeTicks fetched;
  std::string temp, condition, location;
};
Weather& Forecast() {
  static base::NoDestructor<Weather> weather;
  return *weather;
}
void Fetch(network::SharedURLLoaderFactory* factory,
           GURL url,
           base::OnceCallback<void(std::optional<std::string>)> callback) {
  constexpr auto annotation =
      net::DefineNetworkTrafficAnnotation("veloq_newtab_discover", R"(
    semantics { sender: "Veloq New Tab" description: "Retrieves news and current weather."
      trigger: "Opening the feed or choosing a category." data: "Feed category or default city."
      destination: WEBSITE }
    policy { cookies_allowed: NO setting: "Hide the Discover feed in Personalize."
      policy_exception_justification: "No enterprise policy." })");
  auto request = std::make_unique<network::ResourceRequest>();
  request->url = std::move(url);
  request->credentials_mode = network::mojom::CredentialsMode::kOmit;
  request->headers.SetHeader("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36");
  auto loader =
      network::SimpleURLLoader::Create(std::move(request), annotation);
  auto* ptr = loader.get();
  ptr->SetTimeoutDuration(base::Seconds(10));
  ptr->DownloadToString(
      factory,
      base::BindOnce(
          [](std::unique_ptr<network::SimpleURLLoader>,
             base::OnceCallback<void(std::optional<std::string>)> cb,
             std::optional<std::string> body) {
            std::move(cb).Run(std::move(body));
          },
          std::move(loader), std::move(callback)),
      2 * 1024 * 1024);
}
std::string ChildText(const base::Value& node, const char* tag) {
  auto* child = data_decoder::GetXmlElementChildWithTag(node, tag);
  std::string text;
  if (child) {
    data_decoder::GetXmlElementText(*child, &text);
  }
  return text;
}
void Parsed(std::string category,
            mojom::VeloqFeaturesHandler::GetDiscoverFeedCallback cb,
            data_decoder::DataDecoder::ValueOrError xml) {
  auto& cache = Feeds()[category];
  Articles articles;
  auto* channel =
      xml ? data_decoder::GetXmlElementChildWithTag(*xml, "channel") : nullptr;
  if (channel) {
    std::vector<const base::Value*> items;
    data_decoder::GetAllXmlElementChildrenWithTag(*channel, "item", &items);
    for (auto* item : items) {
      auto a = mojom::NewsArticle::New();
      a->title = ChildText(*item, "title");
      a->url = ChildText(*item, "link");
      if (a->title.empty() || !GURL(a->url).SchemeIs("https")) {
        continue;
      }
      a->source = ChildText(*item, "source");
      if (a->source.empty()) {
        a->source = ChildText(*channel, "title");
      }
      a->published_at = ChildText(*item, "pubDate");
      a->category = category;
      a->summary = ChildText(*item, "description");
      for (auto tag : {"media:thumbnail", "media:content", "enclosure"}) {
        auto* image = data_decoder::GetXmlElementChildWithTag(*item, tag);
        if (!image) {
          continue;
        }
        auto url = data_decoder::GetXmlElementAttribute(*image, "url");
        if (GURL(url).SchemeIs("https")) {
          a->image_url = url;
          break;
        }
      }
      if (a->image_url.empty()) {
        RE2::PartialMatch(a->summary,
                          R"re((?i)<img\b[^>]*\bsrc=["'](https://[^"']+))re",
                          &a->image_url);
      }
      RE2::GlobalReplace(&a->summary, "<[^>]+>", " ");
      articles.push_back(std::move(a));
      if (articles.size() == 30) {
        break;
      }
    }
  }
  if (!articles.empty()) {
    cache.articles = std::move(articles);
    cache.fetched = base::TimeTicks::Now();
  }
  std::move(cb).Run(mojo::Clone(cache.articles));
}
}  // namespace

void VeloqFeaturesHandler::GetDiscoverFeed(const std::string& category,
                                           GetDiscoverFeedCallback cb) {
  static const base::NoDestructor<std::map<std::string, std::string>> urls(
      {{"discover", "https://feeds.bbci.co.uk/news/rss.xml"},
       {"news", "https://feeds.bbci.co.uk/news/world/rss.xml"},
       {"india", "https://feeds.bbci.co.uk/news/world/asia/india/rss.xml"},
       {"tech", "https://feeds.bbci.co.uk/news/technology/rss.xml"},
       {"sports", "https://feeds.bbci.co.uk/sport/rss.xml"},
       {"business", "https://feeds.bbci.co.uk/news/business/rss.xml"},
       {"entertainment",
        "https://feeds.bbci.co.uk/news/entertainment_and_arts/rss.xml"}});
  auto it = urls->find(category);
  if (it == urls->end()) {
    std::move(cb).Run({});
    return;
  }
  auto& cache = Feeds()[category];
  if (!cache.fetched.is_null() &&
      base::TimeTicks::Now() - cache.fetched < base::Minutes(15)) {
    std::move(cb).Run(mojo::Clone(cache.articles));
    return;
  }
  Fetch(url_loader_factory_.get(), GURL(it->second),
        base::BindOnce(
            [](std::string category, GetDiscoverFeedCallback cb,
               std::optional<std::string> body) {
              if (!body) {
                std::move(cb).Run(mojo::Clone(Feeds()[category].articles));
                return;
              }
              data_decoder::DataDecoder::ParseXmlIsolated(
                  *body,
                  data_decoder::mojom::XmlParser::WhitespaceBehavior::kIgnore,
                  base::BindOnce(&Parsed, category, std::move(cb)));
            },
            category, std::move(cb)));
}

void VeloqFeaturesHandler::RefreshDiscoverFeed(const std::string& category,
                                               RefreshDiscoverFeedCallback cb) {
  if (auto it = Feeds().find(category); it != Feeds().end()) {
    it->second.fetched = {};
  }
  GetDiscoverFeed(category, std::move(cb));
}

void VeloqFeaturesHandler::GetWeather(GetWeatherCallback cb) {
  auto& cache = Forecast();
  if (!cache.fetched.is_null() &&
      base::TimeTicks::Now() - cache.fetched < base::Minutes(30)) {
    std::move(cb).Run(cache.temp, cache.condition, cache.location);
    return;
  }
  Fetch(
      url_loader_factory_.get(), GURL("https://wttr.in/New%20Delhi?format=j1"),
      base::BindOnce(
          [](GetWeatherCallback cb, std::optional<std::string> body) {
            auto& cache = Forecast();
            auto root =
                body ? base::JSONReader::ReadDict(*body, base::JSON_PARSE_RFC)
                     : std::nullopt;
            auto* list = root ? root->FindList("current_condition") : nullptr;
            if (list && !list->empty() && list->front().is_dict()) {
              auto& row = list->front().GetDict();
              auto* t = row.FindString("temp_C");
              auto* desc = row.FindList("weatherDesc");
              if (t && desc && !desc->empty() && desc->front().is_dict()) {
                if (auto* condition =
                        desc->front().GetDict().FindString("value")) {
                  cache = {base::TimeTicks::Now(), *t, *condition, "New Delhi"};
                }
              }
            }
            std::move(cb).Run(cache.temp, cache.condition, cache.location);
          },
          std::move(cb)));
}
}  // namespace veloq
