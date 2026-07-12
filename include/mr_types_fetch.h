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

// `ApiSource` - API source selected for a fetch request and visualization
enum class ApiSource {
    Any,
    Basic,
    Marine
};

// `FetchError` - errors returned by API fetcher
enum class FetchError {
    OK = 0,
    ERR_PARTIAL_FETCH,
    ERR_ALL_FAILED,
    ERR_CONNECTION,
    ERR_CANCELLED,
    ERR_INTERNAL
};

// `FetchPoint` - a single point scheduled for API fetch; built by the controller
struct FetchPoint {

    // point indices used to update the model
    size_t segment_idx;
    size_t point_idx;

    // point data for URL
    double      lat;
    double      lon;
    std::time_t timestamp;
};

// `FetchRequest` - parameters for a fetch operation
struct FetchRequest {

    FetchMode mode;

    // APIs to query, in requested fetch order
    std::vector<ApiSource> sources;

    // points to process; for Meteogram mode contains exactly one point
    std::vector<FetchPoint> points;
};

// `DataFetchStats` - statistics of API fetching operation
struct DataFetchStats {

    // point counts
    int pt_total = 0;

    // fetch results
    int fetch_success = 0;
    int fetch_partial = 0;
    int fetch_failed  = 0;

    // failure reasons
    int  f_curl  = 0;
    int  f_http  = 0;
    int  f_parse = 0;

    // fatal curl_multi failure for the current fetch operation
    bool f_multi = false;
};

// `FetchPayload` - payload transferred from worker to main thread for every fetched point
struct FetchPayload {

    // point indices in the track
    size_t segment_idx;
    size_t point_idx;

    // weather/meteogram completeness state for the point (empty = not fetched)
    std::optional<bool> is_weather_complete;
    std::optional<bool> is_meteogram_complete;

    // interpolated weather for the point (empty if not present)
    std::optional<WeatherData> weather;

    // meteogram data for charts (empty if not present)
    std::vector<WeatherData> meteogram;
};

// `FetchResult` - result payload transferred from worker to main thread once at the end of fetch
struct FetchResult {
    FetchMode      mode  = FetchMode::Track;
    FetchError     error = FetchError::OK;
    DataFetchStats stats;
};

#endif  // _MR_TYPES_FETCH_H_
