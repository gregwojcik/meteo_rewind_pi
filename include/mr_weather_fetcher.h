#ifndef MR_WEATHER_FETCHER_H
#define MR_WEATHER_FETCHER_H

#include <wx/event.h>

#include <string>
#include <thread>
#include <atomic>
#include <memory>

#include "mr_types_data.h"
#include "mr_types_fetch.h"

// fired once when the entire fetch loop finishes
wxDECLARE_EVENT(EVT_FETCH_COMPLETE, wxCommandEvent);

// fired once per successfully fetched point; carries FetchPayload* via GetClientData()
wxDECLARE_EVENT(EVT_FETCH_READY, wxCommandEvent);

/**
 * Class for asynchronous fetching of weather data from external API.
 * Performs API calls inside a detached std::thread using curl_multi for Track mode and curl_easy for Meteogram mode.
 * For each successfully fetched point fires EVT_FETCH_READY with a prepared FetchPayload*.
 * When done, fires EVT_FETCH_COMPLETE to the main thread.
 */
class MrWeatherFetcher {
public:
    MrWeatherFetcher();
    ~MrWeatherFetcher();

    // tries to start data fetching in a worker thread; non-blocking
    void TryFetch(wxEvtHandler* owner, FetchRequest request);

    // signals the worker thread to stop after the current batch
    void CancelFetch() { m_cancel_req = true; }

    // returns true if data fetching is in progress
    bool IsFetching() const { return m_is_fetching; }

private:
    // flag to prevent multiple fetch operations at the same time
    std::atomic<bool> m_is_fetching = false;
    std::atomic<bool> m_cancel_req  = false;

    // worker thread - performs API calls, parses responses, fires events to the main thread
    void WorkerThread(wxEvtHandler* owner, FetchRequest request);

    // fetches all points in request.points using curl_multi (parallel)
    void FetchTrackMode(wxEvtHandler* owner, const FetchRequest& request, DataFetchStats& out_stats);

    // fetches a single point using curl_easy (one request)
    void FetchMeteogramMode(wxEvtHandler* owner, const FetchRequest& request, DataFetchStats& out_stats);

    // builds API URL for given coordinates and hour range
    std::string BuildApiUrl(double lat, double lon, const char* hour_min, const char* hour_max);

    // parses JSON hourly response into a vector of WeatherData (one per hour)
    bool ParseApiResponse(const std::string& res_json, std::vector<WeatherData>& out_series);

    // interpolates 2-element series at fraction into a single WeatherData
    WeatherData InterpolateWeatherData(const std::vector<WeatherData>& in_series, double fraction);
};

#endif // MR_WEATHER_FETCHER_H
