#ifndef MR_MODEL_H
#define MR_MODEL_H

#include "mr_types.h"

#include <ctime>
#include <utility>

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

    // Returns min/max timestamps of checked files; {0, 0} if none are checked
    std::pair<std::time_t, std::time_t> GetFilesTimeRange() const;

    /* **************************************** */
    /*             Track Management             */
    /* **************************************** */

    // Track setter/getter
    const Track& GetTrack() const { return m_track; }
    void SetTrack(Track&& track) { m_track = std::move(track); }
    
    bool HasTrack() const { return !m_track.segments.empty(); }

    /* **************************************** */
    /*           Weather & Fetching             */
    /* **************************************** */

    // Weather cache getter and mutation
    const Weather& GetWeather() const { return m_weather; }
    bool StoreWeather(WeatherRecord record);
    bool StoreWeatherBatch(std::vector<WeatherRecord> records);

    // Weather availability for sampled points in the current track
    bool HasTrackWeather() const;
    bool HasMissingTrackWeather() const;
    std::vector<Point> GetMissingWeatherPoints() const;

    // Fetch stats setter/getter
    const DataFetchStats& GetFetchStats() const { return m_fetch_stats; }
    void SetFetchStats(const DataFetchStats& stats) { m_fetch_stats = stats; }

    /* **************************************** */
    /*              Visualization               */
    /* **************************************** */

    // Visualization parameters setter/getter
    const VisParams& GetVisParams() const { return m_vis_params; }
    void SetVisParams(const VisParams& params) { m_vis_params = params; }

private:
    // Invalidates processed track and its stats after input files change
    void InvalidateTrack();

    // Main data structures for the plugin
    Track   m_track;
    Files   m_files;
    Weather m_weather;

    // Iterator for unique file IDs
    int m_next_file_id = 1;

    // Statistics for processing and fetching
    FileProcessStats m_process_stats;
    DataFetchStats   m_fetch_stats;

    // Visualization parameters
    VisParams m_vis_params;
};

#endif  // MR_MODEL_H
