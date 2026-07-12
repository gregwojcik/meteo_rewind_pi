#ifndef _MR_MODEL_H_
#define _MR_MODEL_H_

#include "mr_types_data.h"
#include "mr_types_file.h"
#include "mr_types_fetch.h"
#include "mr_types_vis.h"

class MrModel {
public:

    /* **************************************** */
    /*             Files Management             */
    /* **************************************** */

    // Files setter/getter
    const Files& GetFiles() const { return m_files; }
    void AddFileEntry(FileEntry&& entry);
    void RemoveFileEntry(int file_id);

    // Process stats setter/getter
    const FileProcessStats& GetProcessStats() const { return m_process_stats; }
    void SetProcessStats(const FileProcessStats& stats) { m_process_stats = stats; }

    // File check state management
    void UpdateFileChecked(int file_id, bool state);
    bool HasCheckedFiles() const;

    /* **************************************** */
    /*             Track Management             */
    /* **************************************** */

    // Track setter/getter
    const Track& GetTrack() const { return m_track; }
    void SetTrack(Track&& track) { m_track = std::move(track); }

    // Returns a track point identified by segment and point indices, or nullptr when indices are invalid
    const TrackPoint* GetTrackPoint(size_t segment_idx, size_t point_idx) const;

    // Runs sampling on `Track`, marks points as relevant when conditions are met, updates `relevant_count` in `Track`
    void UpdateRelevantPoints();

    // Checks if there are any relevant points that do not have weather data yet
    bool HasMissingWeatherData() const;

    /* **************************************** */
    /*           Weather & Fetching             */
    /* **************************************** */

    // Fetch stats setter/getter
    const DataFetchStats& GetFetchStats() const { return m_fetch_stats; }
    void SetFetchStats(const DataFetchStats& stats) { m_fetch_stats = stats; }

    // Returns a list of all relevant track points that do not have weather data yet
    std::vector<FetchPoint> GetFetchPoints() const;

    // Updates fetched weather and its completeness state for a track point
    void UpdateTrackPointWeather(size_t segment_idx, size_t point_idx, std::optional<WeatherData> data, std::optional<bool> is_weather_complete);

    // Updates meteogram and its completeness state for an already fetched relevant point
    void UpdateTrackPointMeteogram(size_t segment_idx, size_t point_idx, std::vector<WeatherData> meteogram, std::optional<bool> is_meteogram_complete);

    /* **************************************** */
    /*              Visualization               */
    /* **************************************** */

    // Visualization parameters setter/getter
    const VisParams& GetVisParams() const { return m_vis_params; }
    void SetVisParams(const VisParams& params) { m_vis_params = params; }

private:
    // Main data structures for the plugin
    Track m_track;
    Files m_files;

    // Iterator for unique file IDs
    int m_next_file_id = 1;

    // Statistics for processing and fetching
    FileProcessStats m_process_stats;
    DataFetchStats   m_fetch_stats;

    // Visualization parameters
    VisParams m_vis_params;
};

#endif  // MR_MODEL_H
