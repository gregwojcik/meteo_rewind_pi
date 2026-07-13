#ifndef MR_WEATHER_FETCHER_H
#define MR_WEATHER_FETCHER_H

#include <wx/event.h>
#include <curl/curl.h>

#include <string>
#include <thread>
#include <atomic>
#include <memory>

#include "mr_types_data.h"
#include "mr_types_fetch.h"

// Fired once per successfully fetched point; carries FetchPayload as event payload
wxDECLARE_EVENT(EVT_FETCH_READY, wxThreadEvent);

// Fired once when the entire fetch loop finishes
wxDECLARE_EVENT(EVT_FETCH_COMPLETE, wxThreadEvent);

/**
 * Class for asynchronous fetching of weather data from external API.
 * Performs API calls inside an owned std::thread using curl_multi for Track mode and curl_easy for Meteogram mode.
 * For each successfully fetched point fires EVT_FETCH_READY with a prepared FetchPayload.
 * When done, fires EVT_FETCH_COMPLETE to the main thread.
 */
class MrWeatherFetcher {
public:
    MrWeatherFetcher();
    ~MrWeatherFetcher();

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
    // Internal state of one point processed by curl_multi in Track mode
    struct FetchJob;

    // Worker thread for asynchronous fetching
    std::thread m_worker;

    /* Flags */
    std::atomic<bool> m_is_fetching  = false;
    std::atomic<bool> m_cancel_req   = false;
    std::atomic<bool> m_shutdown_req = false;

    /* Main Methods */

    // Worker thread - performs API calls, parses responses, fires events to the main thread
    void WorkerThread(wxEvtHandler* owner, FetchRequest request);

    // Fetches all points in request.points using curl_multi (parallel)
    void FetchTrackMode(wxEvtHandler* owner, const FetchRequest& request, DataFetchStats& out_stats);

    // Fetches data for a single point using one reusable curl_easy handle
    void FetchMeteogramMode(wxEvtHandler* owner, const FetchRequest& request, DataFetchStats& out_stats);

    /* Shared Helpers */

    // Builds API URL for given source, coordinates and hour range
    std::string BuildApiUrl(ApiSource source, double lat, double lon, const char* hour_min, const char* hour_max);

    // Parses JSON hourly response into a vector of WeatherData (one per hour)
    bool ParseApiResponse(ApiSource source, const std::string& res_json, std::vector<WeatherData>& out_series);

    // Interpolates 2-element series at fraction into a single WeatherData
    WeatherData InterpolateWeatherData(const std::vector<WeatherData>& in_series, double fraction);

    // Merges fields returned by one API into the combined weather data
    void MergeWeatherData(ApiSource source, const WeatherData& in_data, WeatherData& out_data);

    /* Track Helpers */

    // Checks and logs result of a curl_multi operation
    bool CheckMultiResult(CURLMcode res, const char* operation, DataFetchStats& out_stats);

    // Configures and queues one selected API request for a point in Track mode
    bool StartTrackTransfer(CURLM* multi_handle, CURL* curl, FetchJob& job, ApiSource source, DataFetchStats& out_stats);

    // Validates, parses and merges the completed API response into a Track job
    bool ProcessTrackResponse(CURL* curl, CURLcode res, FetchJob& job, DataFetchStats& out_stats);
};

#endif // MR_WEATHER_FETCHER_H
