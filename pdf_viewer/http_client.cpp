#include "compat.h"
#include <curl/curl.h>
#include <thread>

namespace {
size_t curl_write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* out = static_cast<std::string*>(userdata);
    size_t bytes = size * nmemb;
    out->append(ptr, bytes);
    return bytes;
}

size_t curl_header_cb(char* buffer, size_t size, size_t nitems, void* userdata) {
    auto* content_type = static_cast<std::string*>(userdata);
    size_t bytes = size * nitems;
    std::string line(buffer, bytes);
    std::string lower = line;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const std::string prefix = "content-type:";
    if (lower.rfind(prefix, 0) == 0) {
        std::string val = line.substr(prefix.size());
        while (!val.empty() && (val.front() == ' ' || val.front() == '\t')) val.erase(val.begin());
        while (!val.empty() && (val.back() == '\r' || val.back() == '\n' || val.back() == ' ')) val.pop_back();
        *content_type = val;
    }
    return bytes;
}

void ensure_curl_global_init() {
    static bool initialized = []() {
        curl_global_init(CURL_GLOBAL_DEFAULT);
        return true;
    }();
    (void)initialized;
}
} // namespace

void sioyek_http_start_async(QNetworkAccessManager* mgr, QNetworkReply* reply,
                             const std::string& method, const QNetworkRequest& req,
                             const std::string& body) {
    ensure_curl_global_init();
    std::string url = req.req_url.toString().toStdString();
    auto headers = req.raw_headers;

    std::thread([mgr, reply, method, url, headers, body]() {
        std::string resp_body;
        std::string content_type;
        long http_code = 0;

        CURL* curl = curl_easy_init();
        if (curl) {
            curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
            curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
            curl_easy_setopt(curl, CURLOPT_USERAGENT, "sioyek-qtless/2.0");
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_cb);
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp_body);
            curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, curl_header_cb);
            curl_easy_setopt(curl, CURLOPT_HEADERDATA, &content_type);

            if (method == "HEAD") {
                curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
            } else if (method == "POST") {
                curl_easy_setopt(curl, CURLOPT_POST, 1L);
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.data());
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
            } else if (!body.empty()) {
                curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str());
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.data());
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
            }

            struct curl_slist* slist = nullptr;
            for (const auto& [k, v] : headers) {
                std::string hdr = k + ": " + v;
                slist = curl_slist_append(slist, hdr.c_str());
            }
            if (slist) {
                curl_easy_setopt(curl, CURLOPT_HTTPHEADER, slist);
            }

            curl_easy_perform(curl);
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

            if (slist) curl_slist_free_all(slist);
            curl_easy_cleanup(curl);
        }

        QNetworkAccessManager::enqueue_completed(mgr, reply, std::move(resp_body), std::move(content_type), http_code);
    }).detach();
}
