#ifndef _MR_TYPES_FETCH_H_
#define _MR_TYPES_FETCH_H_

#include <cstddef>
#include <vector>
#include <optional>

#include "mr_types_data.h"

// `FetchMode` - determines the fetch strategy used by WorkerThread
enum class FetchMode {
    Track,
    Meteogram
};

// `FetchError` - errors returned by API fetcher
enum class FetchError {
    OK = 0,
    ERR_PARTIAL_FETCH,
    ERR_ALL_FAILED,
    ERR_CONNECTION,
    ERR_CANCELLED
};

// `FetchPoint` - a single point scheduled for API fetch, built by the controller
struct FetchPoint {
    size_t      segment_idx;
    size_t      point_idx;
    double      lat;
    double      lon;
    std::time_t timestamp;
};

// `FetchRequest` - parameters for a fetch operation
struct FetchRequest {

    FetchMode mode;

    // which API to query (basic is always required; marine is optional)
    bool fetch_basic  = true;
    bool fetch_marine = false;

    // points to process; for Meteogram mode contains exactly one point
    std::vector<FetchPoint> points;
};

// `DataFetchStats` - statistics of API fetching operation
struct DataFetchStats {

    // point counts
    int pt_total = 0;

    // fetch results
    int fetch_success = 0;
    int fetch_failed  = 0;

    // failure reasons
    int f_curl  = 0;
    int f_http  = 0;
    int f_parse = 0;
};

// `FetchPayload` - payload transferred from worker to main thread for every fetched point
struct FetchPayload {

    // point indices in the track
    size_t segment_idx;
    size_t point_idx;

    // interpolated weather for the point (empty if not present)
    std::optional<WeatherData> weather;

    // meteogram data for charts (empty if not present)
    std::vector<WeatherData> meteogram;
};

// `FetchResult` - result payload transferred from worker to main thread once at the end of fetch
struct FetchResult {
    FetchError     error = FetchError::OK;
    DataFetchStats stats;
};

#endif  // _MR_TYPES_FETCH_H_
