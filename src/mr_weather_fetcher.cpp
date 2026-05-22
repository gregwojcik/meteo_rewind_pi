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

void MrWeatherFetcher::TryFetch(wxEvtHandler* owner, const Tracks* tracks, ApiFetchStats* out_stats, FetchMode mode)
{
    // check if fetch already in progress - if so, return - else, raise flag
    if (m_is_fetching.exchange(true)) {
        wxLogMessage("MeteoRewind: [NET] Fetch already in progress.");
        return;
    }

    wxLogMessage("MeteoRewind: [NET] Starting API call...");

    std::thread(&MrWeatherFetcher::WorkerThread, this, owner, tracks, out_stats, mode).detach();
}

std::string MrWeatherFetcher::BuildApiUrl(double lat, double lon, const char* start_hour, const char* end_hour)
{
    // TODO 1: add marine API
    
    char buf[512]; 
    
    std::snprintf(buf, sizeof(buf),
        "https://archive-api.open-meteo.com/v1/archive"
        "?latitude=%f&longitude=%f"
        "&start_hour=%s&end_hour=%s"
        "&hourly=temperature_2m,wind_speed_10m,wind_direction_10m,"
        "wind_gusts_10m,pressure_msl,cloud_cover,precipitation,weather_code",
        lat, lon, start_hour, end_hour);

    return std::string(buf);
}

bool MrWeatherFetcher::ParseApiResponse(const std::string& res_json, std::vector<WeatherData>& out_series)
{
    try {
        json parsed = json::parse(res_json);
        const json& hourly = parsed.at("hourly");

        // extract weather data vectors from JSON
        auto temperatures    = GetParsedVectorDouble(hourly, "temperature_2m");
        auto pressures       = GetParsedVectorDouble(hourly, "pressure_msl");
        auto cloud_covers    = GetParsedVectorDouble(hourly, "cloud_cover");
        auto precipitations  = GetParsedVectorDouble(hourly, "precipitation");
        auto wind_speeds     = GetParsedVectorDouble(hourly, "wind_speed_10m");
        auto wind_directions = GetParsedVectorDouble(hourly, "wind_direction_10m");
        auto wind_gusts      = GetParsedVectorDouble(hourly, "wind_gusts_10m");
        auto weather_codes   = GetParsedVectorInt(hourly, "weather_code");

        // write vectors data into WeatherData series
        size_t count = temperatures.size();
        out_series.resize(count);

        for (size_t i = 0; i < count; i++) {
            WeatherData& wd = out_series[i];
            wd.temperature_2m     = temperatures[i];
            wd.pressure_msl       = pressures[i];
            wd.cloud_cover        = cloud_covers[i];
            wd.precipitation      = precipitations[i];
            wd.wind_speed_10m     = wind_speeds[i];
            wd.wind_direction_10m = wind_directions[i];
            wd.wind_gusts_10m     = wind_gusts[i];
            wd.weather_code       = weather_codes[i];
        }

        return true;
    }
    catch (const json::exception& e) {
        wxLogMessage("MeteoRewind: [API] JSON parse error: %s", e.what());
        return false;
    }
}

WeatherData MrWeatherFetcher::InterpolateWeatherData(const std::vector<WeatherData>& in_series, double fraction)
{
    WeatherData out_data;
    const WeatherData& a = in_series.at(0);
    const WeatherData& b = in_series.at(1);

    // scalar parameters — linear interpolation
    out_data.temperature_2m = InterpolateLinear(a.temperature_2m, b.temperature_2m, fraction);
    out_data.pressure_msl   = InterpolateLinear(a.pressure_msl,   b.pressure_msl,   fraction);
    out_data.cloud_cover    = InterpolateLinear(a.cloud_cover,    b.cloud_cover,    fraction);
    out_data.precipitation  = InterpolateLinear(a.precipitation,  b.precipitation,  fraction);
    out_data.wind_gusts_10m = InterpolateLinear(a.wind_gusts_10m, b.wind_gusts_10m, fraction);
    out_data.wave_period    = InterpolateLinear(a.wave_period,    b.wave_period,    fraction);

    // discrete parameters — nearest neighbor
    out_data.weather_code = InterpolateNearest(a.weather_code, b.weather_code, fraction);

    // vector parameters — U/V decomposition for pairs (value, direction)
    auto [wind_speed, wind_dir] = InterpolateVector(a.wind_speed_10m, a.wind_direction_10m,
                                                    b.wind_speed_10m, b.wind_direction_10m,
                                                    fraction);
    out_data.wind_speed_10m     = wind_speed;
    out_data.wind_direction_10m = wind_dir;

    return out_data;
}

void MrWeatherFetcher::WorkerThread(wxEvtHandler* owner, const Tracks* tracks, ApiFetchStats* out_stats, FetchMode mode)
{
    /* Check if fetch mode is valid */
    if (mode != FetchMode::Interpolated && mode != FetchMode::Meteogram) {
        wxLogMessage("MeteoRewind: [API] ERROR (!) unknown fetch mode");
        m_is_fetching = false;
        return;
    }

    // fetch result data
    std::string http_body;
    long        http_code = 0;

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

                if (mode == FetchMode::Interpolated && !pt.is_relevant) {
                    out_stats->points_skipped++;
                    p++;
                    continue;
                }

                std::string point_hour = FormatTimestamp(pt.timestamp, "%Y-%m-%dT%H:%M");
                std::string fetch_start_hour, fetch_end_hour;

                // fraction is filled in 'Interpolated' mode
                double fraction = 0.0;

                if (mode == FetchMode::Interpolated) {
                    // 2h: current hour and next hour surrounding the point for interpolation
                    std::time_t curr_hour_full = pt.timestamp - (pt.timestamp % HOUR_SEC);
                    std::time_t next_hour_full = curr_hour_full + HOUR_SEC;

                    fraction = static_cast<double>(pt.timestamp % HOUR_SEC) / HOUR_SEC;

                    fetch_start_hour = FormatTimestamp(curr_hour_full, "%Y-%m-%dT%H:00");
                    fetch_end_hour   = FormatTimestamp(next_hour_full, "%Y-%m-%dT%H:00");
                }
                else if (mode == FetchMode::Meteogram) {
                    // 24h: full day from 00:00 to 23:00 for charts
                    std::time_t curr_day = pt.timestamp;
                    std::time_t next_day = curr_day + DAY_SEC;

                    fetch_start_hour = FormatTimestamp(curr_day, "%Y-%m-%dT00:00");
                    fetch_end_hour   = FormatTimestamp(next_day, "%Y-%m-%dT00:00");
                }

                // clear response buffer and http code from previous fetch
                http_body.clear();
                http_code = 0;

                // build URL for current point
                std::string url = BuildApiUrl(pt.lat, pt.lon, fetch_start_hour.c_str(), fetch_end_hour.c_str());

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
                        http_code, pt.lat, pt.lon, point_hour.c_str());
                    p++;
                    continue;
                }

                // parse API JSON response into weather data series
                std::vector<WeatherData> parsed_series;
                if (!ParseApiResponse(http_body, parsed_series)) {
                    out_stats->fetch_failed++;
                    p++;
                    continue;
                }

                // build payload based on fetch mode
                auto* payload = new FetchResultPayload();
                payload->track_idx   = t;
                payload->segment_idx = s;
                payload->point_idx   = p;

                if (mode == FetchMode::Interpolated) {
                    auto weather_data = std::make_unique<WeatherData>(InterpolateWeatherData(parsed_series, fraction));
                    payload->data     = std::move(weather_data);

                    wxLogMessage("MeteoRewind: [API] (%ld) lat=%f lon=%f hour=%s frac=%.2f "
                                 "temp=%.1f wind=%.1f@%.0f code=%d",
                                 http_code, pt.lat, pt.lon, point_hour.c_str(), fraction,
                                 payload->data->temperature_2m,
                                 payload->data->wind_speed_10m,
                                 payload->data->wind_direction_10m,
                                 payload->data->weather_code);
                }
                else if (mode == FetchMode::Meteogram) {
                    payload->meteogram = std::move(parsed_series);

                    wxLogMessage("MeteoRewind: [API] (%ld) lat=%f lon=%f hour=%s meteogram fetched (size: %zu)",
                                 http_code, pt.lat, pt.lon, point_hour.c_str(),
                                 payload->meteogram.size());
                }

                out_stats->fetch_success++;

                // send parsed data to main thread for safe write into `m_tracks`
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
