#include <wx/log.h>
#ifdef _WIN32
#include <wx/filename.h>
#include <wx/stdpaths.h>
#endif

#include <algorithm>
#include <array>
#include <memory>
#include <nlohmann/json.hpp>

#include "mr_api_fetcher.h"
#include "mr_utils.h"
#include "mr_globals.h"

wxDEFINE_EVENT(EVT_FETCH_READY, wxThreadEvent);
wxDEFINE_EVENT(EVT_FETCH_COMPLETE, wxThreadEvent);

// Write callback function needed for libcurl, returns number of bytes written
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

// Aborts an active curl transfer after cancellation or shutdown is requested
static int ProgressCallback(void* clientp, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    const auto* cancel_req = static_cast<const std::atomic<bool>*>(clientp);

    if (cancel_req && cancel_req->load()) {
        return 1;
    }

    return 0;
}


/* **************************************** */
/*              Internal Types              */
/* **************************************** */

enum class MrApiFetcher::ApiEndpoint {
    Basic,
    Marine
};

struct MrApiFetcher::FetchJob {

    FetchPoint  fetch_pt;

    ApiEndpoint api_endpoint = ApiEndpoint::Basic;

    std::string url;

    std::string http_body;
    long        http_code = 0;

    double      fraction = 0.0;

    WeatherData weather;
};

struct MrApiFetcher::CurlHandles {
    CURLM* multi = nullptr;
    std::array<CURL*, FETCH_POOL_SIZE> easy = {};

    ~CurlHandles()
    {
        if (multi) {
            for (CURL* curl : easy) {
                if (curl) curl_multi_remove_handle(multi, curl);
            }
        }

        for (CURL* curl : easy) {
            if (curl) curl_easy_cleanup(curl);
        }

        if (multi) curl_multi_cleanup(multi);
    }
};


/* **************************************** */
/*                Lifecycle                 */
/* **************************************** */

MrApiFetcher::MrApiFetcher()
{
}

MrApiFetcher::~MrApiFetcher()
{
    Shutdown();
}

bool MrApiFetcher::TryFetch(wxEvtHandler* owner, FetchRequest request)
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

    if (!ResolveCaBundlePath()) {
        m_is_fetching = false;
        return false;
    }

    wxLogMessage("MeteoRewind: [NET] Starting API call...");

    try {
        m_worker = std::thread(&MrApiFetcher::WorkerThread, this, owner, std::move(request));
    }
    catch (const std::exception& e) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to start worker thread: %s", e.what());
        m_is_fetching = false;
        return false;
    }

    return true;
}

void MrApiFetcher::FinishFetch()
{
    m_cancel_req = false;
    m_is_fetching = false;
}

void MrApiFetcher::Shutdown()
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

void MrApiFetcher::WorkerThread(wxEvtHandler* owner, FetchRequest request)
{
    // initialize fetch stats and error
    DataFetchStats out_stats;
    FetchError error = FetchError::OK;

    bool internal_err = false;

    // run fetch operation; catch exceptions
    try {
        internal_err = !FetchWeather(owner, request, out_stats);
    }
    catch (const std::exception& e) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Unhandled worker exception: %s", e.what());
        internal_err = true;
    }

    // log fetch results
    wxLogMessage("MeteoRewind: [NET] Fetch Ended. "
                 "Total: %d, OK: %d, ERR: %d (curl: %d, http: %d, parse: %d, multi: %d)",
                 out_stats.pt_total,
                 out_stats.pt_ok,
                 out_stats.pt_err,
                 out_stats.f_curl,
                 out_stats.f_http,
                 out_stats.f_parse,
                 out_stats.f_multi);

    const int pt_done = out_stats.pt_ok + out_stats.pt_err;

    const bool all_done = pt_done == out_stats.pt_total;
    const bool has_pending = pt_done < out_stats.pt_total;
    const bool all_ok = all_done && (out_stats.pt_total > 0) && (out_stats.pt_err == 0);
    const bool all_err = all_done && (out_stats.pt_total > 0) && (out_stats.pt_ok == 0);
    const bool partial = all_done && (out_stats.pt_ok > 0) && (out_stats.pt_err > 0);
    const bool only_curl_err = all_err
                               && (out_stats.f_curl == out_stats.pt_err)
                               && (out_stats.f_http == 0)
                               && (out_stats.f_parse == 0);

    // determine overall error status from classified and unfinished points
    if (internal_err || out_stats.f_multi) {
        error = FetchError::ERR_INTERNAL;
    }
    else if ((m_cancel_req) && (has_pending)) {
        error = FetchError::ERR_CANCELLED;
    }
    else if (all_ok) {
        error = FetchError::OK;
    }
    else if (partial) {
        error = FetchError::ERR_PARTIAL;
    }
    else if (all_err) {
        error = only_curl_err
            ? FetchError::ERR_CONNECTION
            : FetchError::ERR_ALL_FAILED;
    }
    else {
        error = FetchError::ERR_INTERNAL;
    }

    if (m_shutdown_req) return;

    try {
        auto evt = std::make_unique<wxThreadEvent>(EVT_FETCH_COMPLETE);
        evt->SetPayload(FetchResult{ error, out_stats });
        wxQueueEvent(owner, evt.release());
    }
    catch (const std::exception& e) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to queue completion event: %s", e.what());
        m_cancel_req = false;
        m_is_fetching = false;
    }
}

bool MrApiFetcher::FetchWeather(wxEvtHandler* owner, const FetchRequest& request, DataFetchStats& out_stats)
{
    out_stats.pt_total = static_cast<int>(request.points.size());

    /* Curl Setup */
    CurlHandles handles;
    handles.multi = curl_multi_init();

    if (!handles.multi) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to initialize curl multi handle");
        return false;
    }

    /* Job Setup */
    FetchJob job_pool[FETCH_POOL_SIZE];

    // initialize easy handles, configure and link them to job pool
    for (int i = 0; i < FETCH_POOL_SIZE; i++) {
        handles.easy[i] = curl_easy_init();
        
        if (!handles.easy[i]) {
            wxLogMessage("MeteoRewind: [NET] ERROR: FetchWeather: failed to init handle %d", i);
            return false;
        }

        if (!ConfigureCurlHandle(handles.easy[i], &m_cancel_req, &job_pool[i])) {
            return false;
        }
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
            CURL* curl = handles.easy[i];

            job          = FetchJob();
            job.fraction = static_cast<double>(fp.timestamp % HOUR_SEC) / HOUR_SEC;
            job.fetch_pt = fp;

            if (!StartCurlTransfer(handles.multi, curl, job, ApiEndpoint::Basic, out_stats)) {
                wxLogMessage("MeteoRewind: [NET] ERROR: Failed to start transfer for point %zu", curr_pt + i);
                return false;
            }

            jobs_active++;
        }

        if ((m_cancel_req) || (out_stats.f_multi)) break; // break before running the batch

        // run batch
        CURLMcode multi_res = curl_multi_perform(handles.multi, &jobs_running);
        if (!CheckCurlMultiResult(multi_res, "curl_multi_perform", out_stats)) {
            return false;
        }

        // wait for jobs to finish
        while (jobs_active > 0) {

            if ((m_cancel_req) || (out_stats.f_multi)) break; // break before waiting for the next job

            if (jobs_running > 0) {
                multi_res = curl_multi_wait(handles.multi, nullptr, 0, 100, nullptr);
                if (!CheckCurlMultiResult(multi_res, "curl_multi_wait", out_stats)) {
                    return false;
                }

                multi_res = curl_multi_perform(handles.multi, &jobs_running);
                if (!CheckCurlMultiResult(multi_res, "curl_multi_perform", out_stats)) {
                    return false;
                }
            }

            if (m_cancel_req) break; // break before processing completed jobs

            int msgs_left = 0;
            CURLMsg* msg = nullptr;

            // process completed jobs
            while ((msg = curl_multi_info_read(handles.multi, &msgs_left))) {

                if (msg->msg != CURLMSG_DONE) continue;

                // get completed easy handle and read its result
                CURL* easy = msg->easy_handle;
                CURLcode res = msg->data.result;

                FetchJob* job_ptr = nullptr;
                const CURLcode info_res = curl_easy_getinfo(easy, CURLINFO_PRIVATE, &job_ptr);
                if (info_res != CURLE_OK) {
                    wxLogMessage("MeteoRewind: [NET] ERROR: Failed to read curl job: %s", curl_easy_strerror(info_res));
                    return false;
                }

                multi_res = curl_multi_remove_handle(handles.multi, easy);
                if (!CheckCurlMultiResult(multi_res, "curl_multi_remove_handle", out_stats)) {
                    return false;
                }

                if (!job_ptr) {
                    wxLogMessage("MeteoRewind: [NET] ERROR: Missing curl job state");
                    return false;
                }

                FetchJob& job = *job_ptr;
                const bool response_ok = ProcessCurlResult(easy, res, job, out_stats);

                if (m_cancel_req) break; // leave the interrupted point unclassified

                if (!response_ok) {
                    jobs_active--;
                    out_stats.pt_err++;
                    continue;
                }

                if (job.api_endpoint == ApiEndpoint::Basic) {
                    if (!StartCurlTransfer(handles.multi, easy, job, ApiEndpoint::Marine, out_stats)) {
                        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to start Marine transfer");
                        return false;
                    }

                    multi_res = curl_multi_perform(handles.multi, &jobs_running);
                    if (!CheckCurlMultiResult(multi_res, "curl_multi_perform", out_stats)) {
                        return false;
                    }

                    continue;
                }

                jobs_active--;

                if (m_shutdown_req) break; // break before sending the event

                FetchPayload payload;
                payload.index   = job.fetch_pt.index;
                payload.weather = job.weather;

                // send event with payload to main thread
                auto evt = std::make_unique<wxThreadEvent>(EVT_FETCH_READY);
                evt->SetPayload(payload);
                wxQueueEvent(owner, evt.release());

                out_stats.pt_ok++;
            }
        }

        curr_pt += batch_size;
    }

    return true;
}


/* **************************************** */
/*              Curl Transfer               */
/* **************************************** */

bool MrApiFetcher::ResolveCaBundlePath()
{
#ifdef _WIN32
    wxFileName ca_bundle(wxStandardPaths::Get().GetExecutablePath());
    ca_bundle.SetFullName(wxT("curl-ca-bundle.crt"));

    if (!ca_bundle.FileExists()) {
        wxLogMessage("MeteoRewind: [NET] ERROR: CA bundle not found: %s", ca_bundle.GetFullPath().c_str());
        m_ca_bundle_path.clear();
        return false;
    }

    m_ca_bundle_path = ca_bundle.GetFullPath().ToStdString();
#endif

    return true;
}

bool MrApiFetcher::ConfigureCurlHandle(CURL* curl, std::atomic<bool>* cancel_req, void* private_data)
{
    const std::array<CURLcode, 12> results = {
        curl_easy_setopt(curl, CURLOPT_USERAGENT, GetUserAgent()),
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback),
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L),
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L),
        curl_easy_setopt(curl, CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS)),
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L),
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L),
        curl_easy_setopt(curl, CURLOPT_SSLVERSION, static_cast<long>(CURL_SSLVERSION_TLSv1_2)),
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L),
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, ProgressCallback),
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, cancel_req),
        curl_easy_setopt(curl, CURLOPT_PRIVATE, private_data),
    };

    for (const CURLcode result : results) {
        if (result == CURLE_OK) continue;

        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to configure curl handle: %s", curl_easy_strerror(result));
        return false;
    }

#ifdef _WIN32
    const CURLcode ca_result = curl_easy_setopt(curl, CURLOPT_CAINFO, m_ca_bundle_path.c_str());
    if (ca_result != CURLE_OK) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to configure CA bundle: %s", curl_easy_strerror(ca_result));
        return false;
    }
#endif

    return true;
}

bool MrApiFetcher::StartCurlTransfer(CURLM* multi, CURL* curl, FetchJob& job, ApiEndpoint api_endpoint, DataFetchStats& out_stats)
{
    // initialize job for next API fetch
    job.api_endpoint = api_endpoint;
    job.http_body.clear();
    job.http_code = 0;

    // calculate 2h window for given timestamp
    std::time_t curr_full_hour = job.fetch_pt.timestamp - (job.fetch_pt.timestamp % HOUR_SEC);
    std::time_t next_full_hour = curr_full_hour + HOUR_SEC;

    std::string fetch_min = FormatTimestamp(curr_full_hour, "%Y-%m-%dT%H:00");
    std::string fetch_max = FormatTimestamp(next_full_hour, "%Y-%m-%dT%H:00");

    // build URL
    job.url = BuildApiUrl(api_endpoint, job.fetch_pt.lat, job.fetch_pt.lon, fetch_min.c_str(), fetch_max.c_str());

    if (job.url.empty()) {
        return false;
    }

    // set curl options and add to multi handle
    const CURLcode url_res = curl_easy_setopt(curl, CURLOPT_URL, job.url.c_str());
    const CURLcode data_res = curl_easy_setopt(curl, CURLOPT_WRITEDATA, &job.http_body);

    if ((url_res != CURLE_OK) || (data_res != CURLE_OK)) {
        const CURLcode setup_res = (url_res != CURLE_OK) ? url_res : data_res;
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to setup transfer: %s", curl_easy_strerror(setup_res));
        return false;
    }

    CURLMcode res = curl_multi_add_handle(multi, curl);
    if (!CheckCurlMultiResult(res, "curl_multi_add_handle", out_stats)) {
        return false;
    }

    return true;
}

bool MrApiFetcher::ProcessCurlResult(CURL* curl, CURLcode res, FetchJob& job, DataFetchStats& out_stats)
{
    // check for cancellation
    if ((res == CURLE_ABORTED_BY_CALLBACK) && (m_cancel_req)) {
        return false;
    }

    if (res != CURLE_OK) {
        out_stats.f_curl++;
        return false;
    }

    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &job.http_code);

    if ((job.http_code < 200) || (job.http_code >= 300)) {
        out_stats.f_http++;
        return false;
    }

    std::vector<WeatherData> parsed_series;
    const bool parse_ok = ParseApiResponse(job.api_endpoint, job.http_body, parsed_series);
    if (!parse_ok) {
        out_stats.f_parse++;
        return false;
    }

    if (parsed_series.size() != 2) {
        out_stats.f_parse++;
        return false;
    }

    // interpolate the two-hour response; merge the selected API fields into the job result
    MergeApiWeatherData(job.api_endpoint, InterpolateWeatherData(parsed_series, job.fraction), job.weather);

    return true;
}

bool MrApiFetcher::CheckCurlMultiResult(CURLMcode res, const char* operation, DataFetchStats& out_stats)
{
    if (res == CURLM_OK) {
        return true;
    }

    wxLogMessage("MeteoRewind: [NET] ERROR: %s failed: %s", operation, curl_multi_strerror(res));
    out_stats.f_multi = true;
    return false;
}

/* **************************************** */
/*              API Processing              */
/* **************************************** */

std::string MrApiFetcher::BuildApiUrl(ApiEndpoint api_endpoint, double lat, double lon, const char* hour_min, const char* hour_max)
{
    char buf[1024];

    switch (api_endpoint) {
        case ApiEndpoint::Basic:
            std::snprintf(buf, sizeof(buf),
                "https://archive-api.open-meteo.com/v1/archive"
                "?latitude=%.6f&longitude=%.6f"
                "&start_hour=%s&end_hour=%s"
                "&hourly=wind_speed_10m,rain,snowfall,temperature_2m,weather_code,"
                "pressure_msl,cloud_cover,wind_direction_10m,wind_gusts_10m,is_day"
                "&temperature_unit=celsius"
                "&wind_speed_unit=kn"
                "&precipitation_unit=mm"
                "&timezone=GMT"
                "&cell_selection=sea"
                "&models=best_match",
                lat, lon, hour_min, hour_max);

            return std::string(buf);

        case ApiEndpoint::Marine:
            std::snprintf(buf, sizeof(buf),
                "https://marine-api.open-meteo.com/v1/marine"
                "?latitude=%.6f&longitude=%.6f"
                "&start_hour=%s&end_hour=%s"
                "&hourly=wave_height,wind_wave_height,swell_wave_height,"
                "swell_wave_direction,wind_wave_direction,wave_direction,wave_period,"
                "sea_surface_temperature,ocean_current_velocity,ocean_current_direction,"
                "wind_wave_period,swell_wave_period,sea_level_height_msl"
                "&length_unit=metric"
                "&wind_speed_unit=kn"
                "&timezone=GMT"
                "&cell_selection=sea"
                "&models=best_match",
                lat, lon, hour_min, hour_max);

            return std::string(buf);

        default:
            return {};
    }
}

bool MrApiFetcher::ParseApiResponse(ApiEndpoint api_endpoint, const std::string& res_json, std::vector<WeatherData>& out_series)
{
    try {
        nlohmann::json parsed = nlohmann::json::parse(res_json);
        const nlohmann::json& hourly = parsed.at("hourly");

        switch (api_endpoint) {
            case ApiEndpoint::Basic:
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

            case ApiEndpoint::Marine:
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
    catch (const nlohmann::json::exception&) {
        return false;
    }
}

WeatherData MrApiFetcher::InterpolateWeatherData(const std::vector<WeatherData>& in_series, double fraction)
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

// Merge fields returned by one API into the combined weather data
void MrApiFetcher::MergeApiWeatherData(ApiEndpoint api_endpoint, const WeatherData& in_data, WeatherData& out_data)
{
    switch (api_endpoint) {

        case ApiEndpoint::Basic:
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

        case ApiEndpoint::Marine:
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
