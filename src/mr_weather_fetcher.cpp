#include <wx/log.h>

#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include "mr_weather_fetcher.h"
#include "mr_utils.h"
#include "mr_globals.h"

using json = nlohmann::json;

wxDEFINE_EVENT(EVT_FETCH_COMPLETE, wxCommandEvent);
wxDEFINE_EVENT(EVT_FETCH_READY, wxCommandEvent);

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

// internal struct for curl_multi in `Track` mode
struct FetchJob {
    std::string url;
    std::string http_body;
    long        http_code = 0;

    size_t segment_idx = 0;
    size_t point_idx   = 0;
    double fraction    = 0.0;

    // logging
    double lat = 0.0;
    double lon = 0.0;
    std::time_t point_date = 0;
};

MrWeatherFetcher::MrWeatherFetcher()
{
}

MrWeatherFetcher::~MrWeatherFetcher()
{
}

void MrWeatherFetcher::TryFetch(wxEvtHandler* owner, FetchRequest request)
{
    // check if fetch already in progress - if so, return - else, raise flag
    if (m_is_fetching.exchange(true)) {
        wxLogMessage("MeteoRewind: [NET] INFO: Fetch already in progress");
        return;
    }

    m_cancel_req = false;

    wxLogMessage("MeteoRewind: [NET] Starting API call...");

    std::thread(&MrWeatherFetcher::WorkerThread, this, owner, std::move(request)).detach();
}

std::string MrWeatherFetcher::BuildApiUrl(double lat, double lon, const char* hour_min, const char* hour_max)
{
    // TODO 1: add marine API
    
    char buf[512]; 
    
    std::snprintf(buf, sizeof(buf),
        "https://archive-api.open-meteo.com/v1/archive"
        "?latitude=%f&longitude=%f"
        "&start_hour=%s&end_hour=%s"
        "&hourly=temperature_2m,wind_speed_10m,wind_direction_10m,"
        "wind_gusts_10m,pressure_msl,cloud_cover,precipitation,weather_code",
        lat, lon, hour_min, hour_max);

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

void MrWeatherFetcher::WorkerThread(wxEvtHandler* owner, FetchRequest request)
{
    DataFetchStats out_stats;

    // Run fetcher in chosen mode
    switch (request.mode) {
    case FetchMode::Track:
        FetchTrackMode(owner, request, out_stats);
        break;
    case FetchMode::Meteogram:
        FetchMeteogramMode(owner, request, out_stats);
        break;
    default:
        wxLogMessage("MeteoRewind: [NET] ERROR: Unknown fetch mode");
        break;
    }

    wxLogMessage("MeteoRewind: [NET] Fetch Complete. "
                 "Total: %d, Fetched: %d, Success: %d, Failed: %d",
                 out_stats.points_total,
                 out_stats.points_fetched,
                 out_stats.fetch_success,
                 out_stats.fetch_failed);

    /* Cleanup flags and notify main thread */
    m_cancel_req = false;
    m_is_fetching = false;

    // notify main thread that fetch is complete
    auto* evt = new wxCommandEvent(EVT_FETCH_COMPLETE);
    wxQueueEvent(owner, evt);
}

void MrWeatherFetcher::FetchTrackMode(wxEvtHandler* owner, const FetchRequest& request, DataFetchStats& out_stats)
{
    // initialize curl multi handle
    CURLM* multi_handle = curl_multi_init();

    if (!multi_handle) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to initialize curl multi handle");
        return;
    }

    // initialize job pool for parallel requests
    FetchJob job_pool[FETCH_POOL_SIZE];
    int jobs_requested = 0;

    // initialize curl easy handles for parallel requests
    CURL* curl_pool[FETCH_POOL_SIZE] = {};

    for (int i = 0; i < FETCH_POOL_SIZE; i++) {
        curl_pool[i] = curl_easy_init();
        
        if (!curl_pool[i]) {
            wxLogMessage("MeteoRewind: [NET] ERROR: FetchTrackMode: failed to init handle %d", i);
            for (int j = 0; j < i; j++) {
                curl_easy_cleanup(curl_pool[j]);
            }
            curl_multi_cleanup(multi_handle);
            return;
        }

        curl_easy_setopt(curl_pool[i], CURLOPT_USERAGENT, GetUserAgent());
        curl_easy_setopt(curl_pool[i], CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl_pool[i], CURLOPT_TIMEOUT, 15L);
        curl_easy_setopt(curl_pool[i], CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl_pool[i], CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl_pool[i], CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl_pool[i], CURLOPT_PRIVATE, &job_pool[i]);
    }

    out_stats.points_total = static_cast<int>(request.points.size());

    // helper - run all requested jobs, process results, push failures to retry_queue
    std::vector<FetchPoint> retry_queue;
    auto run_batch = [&](bool allow_retry) {

        if (jobs_requested == 0) return;

        // run all jobs with curl_multi_perform until all are done
        int jobs_running = 0;
        do {
            curl_multi_perform(multi_handle, &jobs_running);
            if (jobs_running > 0) {
                curl_multi_wait(multi_handle, nullptr, 0, 1000, nullptr);
            }
        } while (jobs_running > 0);

        // process completed jobs, check for errors, parse results, notify main thread
        int msgs_left = 0;
        CURLMsg* msg;
        while ((msg = curl_multi_info_read(multi_handle, &msgs_left))) {

            if (msg->msg != CURLMSG_DONE) continue;

            // get easy handle and result code from CURLMsg
            CURL* easy = msg->easy_handle;
            CURLcode res = msg->data.result;

            // retrieve job pointer from easy handle's private data
            FetchJob* job = nullptr;
            curl_easy_getinfo(easy, CURLINFO_PRIVATE, &job);
            curl_multi_remove_handle(multi_handle, easy);

            if (!job) continue;

            out_stats.points_fetched++;

            // handle curl errors; update stats, log errors; add point to retry queue
            if (res != CURLE_OK) {
                out_stats.fetch_failed++;
                wxLogMessage("MeteoRewind: [API] ERROR: curl lat=%f lon=%f: %s", job->lat, job->lon, curl_easy_strerror(res));
                if (allow_retry) {
                    retry_queue.push_back({ job->segment_idx, job->point_idx, job->lat, job->lon, job->point_date });
                }
                continue;
            }

            curl_easy_getinfo(easy, CURLINFO_RESPONSE_CODE, &job->http_code);

            // handle HTTP errors; update stats, log errors; add point to retry queue if failed with 5xx server error
            if ((job->http_code < 200) || (job->http_code >= 300)) {
                out_stats.fetch_failed++;
                wxLogMessage("MeteoRewind: [API] ERROR: HTTP %ld for lat=%f lon=%f date=%s", job->http_code, job->lat, job->lon, TimestampToIso(job->point_date, "%Y-%m-%dT%H:%M").c_str());
                if (allow_retry && ((job->http_code >= 500) && (job->http_code <= 599))) {
                    retry_queue.push_back({ job->segment_idx, job->point_idx, job->lat, job->lon, job->point_date });
                }
                continue;
            }

            // parse api json response; update stats, log errors, add point to retry queue if parsing fails
            std::vector<WeatherData> parsed_series;
            if (!ParseApiResponse(job->http_body, parsed_series)) {
                out_stats.fetch_failed++;
                if (allow_retry) {
                    retry_queue.push_back({ job->segment_idx, job->point_idx, job->lat, job->lon, job->point_date });
                }
                continue;
            }

            // create payload to send to main thread; interpolate weather data at requested fraction; log success
            auto* payload = new FetchPayload();
            payload->segment_idx = job->segment_idx;
            payload->point_idx   = job->point_idx;
            payload->weather     = InterpolateWeatherData(parsed_series, job->fraction);

            wxLogMessage("MeteoRewind: [API] (%ld) pt=(%f, %f) date=%s frac=%.2f temp=%.1f wind=%.1f@%.0f code=%d",
                         job->http_code, job->lat, job->lon, TimestampToIso(job->point_date, "%Y-%m-%dT%H:%M").c_str(), job->fraction,
                         payload->weather->temperature_2m,
                         payload->weather->wind_speed_10m,
                         payload->weather->wind_direction_10m,
                         payload->weather->weather_code);

            out_stats.fetch_success++;

            // notify main thread via event and send payload
            auto* evt = new wxCommandEvent(EVT_FETCH_READY);
            evt->SetClientData(payload);
            wxQueueEvent(owner, evt);
        }

        jobs_requested = 0;
    };

    // helper - builds request for single point, add it to job pool, set up curl easy handle and add to multi handle
    auto request_point = [&](const FetchPoint& fp) {

        FetchJob& job = job_pool[jobs_requested];
        CURL* curl    = curl_pool[jobs_requested];

        std::time_t curr_full_hour = fp.timestamp - (fp.timestamp % HOUR_SEC);
        std::time_t next_full_hour = curr_full_hour + HOUR_SEC;

        std::string fetch_min = TimestampToIso(curr_full_hour, "%Y-%m-%dT%H:00");
        std::string fetch_max = TimestampToIso(next_full_hour, "%Y-%m-%dT%H:00");

        job.http_body.clear();

        job.url         = BuildApiUrl(fp.lat, fp.lon, fetch_min.c_str(), fetch_max.c_str());
        job.segment_idx = fp.segment_idx;
        job.point_idx   = fp.point_idx;
        job.fraction    = static_cast<double>(fp.timestamp % HOUR_SEC) / HOUR_SEC;
        job.lat         = fp.lat;
        job.lon         = fp.lon;
        job.point_date  = fp.timestamp;

        curl_easy_setopt(curl, CURLOPT_URL, job.url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &job.http_body);

        curl_multi_add_handle(multi_handle, curl);

        jobs_requested++;
    };

    /* Main loop */
    for (const auto& fp : request.points) {

        if (m_cancel_req) break;

        request_point(fp);

        if (jobs_requested >= FETCH_POOL_SIZE) {
            run_batch(true);
        }
    }
    run_batch(true);

    /* Retry loop */
    if (!retry_queue.empty()) {

        for (const auto& fp : retry_queue) {

            if (m_cancel_req) break;

            request_point(fp);

            if (jobs_requested >= FETCH_POOL_SIZE) {
                run_batch(false);
            }
        }
        run_batch(false);
    }

    /* Cleanup */
    for (int i = 0; i < FETCH_POOL_SIZE; i++) {
        curl_easy_cleanup(curl_pool[i]);
    }
    curl_multi_cleanup(multi_handle);
}

void MrWeatherFetcher::FetchMeteogramMode(wxEvtHandler* owner, const FetchRequest& request,
                                          DataFetchStats& out_stats)
{
    if (request.points.empty()) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Meteogram request has no points");
        return;
    }

    CURL* curl = curl_easy_init();
    if (!curl) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Meteogram: failed to init curl handle");
        return;
    }

    curl_easy_setopt(curl, CURLOPT_USERAGENT, GetUserAgent());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

    out_stats.points_total = 1;

    const FetchPoint& fp = request.points[0];

    // 25h window centered on the point's floor hour
    std::time_t point_full_hour = fp.timestamp - (fp.timestamp % HOUR_SEC);
    std::time_t meteogram_min   = point_full_hour - 12 * HOUR_SEC;
    std::time_t meteogram_max   = point_full_hour + 12 * HOUR_SEC;

    double fraction = static_cast<double>(fp.timestamp % HOUR_SEC) / HOUR_SEC;

    std::string fetch_min  = TimestampToIso(meteogram_min, "%Y-%m-%dT%H:00");
    std::string fetch_max  = TimestampToIso(meteogram_max, "%Y-%m-%dT%H:00");
    std::string point_date = TimestampToIso(fp.timestamp,  "%Y-%m-%dT%H:%M");

    std::string http_body;
    long        http_code = 0;

    std::string url = BuildApiUrl(fp.lat, fp.lon, fetch_min.c_str(), fetch_max.c_str());
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &http_body);

    CURLcode res = curl_easy_perform(curl);
    out_stats.points_fetched++;

    if (res != CURLE_OK) {
        out_stats.fetch_failed++;
        wxLogMessage("MeteoRewind: [API] ERROR: Meteogram lat=%f lon=%f: %s",
            fp.lat, fp.lon, curl_easy_strerror(res));
        curl_easy_cleanup(curl);
        return;
    }

    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_easy_cleanup(curl);

    if ((http_code < 200) || (http_code >= 300)) {
        out_stats.fetch_failed++;
        wxLogMessage("MeteoRewind: [API] ERROR: Meteogram HTTP %ld for lat=%f lon=%f date=%s",
            http_code, fp.lat, fp.lon, point_date.c_str());
        return;
    }

    std::vector<WeatherData> parsed_series;
    if (!ParseApiResponse(http_body, parsed_series)) {
        out_stats.fetch_failed++;
        return;
    }

    if (parsed_series.size() != 25) {
        wxLogMessage("MeteoRewind: [API] ERROR: Meteogram unexpected series size (expected 25, got %zu)",
            parsed_series.size());
        out_stats.fetch_failed++;
        return;
    }

    // extract data for interpolation (12 & 13 are the previous and next hours for the 25h window)
    const size_t idx_prev = 12;
    const size_t idx_next = 13;
    std::vector<WeatherData> data_pair = { parsed_series[idx_prev], parsed_series[idx_next] };

    auto* payload = new FetchPayload();
    payload->segment_idx = fp.segment_idx;
    payload->point_idx   = fp.point_idx;
    payload->weather     = InterpolateWeatherData(data_pair, fraction);
    payload->meteogram   = std::move(parsed_series);

    wxLogMessage("MeteoRewind: [API] (%ld) Meteogram lat=%f lon=%f date=%s frac=%.2f "
                 "temp=%.1f wind=%.1f@%.0f code=%d series=%zu",
                 http_code, fp.lat, fp.lon, point_date.c_str(), fraction,
                 payload->weather->temperature_2m,
                 payload->weather->wind_speed_10m,
                 payload->weather->wind_direction_10m,
                 payload->weather->weather_code,
                 payload->meteogram.size());

    out_stats.fetch_success++;

    auto* evt = new wxCommandEvent(EVT_FETCH_READY);
    evt->SetClientData(payload);
    wxQueueEvent(owner, evt);
}
