#include <wx/log.h>

#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include "mr_weather_fetcher.h"
#include "mr_utils.h"

using json = nlohmann::json;

wxDEFINE_EVENT(EVT_FETCH_COMPLETE, wxCommandEvent);
wxDEFINE_EVENT(EVT_FETCH_POINT_READY, wxCommandEvent);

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

std::string MrWeatherFetcher::BuildApiUrl(double lat, double lon, const char* hour_str)
{
    // TODO 1: add marine API
    // TODO 2: change function to build URL's for different time periods (1 day, 2 hours)
    
    char buf[512]; 
    
    std::snprintf(buf, sizeof(buf),
        "https://archive-api.open-meteo.com/v1/archive"
        "?latitude=%f&longitude=%f"
        "&start_hour=%s&end_hour=%s"
        "&hourly=temperature_2m,wind_speed_10m,wind_direction_10m,"
        "wind_gusts_10m,pressure_msl,cloud_cover,precipitation,weather_code",
        lat, lon, hour_str, hour_str);

    return std::string(buf);
}

bool MrWeatherFetcher::ParseApiResponse(const std::string& res_json, WeatherData& out_data)
{
    // TODO: rework GetWeatherDouble/Int to handle more than one data in arrays.
    // Should return vector of values for future time-based interpolation (2h) or charts (24h).
    
    try {
        json parsed_json = json::parse(res_json);

        // extract hourly field from OpenMeteo json response
        const json& hourly = parsed_json.at("hourly");

        // extract weather data from hourly field
        out_data.temperature_2m     = GetWeatherDouble(hourly, "temperature_2m");
        out_data.wind_speed_10m     = GetWeatherDouble(hourly, "wind_speed_10m");
        out_data.wind_direction_10m = GetWeatherDouble(hourly, "wind_direction_10m");
        out_data.wind_gusts_10m     = GetWeatherDouble(hourly, "wind_gusts_10m");
        out_data.pressure_msl       = GetWeatherDouble(hourly, "pressure_msl");
        out_data.cloud_cover        = GetWeatherDouble(hourly, "cloud_cover");
        out_data.precipitation      = GetWeatherDouble(hourly, "precipitation");
        out_data.weather_code       = GetWeatherInt(hourly, "weather_code");

        return true;
    }
    catch (const json::exception& e) {
        wxLogMessage("MeteoRewind: [API] JSON parse error: %s", e.what());
        return false;
    }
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

    /* Iterate over all tracks -> segments -> points, keeping track of indices */
    size_t t = 0;
    for (const Track& track : tracks->tracks) {
        size_t s = 0;
        for (const TrackSegment& seg : track.segments) {
            size_t p = 0;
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

                // clear response buffer and http code from previous fetch
                http_body.clear();
                http_code = 0;

                // build URL for current point
                std::string url = BuildApiUrl(pt.lat, pt.lon, hour_buf);

                // execute request
                curl_easy_setopt(curl, CURLOPT_URL, url.c_str());

                CURLcode res = curl_easy_perform(curl);
                out_stats->points_fetched++;

                if (res != CURLE_OK) {
                    out_stats->fetch_failed++;
                    wxLogMessage("MeteoRewind: [API] ERROR (!) lat=%f lon=%f: %s",
                        pt.lat, pt.lon, curl_easy_strerror(res));
                    p++;
                    continue;
                }

                curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

                if (http_code < 200 || http_code >= 300) {
                    out_stats->fetch_failed++;
                    wxLogMessage("MeteoRewind: [API] Unexpected status code (%ld) for lat=%f lon=%f hour=%s",
                        http_code, pt.lat, pt.lon, hour_buf);
                    p++;
                    continue;
                }

                // parse API json response and fill `out_data` pointer with `WeatherData`
                auto out_data = std::make_unique<WeatherData>();
                if (!ParseApiResponse(http_body, *out_data)) {
                    out_stats->fetch_failed++;
                    p++;
                    continue;
                }

                out_stats->fetch_success++;
                
                wxLogMessage("MeteoRewind: [API] (%ld) lat=%f lon=%f hour=%s "
                             "temp=%.1f wind=%.1f@%.0f code=%d",
                             http_code, pt.lat, pt.lon, hour_buf,
                             out_data->temperature_2m,
                             out_data->wind_speed_10m,
                             out_data->wind_direction_10m,
                             out_data->weather_code);

                // send parsed data to main thread for safe write into `m_tracks`
                auto* payload = new FetchResultPayload{t, s, p, std::move(out_data)};
                auto* evt = new wxCommandEvent(EVT_FETCH_POINT_READY);
                evt->SetClientData(payload);
                wxQueueEvent(owner, evt);
                
                p++;
            }
            s++;
        }
        t++;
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
