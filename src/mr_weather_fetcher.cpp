#include <wx/log.h>

#include <curl/curl.h>

#include "mr_weather_fetcher.h"
#include "mr_utils.h"

wxDEFINE_EVENT(EVT_FETCH_COMPLETE, wxCommandEvent);

const std::string test_url =
    "https://archive-api.open-meteo.com/v1/archive"
    "?latitude=50&longitude=20"
    "&start_date=2026-04-01&end_date=2026-04-01"
    "&hourly=temperature_2m,rain,cloud_cover,wind_speed_10m";

// write callback function needed for libcurl, returns number of bytes written
static size_t WriteCallback(char* ptr, size_t size, size_t nmemb, void* userdata)
{
    size_t bytes = size * nmemb;

    try {
        static_cast<std::string*>(userdata)->append(ptr, bytes);
        return bytes;
    } 
    catch (const std::bad_alloc&) {
        return 0; 
    }
}

MrWeatherFetcher::MrWeatherFetcher()
{
}

MrWeatherFetcher::~MrWeatherFetcher()
{
}

void MrWeatherFetcher::TryFetch(wxEvtHandler* owner)
{
    // check if fetch already in progress - if so, return - else, raise flag
    if (m_is_fetching.exchange(true)) {
        wxLogMessage("MeteoRewind: [NET] Fetch already in progress.");
        return;
    }

    wxLogMessage("MeteoRewind: [NET] Starting API call...");

    // run detached worker thread
    std::thread(&MrWeatherFetcher::WorkerThread, this, owner, test_url).detach();
}

void MrWeatherFetcher::WorkerThread(wxEvtHandler* owner, const std::string& url)
{
    std::string http_body;
    long http_code = 0;
    bool is_success = false;

    /* Initialize libcurl & set options */
    CURL* curl = curl_easy_init();
    if (curl) {
        // client and target
        curl_easy_setopt(curl, CURLOPT_USERAGENT, GetUserAgent());
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        // response handling
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &http_body);
        // request flow control
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

        CURLcode res = curl_easy_perform(curl);

        if (res == CURLE_OK) {
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
            is_success = true;
        }
        else {
            http_body = curl_easy_strerror(res);
        }

        curl_easy_cleanup(curl);
    }
    else {
        http_body = "error: failed to initialize libcurl";
    }

    m_is_fetching = false;

    /* Send result to UI thread */
    auto* evt = new wxCommandEvent(EVT_FETCH_COMPLETE);
    evt->SetString(wxString::FromUTF8(http_body));
    evt->SetInt(is_success ? static_cast<int>(http_code) : 0);

    wxQueueEvent(owner, evt);
}
