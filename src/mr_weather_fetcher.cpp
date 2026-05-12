#include <wx/log.h>

#include <curl/curl.h>

#include "mr_weather_fetcher.h"
#include "mr_utils.h"

wxDEFINE_EVENT(EVT_FETCH_COMPLETE, wxCommandEvent);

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

void MrWeatherFetcher::TryFetch(wxEvtHandler* owner, const Tracks* tracks, ApiFetchStats* out_stats)
{
    // check if fetch already in progress - if so, return - else, raise flag
    if (m_is_fetching.exchange(true)) {
        wxLogMessage("MeteoRewind: [NET] Fetch already in progress.");
        return;
    }

    wxLogMessage("MeteoRewind: [NET] Starting API call...");

    std::thread(&MrWeatherFetcher::WorkerThread, this, owner, tracks, out_stats).detach();
}

void MrWeatherFetcher::WorkerThread(wxEvtHandler* owner, const Tracks* tracks, ApiFetchStats* out_stats)
{
    std::string http_body;
    long http_code = 0;

    /* Initialize libcurl & set options */
    CURL* curl = curl_easy_init();

    if (!curl) {
        wxLogMessage("MeteoRewind: [NET] error: failed to initialize libcurl");
        m_is_fetching = false;
        return;
    }

    // client and target
    curl_easy_setopt(curl, CURLOPT_USERAGENT, GetUserAgent());
    // response handling
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &http_body);
    // request flow control
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

    // iterate over all track points and fetch weather for each
    for (const Track& track : tracks->tracks) {
        for (const TrackSegment& seg : track.segments) {
            for (const TrackPoint& pt : seg.points) {

                out_stats->points_total++;

                // get hour for which we need weather
                std::tm utc_tm;
#ifdef _WIN32
                gmtime_s(&utc_tm, &pt.timestamp);
#else
                gmtime_r(&pt.timestamp, &utc_tm);
#endif
                char hour_buf[20];
                std::strftime(hour_buf, sizeof(hour_buf), "%Y-%m-%dT%H:00", &utc_tm);

                // build url for this point
                char url_buf[256];
                std::snprintf(url_buf, sizeof(url_buf),
                    "https://archive-api.open-meteo.com/v1/archive"
                    "?latitude=%.6f&longitude=%.6f"
                    "&start_hour=%s&end_hour=%s"
                    "&hourly=temperature_2m",
                    pt.lat, pt.lon, hour_buf, hour_buf);

                http_body.clear();
                http_code = 0;

                curl_easy_setopt(curl, CURLOPT_URL, url_buf);
                out_stats->points_fetched++;

                CURLcode res = curl_easy_perform(curl);

                if (res == CURLE_OK) {
                    // get HTTP status code
                    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
                    
                    if (http_code >= 200 && http_code < 300) {
                        out_stats->fetch_success++;
                    } 
                    else {
                        out_stats->fetch_failed++;
                    }

                    // log fetch success
                    wxLogMessage("MeteoRewind: [API] (%ld) lat=%f lon=%f hour=%s\nResponse: %s",
                        http_code, pt.lat, pt.lon, hour_buf, http_body.c_str());
                }
                else {
                    out_stats->fetch_failed++;

                    // log fetch error
                    wxLogMessage("MeteoRewind: [API] ERROR (!) lat=%f lon=%f: %s",
                        pt.lat, pt.lon, curl_easy_strerror(res));
                }
            }
        }
    }
    
    /* Statistics */
    wxLogMessage("MeteoRewind: [NET] Fetch complete. "
                 "Total points: %d, Fetched: %d, Success: %d, Failed: %d, Skipped: %d",
                 out_stats->points_total,
                 out_stats->points_fetched,
                 out_stats->fetch_success,
                 out_stats->fetch_failed,
                 out_stats->points_skipped);
    
    /* Cleanup */
    curl_easy_cleanup(curl);
    m_is_fetching = false;
    
    /* Notify main thread */
    auto* evt = new wxCommandEvent(EVT_FETCH_COMPLETE);
    wxQueueEvent(owner, evt);
}
