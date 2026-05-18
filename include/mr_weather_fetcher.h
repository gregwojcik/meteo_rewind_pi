#ifndef MR_WEATHER_FETCHER_H
#define MR_WEATHER_FETCHER_H

#include <wx/event.h>

#include <string>
#include <thread>
#include <atomic>
#include <memory>

#include "mr_types.h"

// fired once when the entire fetch loop finishes
wxDECLARE_EVENT(EVT_FETCH_COMPLETE, wxCommandEvent);

// fired once per successfully fetched point
wxDECLARE_EVENT(EVT_FETCH_POINT_READY, wxCommandEvent);

// determines what time range WorkerThread requests per point
enum class FetchMode {
    Interpolated, // 2h range (curr + next hour), interpolate into WeatherData
    Meteogram     // 24h range (00:00-23:00), store as vector<WeatherData>
};

// ApiFetchStats - statistics of API fetching operation
struct ApiFetchStats {

    // point counts
    int points_total   = 0;
    int points_skipped = 0;
    int points_fetched = 0;

    // fetch results
    int fetch_success  = 0;
    int fetch_failed   = 0;
};

// payload transferred from worker to main for every point fetched
struct FetchResultPayload {

    // point indices in the original track
    size_t track_idx;
    size_t segment_idx;
    size_t point_idx;

    // pointer to weather data for the point
    std::unique_ptr<WeatherData> data;
};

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
    void TryFetch(wxEvtHandler* owner, const Tracks* tracks, ApiFetchStats* out_stats);

    // returns true if data fetching is in progress
    bool IsFetching() const { return m_is_fetching; }

private:
    // flag to prevent multiple fetch operations at the same time
    std::atomic<bool> m_is_fetching = false;

    // worker thread - performs API calls
    void WorkerThread(wxEvtHandler* owner, const Tracks* tracks, ApiFetchStats* out_stats);

    // builds API URL for given coordinates and timestamp
    std::string BuildApiUrl(double lat, double lon, const char* hour_str);

    // parses a successful JSON response from open-meteo into out_data, returns false on error
    bool ParseApiResponse(const std::string& res_json, WeatherData& out_data);
};

#endif // MR_WEATHER_FETCHER_H
