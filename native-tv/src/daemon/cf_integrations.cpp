#include "daemon/cf_integrations.hpp"

#include "daemon/json_file.hpp"

#include <chrono>
#include <cstdlib>
#include <curl/curl.h>
#include <fstream>
#include <mutex>
#include <sstream>

namespace nativetv {
namespace daemon {
namespace {

const size_t kMaxBytes = 64 * 1024;
const int kDefaultDebounce = 30;
const int kDebounceChoices[] = {10, 15, 30, 60, 120};
// The corner the pop-up card sits in (24 px inset from both edges). bottom-right is the original spec.
const char *const kCorners[] = {"bottom-right", "bottom-left", "top-right", "top-left"};
const char *const kDefaultCorner = "bottom-right";
// doorcam-proxy on mxlinux (relay/nginx.conf); /health is allowed from the LAN.
const char *const kDefaultRelayHealth = "http://192.168.1.2:1985/health";
const char *const kKeybinds = "/home/root/.config/lginputhook/keybinds.json";

std::string dataFile(const std::string &dataRoot, const std::string &name) {
    const std::string root = dataRoot.empty() ? "/var/lib/tvweb" : dataRoot;
    return root[root.size() - 1] == '/' ? root + name : root + "/" + name;
}

std::string rooted(const std::string &systemRoot, const char *absolute) {
    if (systemRoot.empty() || systemRoot == "/") return absolute;
    return systemRoot + absolute;
}

Json readJsonFile(const std::string &path) {
    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input) return Json();
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return Json::parse(buffer.str());
}

Json defaults() {
    Json ring = Json::object();
    ring.set("popupEnabled", Json::flag(true));
    ring.set("debounceSeconds", Json::numeric(kDefaultDebounce));
    ring.set("corner", Json::text(kDefaultCorner));
    Json all = Json::object();
    all.set("ring", ring);
    return all;
}

// Stored values, checked, over the defaults.
Json stored(const std::string &dataRoot) {
    Json result = defaults();
    JsonFile file(dataFile(dataRoot, "cf-integrations.json"), kMaxBytes);
    const JsonFileResult loaded = file.load();
    if (!loaded.found || !loaded.value.isObject()) return result;
    const Json ring = loaded.value["ring"];
    Json merged = result["ring"];
    if (ring["popupEnabled"].isBoolean())
        merged.set("popupEnabled", Json::flag(ring["popupEnabled"].boolean()));
    if (ring["debounceSeconds"].isNumber()) {
        const int value = static_cast<int>(ring["debounceSeconds"].number());
        for (int choice : kDebounceChoices)
            if (choice == value) merged.set("debounceSeconds", Json::numeric(value));
    }
    if (ring["corner"].isString())
        for (const char *corner : kCorners)
            if (ring["corner"].string() == corner) merged.set("corner", Json::text(corner));
    result.set("ring", merged);
    return result;
}

size_t discard(char *, size_t size, size_t count, void *) { return size * count; }

// Is the camera relay answering? Cached for 15 s so the Settings poll does not hammer it.
bool relayRunning() {
    static std::mutex mutex;
    static std::chrono::steady_clock::time_point checked;
    static bool cached = false;
    static bool ever = false;
    std::lock_guard<std::mutex> lock(mutex);
    const auto now = std::chrono::steady_clock::now();
    if (ever && now - checked < std::chrono::seconds(15)) return cached;
    const char *override = std::getenv("CF_RELAY_HEALTH_URL");
    const std::string url = override && *override ? override : kDefaultRelayHealth;
    bool ok = false;
    if (CURL *curl = curl_easy_init()) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 800L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 500L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discard);
        curl_easy_setopt(curl, CURLOPT_PROXY, "");
        long status = 0;
        if (curl_easy_perform(curl) == CURLE_OK) {
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
            ok = status >= 200 && status < 400;
        }
        curl_easy_cleanup(curl);
    }
    cached = ok;
    checked = now;
    ever = true;
    return ok;
}

std::string appName(const std::string &id) {
    if (id.empty()) return "Nothing";
    if (id == "com.cf.doorcam") return "Ring";
    if (id == "com.cf.picker") return "Watch picker";
    if (id == "com.beb.plxnative.nightly") return "Plyn";
    if (id == "io.github.ihtisham1211.nativetv") return "Native Tv";
    return id;
}

Json button(const std::string &name, const std::string &target, const std::string &via) {
    Json row = Json::object();
    row.set("button", Json::text(name));
    row.set("target", Json::text(target));
    row.set("targetName", Json::text(appName(target)));
    row.set("via", Json::text(via));
    return row;
}

Json buttons(const std::string &dataRoot, const std::string &systemRoot) {
    Json rows = Json::array();
    const Json remote = readJsonFile(dataFile(dataRoot, "remotekeys.json"));
    rows.add(button("Sling", remote["keys"]["slingtv"].string(), "Native Tv"));
    const Json binds = readJsonFile(rooted(systemRoot, kKeybinds));
    rows.add(button("Alexa", binds["1086"]["id"].string(), "lginputhook"));
    rows.add(button("LG Channels", binds["1043"]["id"].string(), "lginputhook"));
    return rows;
}

} // namespace

Json cfIntegrationsStatus(const std::string &dataRoot, const std::string &systemRoot) {
    Json result = stored(dataRoot);
    result.set("ok", Json::flag(true));
    Json ring = result["ring"];
    // The pop-up spec as built (docs/ring-doorcam.md); shown, not editable yet.
    ring.set("popupWidth", Json::numeric(768));
    ring.set("popupHeight", Json::numeric(432));
    ring.set("popupSeconds", Json::numeric(25));
    ring.set("streamWidth", Json::numeric(1280));
    ring.set("streamFps", Json::numeric(10));
    ring.set("onlyWhenActive", Json::flag(true));
    Json relay = Json::object();
    relay.set("running", Json::flag(relayRunning()));
    ring.set("relay", relay);
    result.set("ring", ring);
    result.set("buttons", buttons(dataRoot, systemRoot));
    return result;
}

Json cfIntegrationsSet(const std::string &dataRoot, const std::string &systemRoot, const Json &body) {
    const auto failure = [](const std::string &message) {
        Json response = Json::object();
        response.set("ok", Json::flag(false));
        response.set("error", Json::text(message));
        return response;
    };
    if (!body.isObject() || !body["key"].isString()) return failure("key expected");
    const std::string key = body["key"].string();
    static std::mutex writeMutex;
    std::lock_guard<std::mutex> lock(writeMutex);
    Json document = stored(dataRoot);
    Json ring = document["ring"];
    if (key == "ring.popupEnabled") {
        if (!body["value"].isBoolean()) return failure("value must be true or false");
        ring.set("popupEnabled", Json::flag(body["value"].boolean()));
    } else if (key == "ring.debounceSeconds") {
        if (!body["value"].isNumber()) return failure("value must be a number");
        const int value = static_cast<int>(body["value"].number());
        bool known = false;
        for (int choice : kDebounceChoices) known = known || choice == value;
        if (!known) return failure("debounce must be 10, 15, 30, 60 or 120 seconds");
        ring.set("debounceSeconds", Json::numeric(value));
    } else if (key == "ring.corner") {
        if (!body["value"].isString()) return failure("value must be a corner name");
        bool known = false;
        for (const char *corner : kCorners) known = known || body["value"].string() == corner;
        if (!known) return failure("corner must be bottom-right, bottom-left, top-right or top-left");
        ring.set("corner", Json::text(body["value"].string()));
    } else {
        return failure("unknown setting " + key);
    }
    document.set("ring", ring);
    JsonFile file(dataFile(dataRoot, "cf-integrations.json"), kMaxBytes);
    std::string error;
    if (!file.save(document, &error)) return failure(error.empty() ? "could not save" : error);
    return cfIntegrationsStatus(dataRoot, systemRoot);
}

} // namespace daemon
} // namespace nativetv
