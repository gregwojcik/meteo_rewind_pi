#ifndef _MR_TYPES_FETCH_H_
#define _MR_TYPES_FETCH_H_

#include <cstddef>
#include <memory>
#include <vector>

#include "mr_types_data.h"

// `FetchMode` - determines the fetch strategy used by `WorkerThread`
enum class FetchMode {
    Track,
    Meteogram
};

// `FetchRequest` - parameters for a single fetch operation
struct FetchRequest {
    
    FetchMode mode;

    // for Meteogram mode: identifies the single point to fetch
    // unused (and ignored) in Track mode
    size_t track_idx   = 0;
    size_t segment_idx = 0;
    size_t point_idx   = 0;
};

// `DataFetchStats` - statistics of API fetching operation
struct DataFetchStats {

    // point counts
    int points_total   = 0;
    int points_skipped = 0;
    int points_fetched = 0;

    // fetch results
    int fetch_success  = 0;
    int fetch_failed   = 0;
};

// `FetchResultPayload` - payload transferred from worker to main for every point fetched
struct FetchResultPayload {

    // point indices in the original track
    size_t track_idx;
    size_t segment_idx;
    size_t point_idx;

    // interpolated weather for the point (nullptr if not present)
    std::unique_ptr<WeatherData> data;

    // meteogram data for charts (empty if not present)
    std::vector<WeatherData> meteogram;
};

#endif  // _MR_TYPES_FETCH_H_
