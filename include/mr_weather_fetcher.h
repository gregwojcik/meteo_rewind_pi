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

// fired once per successfully fetched point
wxDECLARE_EVENT(EVT_FETCH_POINT_READY, wxCommandEvent);

/**
 * Class for asynchronous fetching of data from external API.
 * Performs blocking curl_easy_perform inside a detached std::thread.
 * For each successfully fetched point fires EVT_FETCH_POINT_READY.
 * When done, fires EVT_FETCH_COMPLETE to the main thread.
 */
class MrWeatherFetcher {
public:
    MrWeatherFetcher();
    ~MrWeatherFetcher();

    // tries to start data fetching in worker thread
    void TryFetch(wxEvtHandler* owner, const Tracks* tracks, FetchRequest request, DataFetchStats* out_stats);

    // returns true if data fetching is in progress
    bool IsFetching() const { return m_is_fetching; }

private:
    // flag to prevent multiple fetch operations at the same time
    std::atomic<bool> m_is_fetching = false;

    // worker thread - performs API calls
    void WorkerThread(wxEvtHandler* owner, const Tracks* tracks, FetchRequest request, DataFetchStats* out_stats);

    // builds API URL for given coordinates and hour range
    std::string BuildApiUrl(double lat, double lon, const char* start_hour, const char* end_hour);

    // parses JSON hourly response into a vector of WeatherData (one per hour)
    bool ParseApiResponse(const std::string& res_json, std::vector<WeatherData>& out_series);

    // interpolates 2-element series at fraction into a single WeatherData
    WeatherData InterpolateWeatherData(const std::vector<WeatherData>& in_series, double fraction);
};

#endif // MR_WEATHER_FETCHER_H
