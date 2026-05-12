#ifndef MR_WEATHER_FETCHER_H
#define MR_WEATHER_FETCHER_H

#include <wx/event.h>

#include <string>
#include <thread>
#include <atomic>

#include "mr_types.h"

// Custom event for handling async API fetching results
// GetString() - response body / error message
// GetInt() - HTTP status code
wxDECLARE_EVENT(EVT_FETCH_COMPLETE, wxCommandEvent);

/**
 * Class for asynchronous fetching of data from external API.
 * Performs blocking curl_easy_perform inside a detached std::thread.
 * When done, posts EVT_FETCH_COMPLETE to the owning wxEvtHandler.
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
};

#endif // MR_WEATHER_FETCHER_H
