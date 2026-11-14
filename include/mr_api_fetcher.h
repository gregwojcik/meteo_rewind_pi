#ifndef MR_API_FETCHER_H
#define MR_API_FETCHER_H

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>

#include <curl/curl.h>

#include <wx/event.h>

#include "mr_types.h"

// Fired once per successfully fetched point; carries WeatherRecord as event payload
wxDECLARE_EVENT(EVT_FETCH_READY, wxThreadEvent);

// Fired once when the entire fetch loop finishes
wxDECLARE_EVENT(EVT_FETCH_COMPLETE, wxThreadEvent);

/**
 * Class for asynchronous fetching of weather data from external API.
 * Performs API calls inside an owned std::thread using curl_multi.
 * For each successfully fetched point fires EVT_FETCH_READY with a prepared WeatherRecord.
 * When done, fires EVT_FETCH_COMPLETE to the main thread.
 */
class MrApiFetcher {
public:
    MrApiFetcher();
    ~MrApiFetcher();

    // Tries to start data fetching in a worker thread; returns false when another fetch is in progress
    bool TryFetch(wxEvtHandler* owner, FetchRequest request);

    // Returns true if data fetching is in progress
    bool IsFetching() const { return m_is_fetching; }

    // Cancels the current fetch operation; sets `m_cancel_req`
    void CancelFetch() { m_cancel_req = true; }

    // Cleans up internal state after finished fetch
    void FinishFetch();

    // Cancels and joins the worker when called; cleans up internal state
    void Shutdown();

private:
    // Internal enum for API endpoints
    enum class ApiEndpoint : std::uint8_t;

    // Internal state of one point processed by curl_multi
    struct FetchJob;

    // Internal struct for managing curl_multi and its easy handles
    struct CurlHandles;

    // Worker thread for asynchronous fetching
    std::thread m_worker;

    /* Flags */
    std::atomic<bool> m_is_fetching = false;
    std::atomic<bool> m_cancel_req = false;
    std::atomic<bool> m_shutdown_req = false;

    // Absolute CA bundle path used by OpenSSL-backed Windows libcurl
    std::string m_ca_bundle_path;

    /* Lifecycle */

    // Worker thread - performs API calls, parses responses, fires events to the main thread
    void WorkerThread(wxEvtHandler* owner, const FetchRequest& request);

    // Fetches all points in request.points using curl_multi
    bool FetchWeather(wxEvtHandler* owner, const FetchRequest& request, DataFetchStats& out_stats);

    /* Curl Transport */

    // Resolves the CA bundle required by Windows libcurl
    bool ResolveCaBundlePath();

    bool ConfigureCurlHandle(CURL* curl, std::atomic<bool>* cancel_req, void* private_data);

    // Configures and queues a transfer for one API
    bool StartCurlTransfer(CURLM* multi_handle, CURL* curl, FetchJob& job, ApiEndpoint api_endpoint, DataFetchStats& out_stats);

    // Validates and processes a completed transfer for one API
    bool ProcessCurlResult(CURL* curl, CURLcode res, FetchJob& job, DataFetchStats& out_stats);

    // Checks and logs result of a curl_multi operation
    bool CheckCurlMultiResult(CURLMcode res, const char* operation, DataFetchStats& out_stats);

    /* API Processing */

    // Builds API URL for given API endpoint, coordinates and hour range
    std::string BuildApiUrl(ApiEndpoint api_endpoint, double lat, double lon, const char* hour_min, const char* hour_max);

    // Parses JSON hourly response into a vector of WeatherData (one per hour)
    bool ParseApiResponse(ApiEndpoint api_endpoint, const std::string& res_json, std::vector<WeatherData>& out_series);

    // Interpolates 2-element series at fraction into a single WeatherData
    WeatherData InterpolateWeatherData(const std::vector<WeatherData>& in_series, double fraction);

    // Merges fields returned by one API into the combined weather data
    void MergeApiWeatherData(ApiEndpoint api_endpoint, const WeatherData& in_data, WeatherData& out_data);
};

#endif // MR_API_FETCHER_H
