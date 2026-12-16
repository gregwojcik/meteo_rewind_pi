#ifndef MR_MODEL_H
#define MR_MODEL_H

#include <ctime>
#include <utility>
#include <vector>

#include "mr_types.h"

class MrModel {
public:

    /* **************************************** */
    /*             Files Management             */
    /* **************************************** */
    const Files& GetFiles() const { return m_files; }

    void AddFileEntry(FileEntry&& entry);
    void RemoveFileEntry(int file_id);

    bool HasFiles() const { return !m_files.entries.empty(); }

    // Process stats management
    const FileProcessStats& GetProcessStats() const { return m_process_stats; }
    void SetProcessStats(const FileProcessStats& stats) { m_process_stats = stats; }

    // Returns min/max timestamps for the specified files; {0, 0} if the list is empty
    std::pair<std::time_t, std::time_t> GetFilesTimeRange(const std::vector<int>& file_ids) const;

    /* **************************************** */
    /*             Track Management             */
    /* **************************************** */
    const Track& GetTrack() const { return m_track; }
    void SetTrack(Track&& track) { m_track = std::move(track); }

    bool HasTrack() const { return !m_track.segments.empty(); }

    const Metrics& GetMetrics() const { return m_metrics; }
    void SetMetrics(Metrics&& metrics) { m_metrics = std::move(metrics); }

    const ProcessOptions& GetProcessOpts() const { return m_process_opts; }
    void SetProcessOpts(const ProcessOptions& opts) { m_process_opts = opts; }

    // Clears processed track, metrics and stats when requested by the controller; keeps process options
    void InvalidateTrack();

    /* **************************************** */
    /*           Weather & Fetching             */
    /* **************************************** */
    const Weather& GetWeather() const { return m_weather; }
    bool StoreWeather(WeatherRecord record);
    bool StoreWeatherBatch(const std::vector<WeatherRecord>& records);

    // Weather availability for sampled points in the current track
    bool HasTrackWeather() const;
    bool HasMissingTrackWeather() const;
    std::vector<TrackPoint> GetMissingWeatherPoints() const;

    // Fetch stats setter/getter
    const DataFetchStats& GetFetchStats() const { return m_fetch_stats; }
    void SetFetchStats(const DataFetchStats& stats) { m_fetch_stats = stats; }

    /* **************************************** */
    /*              Visualization               */
    /* **************************************** */
    const VisParams& GetVisParams() const { return m_vis_params; }
    void SetVisParams(const VisParams& params) { m_vis_params = params; }

private:
    // clang-format off

    // Main data structures for the plugin
    Files   m_files;
    Track   m_track;
    Metrics m_metrics;
    Weather m_weather;

    // Input the current track was processed from
    ProcessOptions m_process_opts;

    // Iterator for unique file IDs
    int m_next_file_id = 1;

    // Statistics for processing and fetching
    FileProcessStats m_process_stats;
    DataFetchStats   m_fetch_stats;

    // Visualization parameters
    VisParams m_vis_params;

    // clang-format on
};

#endif // MR_MODEL_H
