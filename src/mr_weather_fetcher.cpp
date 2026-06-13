#include <wx/log.h>

#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include "mr_weather_fetcher.h"
#include "mr_utils.h"
#include "mr_globals.h"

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

void MrWeatherFetcher::TryFetch(wxEvtHandler* owner, const Tracks* tracks, FetchRequest request, DataFetchStats* out_stats)
{
    // check if fetch already in progress - if so, return - else, raise flag
    if (m_is_fetching.exchange(true)) {
        wxLogMessage("MeteoRewind: [NET] INFO: Fetch already in progress");
        return;
    }

    wxLogMessage("MeteoRewind: [NET] Starting API call...");

    std::thread(&MrWeatherFetcher::WorkerThread, this, owner, tracks, request, out_stats).detach();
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
        wxLogMessage("MeteoRewind: [API] ERROR: JSON parse error: %s", e.what());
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

void MrWeatherFetcher::WorkerThread(wxEvtHandler* owner, const Tracks* tracks, FetchRequest request, DataFetchStats* out_stats)
{
    // fetch result data
    std::string http_body;
    long        http_code = 0;

    /* Initialize libcurl & set options */
    CURL* curl = curl_easy_init();

    if (!curl) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to initialize libcurl");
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

    /* ROUTE MODE - get data for all relevant points after sampling */
    if (request.mode == FetchMode::Track) {

        // iterate over all tracks -> segments -> points, keeping track of indices
        size_t t = 0;
        for (const Track& track : tracks->tracks) {
            size_t s = 0;
            for (const TrackSegment& seg : track.segments) {
                size_t p = 0;
                for (const TrackPoint& pt : seg.points) {

                    out_stats->points_total++;

                    // skip irrelevant points
                    if (!pt.is_relevant) {
                        out_stats->points_skipped++;
                        p++;
                        continue;
                    }

                    // 2h: current hour and next hour surrounding the point for interpolation
                    std::time_t curr_full_hour = pt.timestamp - (pt.timestamp % HOUR_SEC);
                    std::time_t next_full_hour = curr_full_hour + HOUR_SEC;

                    double fraction = static_cast<double>(pt.timestamp % HOUR_SEC) / HOUR_SEC;

                    std::string fetch_start = FormatTimestamp(curr_full_hour, "%Y-%m-%dT%H:00");
                    std::string fetch_end   = FormatTimestamp(next_full_hour, "%Y-%m-%dT%H:00");
                    std::string point_hour  = FormatTimestamp(pt.timestamp,   "%Y-%m-%dT%H:%M");

                    // clear response buffer and http code from previous fetch
                    http_body.clear();
                    http_code = 0;

                    // build URL and execute request
                    std::string url = BuildApiUrl(pt.lat, pt.lon, fetch_start.c_str(), fetch_end.c_str());
                    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());

                    CURLcode res = curl_easy_perform(curl);
                    out_stats->points_fetched++;

                    if (res != CURLE_OK) {
                        out_stats->fetch_failed++;
                        wxLogMessage("MeteoRewind: [API] ERROR: lat=%f lon=%f: %s",
                            pt.lat, pt.lon, curl_easy_strerror(res));
                        p++;
                        continue;
                    }

                    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

                    if (http_code < 200 || http_code >= 300) {
                        out_stats->fetch_failed++;
                        wxLogMessage("MeteoRewind: [API] ERROR: Unexpected status code (%ld) for lat=%f lon=%f hour=%s",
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

                    // build payload with interpolated `WeatherData`
                    auto* payload = new FetchResultPayload();
                    payload->track_idx   = t;
                    payload->segment_idx = s;
                    payload->point_idx   = p;
                    payload->data = std::make_unique<WeatherData>(InterpolateWeatherData(parsed_series, fraction));

                    wxLogMessage("MeteoRewind: [API] (%ld) lat=%f lon=%f hour=%s frac=%.2f "
                                 "temp=%.1f wind=%.1f@%.0f code=%d",
                                 http_code, pt.lat, pt.lon, point_hour.c_str(), fraction,
                                 payload->data->temperature_2m,
                                 payload->data->wind_speed_10m,
                                 payload->data->wind_direction_10m,
                                 payload->data->weather_code);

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
    }
    /* METEOGRAM MODE - get 25h window of data & interpolation for one given point */
    else if (request.mode == FetchMode::Meteogram) {

        out_stats->points_total = 1;

        const TrackPoint& pt = tracks
            ->tracks[request.track_idx]
            .segments[request.segment_idx]
            .points[request.point_idx];

        // 25h window centered on the point's floor hour
        std::time_t point_full_hour = pt.timestamp - (pt.timestamp % HOUR_SEC);
        std::time_t meteogram_start = point_full_hour - 12 * HOUR_SEC;
        std::time_t meteogram_end   = point_full_hour + 12 * HOUR_SEC;

        double fraction = static_cast<double>(pt.timestamp % HOUR_SEC) / HOUR_SEC;

        std::string fetch_start = FormatTimestamp(meteogram_start, "%Y-%m-%dT%H:00");
        std::string fetch_end   = FormatTimestamp(meteogram_end,   "%Y-%m-%dT%H:00");
        std::string point_hour  = FormatTimestamp(pt.timestamp,    "%Y-%m-%dT%H:%M");

        // build URL and execute request
        std::string url = BuildApiUrl(pt.lat, pt.lon, fetch_start.c_str(), fetch_end.c_str());
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());

        CURLcode res = curl_easy_perform(curl);
        out_stats->points_fetched++;

        if (res != CURLE_OK) {
            out_stats->fetch_failed++;
            wxLogMessage("MeteoRewind: [API] ERROR: Meteogram lat=%f lon=%f: %s",
                pt.lat, pt.lon, curl_easy_strerror(res));
        }
        else {
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

            if (http_code < 200 || http_code >= 300) {
                out_stats->fetch_failed++;
                wxLogMessage("MeteoRewind: [API] ERROR: Unexpected status code (%ld) for lat=%f lon=%f hour=%s",
                    http_code, pt.lat, pt.lon, point_hour.c_str());
            }
            else {
                // parse API JSON response
                std::vector<WeatherData> parsed_series;
                if (!ParseApiResponse(http_body, parsed_series)) {
                    out_stats->fetch_failed++;
                }
                else {
                    // validate response size
                    if (parsed_series.size() != 25) {
                        wxLogMessage("MeteoRewind: [API] ERROR: Meteogram unexpected series size (expected 25)");
                        out_stats->fetch_failed++;
                    }
                    else {
                        // extract data for interpolation (12 & 13 are the previous and next hours for the 25h window)
                        const size_t idx_prev = 12;
                        const size_t idx_next = 13;
                        std::vector<WeatherData> data_pair = { parsed_series[idx_prev], parsed_series[idx_next] };

                        // build payload with both meteogram and interpolated data
                        auto* payload = new FetchResultPayload();
                        payload->track_idx   = request.track_idx;
                        payload->segment_idx = request.segment_idx;
                        payload->point_idx   = request.point_idx;
                        payload->data        = std::make_unique<WeatherData>(InterpolateWeatherData(data_pair, fraction));
                        payload->meteogram   = std::move(parsed_series);

                        wxLogMessage("MeteoRewind: [API] (%ld) Meteogram lat=%f lon=%f hour=%s frac=%.2f "
                                     "temp=%.1f wind=%.1f@%.0f code=%d series=%zu",
                                     http_code, pt.lat, pt.lon, point_hour.c_str(), fraction,
                                     payload->data->temperature_2m,
                                     payload->data->wind_speed_10m,
                                     payload->data->wind_direction_10m,
                                     payload->data->weather_code,
                                     payload->meteogram.size());

                        out_stats->fetch_success++;

                        auto* evt = new wxCommandEvent(EVT_FETCH_POINT_READY);
                        evt->SetClientData(payload);
                        wxQueueEvent(owner, evt);
                    }
                }
            }
        }
    }
    else {
        wxLogMessage("MeteoRewind: [NET] ERROR: Unknown fetch mode");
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
