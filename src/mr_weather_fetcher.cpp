#include <wx/log.h>

#include <algorithm>
#include <nlohmann/json.hpp>

#include "mr_weather_fetcher.h"
#include "mr_utils.h"
#include "mr_globals.h"

wxDEFINE_EVENT(EVT_FETCH_READY, wxThreadEvent);
wxDEFINE_EVENT(EVT_FETCH_COMPLETE, wxThreadEvent);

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

// aborts an active curl transfer after cancellation or shutdown is requested
static int ProgressCallback(void* clientp, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    const auto* cancel_req = static_cast<const std::atomic<bool>*>(clientp);

    if (cancel_req && cancel_req->load()) {
        return 1;
    }

    return 0;
}

// internal state for one point processed by curl_multi in `Track` mode
struct MrWeatherFetcher::FetchJob {

    FetchPoint  fetch_pt;

    ApiSource   api_source = ApiSource::Any;

    std::vector<ApiSource> sources;
    size_t      source_idx = 0;
    int         fetch_ok   = 0;

    std::string url;

    std::string http_body;
    long        http_code = 0;

    double      fraction = 0.0;

    WeatherData weather;
};

MrWeatherFetcher::MrWeatherFetcher()
{
}

MrWeatherFetcher::~MrWeatherFetcher()
{
    Shutdown();
}

bool MrWeatherFetcher::TryFetch(wxEvtHandler* owner, FetchRequest request)
{
    if ((!owner) || (m_shutdown_req)) return false;

    // checks if a fetch is already in progress; if not, claims the fetch slot
    if (m_is_fetching.exchange(true)) {
        wxLogMessage("MeteoRewind: [NET] INFO: Fetch already in progress");
        return false;
    }

    // joins previous worker thread before starting new
    if (m_worker.joinable()) {
        m_worker.join();
    }

    m_cancel_req = false;

    wxLogMessage("MeteoRewind: [NET] Starting API call...");

    try {
        m_worker = std::thread(&MrWeatherFetcher::WorkerThread, this, owner, std::move(request));
    }
    catch (const std::exception& e) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to start worker thread: %s", e.what());
        m_is_fetching = false;
        return false;
    }

    return true;
}

void MrWeatherFetcher::FinishFetch()
{
    m_cancel_req = false;
    m_is_fetching = false;
}

void MrWeatherFetcher::Shutdown()
{
    if (m_shutdown_req.exchange(true)) return;

    m_cancel_req = true;

    if (m_worker.joinable()) {
        m_worker.join();
    }

    m_is_fetching = false;
    m_cancel_req = false;
    m_shutdown_req = false;
}

void MrWeatherFetcher::WorkerThread(wxEvtHandler* owner, FetchRequest request)
{
    DataFetchStats out_stats;
    FetchError error = FetchError::OK;

    bool err_internal = false;

    // run fetcher in chosen mode
    try {
        switch (request.mode) {

            case FetchMode::Track:
                FetchTrackMode(owner, request, out_stats);
                break;

            case FetchMode::Meteogram:
                FetchMeteogramMode(owner, request, out_stats);
                break;

            default:
                wxLogMessage("MeteoRewind: [NET] ERROR: Unknown fetch mode");
                err_internal = true;
                break;
        }
    }
    catch (const std::exception& e) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Unhandled worker exception: %s", e.what());
        err_internal = true;
    }

    wxLogMessage("MeteoRewind: [NET] Fetch Complete. "
                 "Total: %d, Success: %d, Partial: %d, Failed: %d (curl: %d, http: %d, parse: %d, multi: %d)",
                 out_stats.pt_total,
                 out_stats.fetch_success,
                 out_stats.fetch_partial,
                 out_stats.fetch_failed,
                 out_stats.f_curl,
                 out_stats.f_http,
                 out_stats.f_parse,
                 static_cast<int>(out_stats.f_multi));

    const bool all_points_failed = (out_stats.fetch_failed > 0)
                                   && (out_stats.fetch_success == 0)
                                   && (out_stats.fetch_partial == 0);

    const bool all_connection_errors = all_points_failed
                                       && (out_stats.f_curl > 0)
                                       && (out_stats.f_http == 0)
                                       && (out_stats.f_parse == 0)
                                       && (!out_stats.f_multi);

    const bool some_points_failed = (out_stats.fetch_failed > 0)
                                    || (out_stats.fetch_partial > 0);

    // determine overall error status based on results and cancel flag
    if (err_internal || out_stats.f_multi) {
        error = FetchError::ERR_INTERNAL;
    }
    else if (m_cancel_req) {
        error = FetchError::ERR_CANCELLED;
    }
    else if (all_points_failed) {
        error = all_connection_errors
            ? FetchError::ERR_CONNECTION
            : FetchError::ERR_ALL_FAILED;
    }
    else if (some_points_failed) {
        error = FetchError::ERR_PARTIAL_FETCH;
    }
    else {
        error = FetchError::OK;
    }

    if (m_shutdown_req) return;

    try {
        auto evt = std::make_unique<wxThreadEvent>(EVT_FETCH_COMPLETE);
        evt->SetPayload(FetchResult{ request.mode, error, out_stats });
        wxQueueEvent(owner, evt.release());
    }
    catch (const std::exception& e) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to queue completion event: %s", e.what());
        m_cancel_req = false;
        m_is_fetching = false;
    }
}

void MrWeatherFetcher::FetchTrackMode(wxEvtHandler* owner, const FetchRequest& request, DataFetchStats& out_stats)
{
    out_stats.pt_total = static_cast<int>(request.points.size());

    if (request.sources.empty()) {
        out_stats.fetch_failed = out_stats.pt_total;
        wxLogMessage("MeteoRewind: [NET] ERROR: No API selected for fetch");
        return;
    }

    /* Curl Setup */

    // initialize curl multi handle
    CURLM* multi = curl_multi_init();

    if (!multi) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to initialize curl multi handle");
        out_stats.fetch_failed = out_stats.pt_total;
        out_stats.f_multi = true;
        return;
    }

    // initialize job pool
    FetchJob job_pool[FETCH_POOL_SIZE];

    // initialize curl easy handles
    CURL* curl_pool[FETCH_POOL_SIZE] = {};

    for (int i = 0; i < FETCH_POOL_SIZE; i++) {
        curl_pool[i] = curl_easy_init();
        
        if (!curl_pool[i]) {
            wxLogMessage("MeteoRewind: [NET] ERROR: FetchTrackMode: failed to init handle %d", i);
            out_stats.fetch_failed = out_stats.pt_total;
            out_stats.f_curl++;

            for (int j = 0; j < i; j++) {
                curl_easy_cleanup(curl_pool[j]);
            }
            curl_multi_cleanup(multi);
            return;
        }

        curl_easy_setopt(curl_pool[i], CURLOPT_USERAGENT, GetUserAgent());
        curl_easy_setopt(curl_pool[i], CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl_pool[i], CURLOPT_TIMEOUT, 15L);
        curl_easy_setopt(curl_pool[i], CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl_pool[i], CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl_pool[i], CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl_pool[i], CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl_pool[i], CURLOPT_XFERINFOFUNCTION, ProgressCallback);
        curl_easy_setopt(curl_pool[i], CURLOPT_XFERINFODATA, &m_cancel_req);
        curl_easy_setopt(curl_pool[i], CURLOPT_PRIVATE, &job_pool[i]);
    }

    /* Main Loop */

    size_t curr_pt = 0;
    while (curr_pt < request.points.size()) {

        if ((m_cancel_req) || (out_stats.f_multi)) break; // break before creating the next batch

        const size_t batch_size = (std::min)(static_cast<size_t>(FETCH_POOL_SIZE), request.points.size() - curr_pt);
        int jobs_active = 0;
        int jobs_running = 0;

        // batch creation
        for (size_t i = 0; i < batch_size; i++) {

            if (m_cancel_req) break; // break before starting the next job

            const FetchPoint& fp = request.points[curr_pt + i];
            FetchJob& job = job_pool[i];
            CURL* curl = curl_pool[i];

            job          = FetchJob();
            job.sources  = request.sources;
            job.fraction = static_cast<double>(fp.timestamp % HOUR_SEC) / HOUR_SEC;
            job.fetch_pt = fp;

            const bool start_ok = StartTrackTransfer(multi, curl, job, job.sources[job.source_idx], out_stats);

            if (start_ok) {
                jobs_active++;
            }
            else {
                wxLogMessage("MeteoRewind: [NET] ERROR: Failed to start transfer for point %zu", curr_pt + i);
                if (out_stats.f_multi) {
                    break;
                }

                out_stats.fetch_failed++;
            }

        }

        if ((m_cancel_req) || (out_stats.f_multi)) break; // break before running the batch

        // run batch
        CURLMcode multi_res = curl_multi_perform(multi, &jobs_running);
        if (!CheckMultiResult(multi_res, "curl_multi_perform", out_stats)) {
            break;
        }

        // wait for jobs to finish
        while (jobs_active > 0) {

            if ((m_cancel_req) || (out_stats.f_multi)) break; // break before waiting for the next job

            if (jobs_running > 0) {
                multi_res = curl_multi_wait(multi, nullptr, 0, 100, nullptr);
                if (!CheckMultiResult(multi_res, "curl_multi_wait", out_stats)) {
                    break;
                }

                multi_res = curl_multi_perform(multi, &jobs_running);
                if (!CheckMultiResult(multi_res, "curl_multi_perform", out_stats)) {
                    break;
                }
            }

            if (m_cancel_req) break; // break before processing completed jobs

            int msgs_left = 0;
            CURLMsg* msg = nullptr;

            // process completed jobs
            while ((msg = curl_multi_info_read(multi, &msgs_left))) {

                if (msg->msg != CURLMSG_DONE) continue;

                // get completed easy handle and read its result
                CURL* easy = msg->easy_handle;
                CURLcode res = msg->data.result;

                FetchJob* job_ptr = nullptr;
                curl_easy_getinfo(easy, CURLINFO_PRIVATE, &job_ptr);

                multi_res = curl_multi_remove_handle(multi, easy);
                if (!CheckMultiResult(multi_res, "curl_multi_remove_handle", out_stats)) {
                    break;
                }

                if (!job_ptr) {
                    jobs_active--;
                    continue;
                }

                FetchJob& job = *job_ptr;

                // process the completed response; count the API only when validation succeeds
                if (ProcessTrackResponse(easy, res, job, out_stats)) {
                    job.fetch_ok++;
                }

                if (m_cancel_req) break; // break before next source

                job.source_idx++;

                const bool has_next_source = job.source_idx < job.sources.size();

                // run job with next source on the same easy handle
                if (has_next_source) {
                    const ApiSource next_source = job.sources[job.source_idx];

                    const bool start_ok = StartTrackTransfer(multi, easy, job, next_source, out_stats);

                    if (start_ok) {
                        multi_res = curl_multi_perform(multi, &jobs_running);
                        if (!CheckMultiResult(multi_res, "curl_multi_perform", out_stats)) {
                            break;
                        }

                        continue;
                    }
                }

                jobs_active--;

                // determine result of the job for all API sources
                if (job.fetch_ok == static_cast<int>(job.sources.size())) {
                    out_stats.fetch_success++;
                }
                else if (job.fetch_ok > 0) {
                    out_stats.fetch_partial++;
                }
                else {
                    out_stats.fetch_failed++;
                    continue;
                }

                if ((m_cancel_req) || (m_shutdown_req)) break; // break before sending the event

                FetchPayload payload;
                payload.index       = job.fetch_pt.index;
                payload.weather     = job.weather;
                payload.is_weather_complete = job.fetch_ok == static_cast<int>(job.sources.size());

                // send event with payload to main thread
                auto evt = std::make_unique<wxThreadEvent>(EVT_FETCH_READY);
                evt->SetPayload(payload);
                wxQueueEvent(owner, evt.release());
            }
        }

        curr_pt += batch_size;
    }

    /* Cleanup */

    // remove easy handles from multi
    for (int i = 0; i < FETCH_POOL_SIZE; i++) {
        curl_multi_remove_handle(multi, curl_pool[i]);
    }

    // cleanup easy handles
    for (int i = 0; i < FETCH_POOL_SIZE; i++) {
        curl_easy_cleanup(curl_pool[i]);
    }

    // cleanup multi handle
    curl_multi_cleanup(multi);
}

void MrWeatherFetcher::FetchMeteogramMode(wxEvtHandler* owner, const FetchRequest& request, DataFetchStats& out_stats)
{
    out_stats.pt_total = 1;

    if (request.points.size() != 1) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Meteogram request requires exactly one point");
        out_stats.fetch_failed++;
        return;
    }

    if (request.sources.empty()) {
        wxLogMessage("MeteoRewind: [NET] ERROR: No API selected for meteogram fetch");
        out_stats.fetch_failed++;
        return;
    }

    CURL* curl = curl_easy_init();
    if (!curl) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Meteogram: failed to init curl handle");
        out_stats.fetch_failed++;
        out_stats.f_curl++;
        return;
    }

    curl_easy_setopt(curl, CURLOPT_USERAGENT, GetUserAgent());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, ProgressCallback);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &m_cancel_req);

    const FetchPoint& fp = request.points[0];

    // 25h window centered on the point's floor hour
    std::time_t point_full_hour = fp.timestamp - (fp.timestamp % HOUR_SEC);
    std::time_t meteogram_min   = point_full_hour - 12 * HOUR_SEC;
    std::time_t meteogram_max   = point_full_hour + 12 * HOUR_SEC;

    std::string fetch_min  = TimestampToIso(meteogram_min, "%Y-%m-%dT%H:00");
    std::string fetch_max  = TimestampToIso(meteogram_max, "%Y-%m-%dT%H:00");
    std::string point_date = TimestampToIso(fp.timestamp,  "%Y-%m-%dT%H:%M");

    std::vector<WeatherData> merged_series;

    int ok_count = 0;
    long last_http_code = 0;

    // fetch and merge data returned by each selected API
    for (const auto& source : request.sources) {

        if (m_cancel_req) break; // break before starting the next API

        std::string http_body;
        long        http_code = 0;
        const std::string url = BuildApiUrl(source, fp.lat, fp.lon, fetch_min.c_str(), fetch_max.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &http_body);

        const CURLcode res = curl_easy_perform(curl);

        if ((res == CURLE_ABORTED_BY_CALLBACK) && (m_cancel_req)) break;

        if (res != CURLE_OK) {
            wxLogMessage("MeteoRewind: [API] ERROR: %s", curl_easy_strerror(res));
            out_stats.f_curl++;
            continue;
        }

        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
        last_http_code = http_code;

        if ((http_code < 200) || (http_code >= 300)) {
            wxLogMessage("MeteoRewind: [API] ERROR: HTTP %ld", http_code);
            out_stats.f_http++;
            continue;
        }

        std::vector<WeatherData> parsed_series;
        if (!ParseApiResponse(source, http_body, parsed_series)) {
            wxLogMessage("MeteoRewind: [API] ERROR: Failed to parse API response");
            out_stats.f_parse++;
            continue;
        }

        if (parsed_series.size() != 25) {
            wxLogMessage("MeteoRewind: [API] ERROR: Meteogram unexpected series size: %zu / exp. 25", parsed_series.size());
            out_stats.f_parse++;
            continue;
        }

        if (merged_series.empty()) {
            merged_series.resize(parsed_series.size());
        }

        for (size_t i = 0; i < parsed_series.size(); i++) {
            MergeWeatherData(source, parsed_series[i], merged_series[i]);
        }

        ok_count++;
    }

    // cleanup curl easy
    curl_easy_cleanup(curl);

    if (m_cancel_req) return; // break before sending the event

    // determine result of fetch for all API sources
    if (ok_count == static_cast<int>(request.sources.size())) {
        out_stats.fetch_success++;
    }
    else if (ok_count > 0) {
        out_stats.fetch_partial++;
    }
    else {
        out_stats.fetch_failed++;
        return;
    }

    if (m_shutdown_req) return;

    FetchPayload payload;
    payload.index       = fp.index;
    payload.meteogram   = std::move(merged_series);
    payload.is_meteogram_complete = ok_count == static_cast<int>(request.sources.size());

    // send event with payload to main thread
    auto evt = std::make_unique<wxThreadEvent>(EVT_FETCH_READY);
    evt->SetPayload(payload);
    wxQueueEvent(owner, evt.release());
}

std::string MrWeatherFetcher::BuildApiUrl(ApiSource source, double lat, double lon, const char* hour_min, const char* hour_max)
{
    char buf[1024];

    switch (source) {
        case ApiSource::Basic:
            std::snprintf(buf, sizeof(buf),
                "https://archive-api.open-meteo.com/v1/archive"
                "?latitude=%f&longitude=%f"
                "&start_hour=%s&end_hour=%s"
                "&hourly=wind_speed_10m,rain,snowfall,temperature_2m,weather_code,"
                "pressure_msl,cloud_cover,wind_direction_10m,wind_gusts_10m,is_day"
                "&temperature_unit=celsius"
                "&wind_speed_unit=kmh"
                "&precipitation_unit=mm"
                "&timezone=GMT"
                "&cell_selection=sea"
                "&models=best_match",
                lat, lon, hour_min, hour_max);

            return std::string(buf);

        case ApiSource::Marine:
            std::snprintf(buf, sizeof(buf),
                "https://marine-api.open-meteo.com/v1/marine"
                "?latitude=%f&longitude=%f"
                "&start_hour=%s&end_hour=%s"
                "&hourly=wave_height,wind_wave_height,swell_wave_height,"
                "swell_wave_direction,wind_wave_direction,wave_direction,wave_period,"
                "sea_surface_temperature,ocean_current_velocity,ocean_current_direction,"
                "wind_wave_period,swell_wave_period,sea_level_height_msl"
                "&length_unit=metric"
                "&wind_speed_unit=kmh"
                "&timezone=GMT"
                "&cell_selection=sea"
                "&models=best_match",
                lat, lon, hour_min, hour_max);

            return std::string(buf);

        default:
            return {};
    }
}

bool MrWeatherFetcher::ParseApiResponse(ApiSource source, const std::string& res_json, std::vector<WeatherData>& out_series)
{
    try {
        nlohmann::json parsed = nlohmann::json::parse(res_json);
        const nlohmann::json& hourly = parsed.at("hourly");

        switch (source) {
            case ApiSource::Basic:
            {
                // parse basic API fields; verify equal series lengths before creating WeatherData values
                auto temperatures    = GetParsedVectorDouble(hourly, "temperature_2m");
                auto pressures       = GetParsedVectorDouble(hourly, "pressure_msl");
                auto cloud_covers    = GetParsedVectorDouble(hourly, "cloud_cover");
                auto rains           = GetParsedVectorDouble(hourly, "rain");
                auto snowfalls       = GetParsedVectorDouble(hourly, "snowfall");
                auto wind_speeds     = GetParsedVectorDouble(hourly, "wind_speed_10m");
                auto wind_directions = GetParsedVectorDouble(hourly, "wind_direction_10m");
                auto wind_gusts      = GetParsedVectorDouble(hourly, "wind_gusts_10m");
                auto weather_codes   = GetParsedVectorInt(hourly, "weather_code");
                auto is_days         = GetParsedVectorInt(hourly, "is_day");

                const size_t count = temperatures.size();

                if ((pressures.size() != count)
                    || (cloud_covers.size() != count)
                    || (rains.size() != count)
                    || (snowfalls.size() != count)
                    || (wind_speeds.size() != count)
                    || (wind_directions.size() != count)
                    || (wind_gusts.size() != count)
                    || (weather_codes.size() != count)
                    || (is_days.size() != count)) {
                    wxLogMessage("MeteoRewind: [API] ERROR: Basic API returned inconsistent series sizes");
                    return false;
                }

                out_series.resize(count);

                // write validated vectors into the output series
                for (size_t i = 0; i < count; i++) {
                    WeatherData& wd = out_series[i];
                    wd.temperature_2m     = temperatures[i];
                    wd.pressure_msl       = pressures[i];
                    wd.cloud_cover        = cloud_covers[i];
                    wd.rain               = rains[i];
                    wd.snowfall           = snowfalls[i];
                    wd.wind_speed_10m     = wind_speeds[i];
                    wd.wind_direction_10m = wind_directions[i];
                    wd.wind_gusts_10m     = wind_gusts[i];
                    wd.weather_code       = weather_codes[i];
                    wd.is_day             = is_days[i];
                }

                return true;
            }

            case ApiSource::Marine:
            {
                // parse marine API fields; verify equal series lengths before creating WeatherData values
                auto wave_heights             = GetParsedVectorDouble(hourly, "wave_height");
                auto wave_directions          = GetParsedVectorDouble(hourly, "wave_direction");
                auto wave_periods             = GetParsedVectorDouble(hourly, "wave_period");
                auto wind_wave_heights        = GetParsedVectorDouble(hourly, "wind_wave_height");
                auto wind_wave_directions     = GetParsedVectorDouble(hourly, "wind_wave_direction");
                auto wind_wave_periods        = GetParsedVectorDouble(hourly, "wind_wave_period");
                auto swell_wave_heights       = GetParsedVectorDouble(hourly, "swell_wave_height");
                auto swell_wave_directions    = GetParsedVectorDouble(hourly, "swell_wave_direction");
                auto swell_wave_periods       = GetParsedVectorDouble(hourly, "swell_wave_period");
                auto sea_surface_temperatures = GetParsedVectorDouble(hourly, "sea_surface_temperature");
                auto sea_level_heights        = GetParsedVectorDouble(hourly, "sea_level_height_msl");
                auto ocean_current_velocities = GetParsedVectorDouble(hourly, "ocean_current_velocity");
                auto ocean_current_directions = GetParsedVectorDouble(hourly, "ocean_current_direction");

                const size_t count = wave_heights.size();

                if ((wave_directions.size() != count)
                    || (wave_periods.size() != count)
                    || (wind_wave_heights.size() != count)
                    || (wind_wave_directions.size() != count)
                    || (wind_wave_periods.size() != count)
                    || (swell_wave_heights.size() != count)
                    || (swell_wave_directions.size() != count)
                    || (swell_wave_periods.size() != count)
                    || (sea_surface_temperatures.size() != count)
                    || (sea_level_heights.size() != count)
                    || (ocean_current_velocities.size() != count)
                    || (ocean_current_directions.size() != count)) {
                    wxLogMessage("MeteoRewind: [API] ERROR: Marine API returned inconsistent series sizes");
                    return false;
                }

                out_series.resize(count);

                // write validated vectors into the output series
                for (size_t i = 0; i < count; i++) {
                    WeatherData& wd = out_series[i];
                    wd.wave_height             = wave_heights[i];
                    wd.wave_direction          = wave_directions[i];
                    wd.wave_period             = wave_periods[i];
                    wd.wind_wave_height        = wind_wave_heights[i];
                    wd.wind_wave_direction     = wind_wave_directions[i];
                    wd.wind_wave_period        = wind_wave_periods[i];
                    wd.swell_wave_height       = swell_wave_heights[i];
                    wd.swell_wave_direction    = swell_wave_directions[i];
                    wd.swell_wave_period       = swell_wave_periods[i];
                    wd.sea_surface_temperature = sea_surface_temperatures[i];
                    wd.sea_level_height_msl    = sea_level_heights[i];
                    wd.ocean_current_velocity  = ocean_current_velocities[i];
                    wd.ocean_current_direction = ocean_current_directions[i];
                }

                return true;
            }

            default:
                return false;
        }
    }
    catch (const nlohmann::json::exception& e) {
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
    out_data.temperature_2m          = InterpolateLinear(a.temperature_2m,          b.temperature_2m,          fraction);
    out_data.pressure_msl            = InterpolateLinear(a.pressure_msl,            b.pressure_msl,            fraction);
    out_data.cloud_cover             = InterpolateLinear(a.cloud_cover,             b.cloud_cover,             fraction);
    out_data.rain                    = InterpolateLinear(a.rain,                    b.rain,                    fraction);
    out_data.snowfall                = InterpolateLinear(a.snowfall,                b.snowfall,                fraction);
    out_data.wind_gusts_10m          = InterpolateLinear(a.wind_gusts_10m,          b.wind_gusts_10m,          fraction);
    out_data.wave_period             = InterpolateLinear(a.wave_period,             b.wave_period,             fraction);
    out_data.wind_wave_period        = InterpolateLinear(a.wind_wave_period,        b.wind_wave_period,        fraction);
    out_data.swell_wave_period       = InterpolateLinear(a.swell_wave_period,       b.swell_wave_period,       fraction);
    out_data.sea_surface_temperature = InterpolateLinear(a.sea_surface_temperature, b.sea_surface_temperature, fraction);
    out_data.sea_level_height_msl    = InterpolateLinear(a.sea_level_height_msl,    b.sea_level_height_msl,    fraction);

    // discrete parameters — nearest neighbor
    out_data.weather_code = InterpolateNearest(a.weather_code, b.weather_code, fraction);
    out_data.is_day       = InterpolateNearest(a.is_day,       b.is_day,       fraction);

    // vector parameters — U/V decomposition for pairs (value, direction)
    auto [wind_speed, wind_dir] = InterpolateVector(a.wind_speed_10m, a.wind_direction_10m,
                                                    b.wind_speed_10m, b.wind_direction_10m,
                                                    fraction);
    out_data.wind_speed_10m     = wind_speed;
    out_data.wind_direction_10m = wind_dir;

    auto [wave_height, wave_dir] = InterpolateVector(a.wave_height, a.wave_direction,
                                                     b.wave_height, b.wave_direction,
                                                     fraction);
    out_data.wave_height    = wave_height;
    out_data.wave_direction = wave_dir;

    auto [wind_wave_height, wind_wave_dir] = InterpolateVector(a.wind_wave_height, a.wind_wave_direction,
                                                               b.wind_wave_height, b.wind_wave_direction,
                                                               fraction);
    out_data.wind_wave_height    = wind_wave_height;
    out_data.wind_wave_direction = wind_wave_dir;

    auto [swell_wave_height, swell_wave_dir] = InterpolateVector(a.swell_wave_height, a.swell_wave_direction,
                                                                 b.swell_wave_height, b.swell_wave_direction,
                                                                 fraction);
    out_data.swell_wave_height    = swell_wave_height;
    out_data.swell_wave_direction = swell_wave_dir;

    auto [ocean_current_velocity, ocean_current_dir] = InterpolateVector(a.ocean_current_velocity, a.ocean_current_direction,
                                                                         b.ocean_current_velocity, b.ocean_current_direction,
                                                                         fraction);
    out_data.ocean_current_velocity  = ocean_current_velocity;
    out_data.ocean_current_direction = ocean_current_dir;

    return out_data;
}

// merge fields returned by one API into the combined weather data
void MrWeatherFetcher::MergeWeatherData(ApiSource source, const WeatherData& in_data, WeatherData& out_data)
{
    switch (source) {

        case ApiSource::Basic:
            out_data.temperature_2m     = in_data.temperature_2m;
            out_data.pressure_msl       = in_data.pressure_msl;
            out_data.cloud_cover        = in_data.cloud_cover;
            out_data.rain               = in_data.rain;
            out_data.snowfall           = in_data.snowfall;
            out_data.weather_code       = in_data.weather_code;
            out_data.is_day             = in_data.is_day;
            out_data.wind_speed_10m     = in_data.wind_speed_10m;
            out_data.wind_direction_10m = in_data.wind_direction_10m;
            out_data.wind_gusts_10m     = in_data.wind_gusts_10m;
            break;

        case ApiSource::Marine:
            out_data.wave_height             = in_data.wave_height;
            out_data.wave_direction          = in_data.wave_direction;
            out_data.wave_period             = in_data.wave_period;
            out_data.wind_wave_height        = in_data.wind_wave_height;
            out_data.wind_wave_direction     = in_data.wind_wave_direction;
            out_data.wind_wave_period        = in_data.wind_wave_period;
            out_data.swell_wave_height       = in_data.swell_wave_height;
            out_data.swell_wave_direction    = in_data.swell_wave_direction;
            out_data.swell_wave_period       = in_data.swell_wave_period;
            out_data.sea_surface_temperature = in_data.sea_surface_temperature;
            out_data.sea_level_height_msl    = in_data.sea_level_height_msl;
            out_data.ocean_current_velocity  = in_data.ocean_current_velocity;
            out_data.ocean_current_direction = in_data.ocean_current_direction;
            break;

        default:
            break;
    }
}

bool MrWeatherFetcher::CheckMultiResult(CURLMcode res, const char* operation, DataFetchStats& out_stats)
{
    if (res == CURLM_OK) {
        return true;
    }

    wxLogMessage("MeteoRewind: [NET] ERROR: %s failed: %s", operation, curl_multi_strerror(res));
    out_stats.f_multi = true;
    return false;
}

bool MrWeatherFetcher::StartTrackTransfer(CURLM* multi, CURL* curl, FetchJob& job, ApiSource source, DataFetchStats& out_stats)
{
    if (source == ApiSource::Any) {
        return false;
    }

    // initialize job for next API fetch
    job.api_source = source;
    job.http_body.clear();
    job.http_code = 0;

    // calculate 2h window for given timestamp
    std::time_t curr_full_hour = job.fetch_pt.timestamp - (job.fetch_pt.timestamp % HOUR_SEC);
    std::time_t next_full_hour = curr_full_hour + HOUR_SEC;

    std::string fetch_min = TimestampToIso(curr_full_hour, "%Y-%m-%dT%H:00");
    std::string fetch_max = TimestampToIso(next_full_hour, "%Y-%m-%dT%H:00");

    // build URL
    job.url = BuildApiUrl(source, job.fetch_pt.lat, job.fetch_pt.lon, fetch_min.c_str(), fetch_max.c_str());

    if (job.url.empty()) {
        return false;
    }

    // set curl options and add to multi handle
    curl_easy_setopt(curl, CURLOPT_URL, job.url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &job.http_body);

    CURLMcode res = curl_multi_add_handle(multi, curl);
    if (!CheckMultiResult(res, "curl_multi_add_handle", out_stats)) {
        return false;
    }

    return true;
}
bool MrWeatherFetcher::ProcessTrackResponse(CURL* curl, CURLcode res, FetchJob& job, DataFetchStats& out_stats)
{
    // check for cancellation
    if ((res == CURLE_ABORTED_BY_CALLBACK) && (m_cancel_req)) {
        return false;
    }

    // log curl errors
    if (res != CURLE_OK) {
        wxLogMessage("MeteoRewind: [API] ERROR: %s", curl_easy_strerror(res));
        out_stats.f_curl++;
        return false;
    }

    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &job.http_code);

    // log HTTP errors
    if ((job.http_code < 200) || (job.http_code >= 300)) {
        wxLogMessage("MeteoRewind: [API] ERROR: HTTP %ld", job.http_code);
        out_stats.f_http++;
        return false;
    }

    // parse API response; log parse errors
    std::vector<WeatherData> parsed_series;
    const bool parse_ok = ParseApiResponse(job.api_source, job.http_body, parsed_series);
    if (!parse_ok) {
        wxLogMessage("MeteoRewind: [API] ERROR: Failed to parse API response");
        out_stats.f_parse++;
        return false;
    }

    if (parsed_series.size() != 2) {
        wxLogMessage("MeteoRewind: [API] ERROR: TrackMode unexpected series size: %zu / exp. 2", parsed_series.size());
        out_stats.f_parse++;
        return false;
    }

    // interpolate the two-hour response; merge the selected API fields into the job result
    MergeWeatherData(job.api_source, InterpolateWeatherData(parsed_series, job.fraction), job.weather);

    return true;
}
