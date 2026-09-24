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
    const Files& GetFiles() const { return m_files; }

    // File entry maangement; add/remove entries and update checked state
    void AddFileEntry(FileEntry&& entry);
    void RemoveFileEntry(int file_id);
    void UpdateFileChecked(int file_id, bool state);

    // Process stats management
    const FileProcessStats& GetProcessStats() const { return m_process_stats; }
    void SetProcessStats(const FileProcessStats& stats) { m_process_stats = stats; }

    // Returns `true` if any file is checked for processing
    bool HasCheckedFiles() const;

    // Returns IDs of all checked files
    std::vector<int> GetCheckedFilesIds() const;

    // Returns min/max timestamps of all checked files; {0, 0} if none are checked
    std::pair<std::time_t, std::time_t> GetCheckedFilesTimeRange() const;

    /* **************************************** */
    /*             Track Management             */
    /* **************************************** */
    const Track& GetTrack() const { return m_track; }
    void SetTrack(Track&& track) { m_track = std::move(track); }
    
    bool HasTrack() const { return !m_track.segments.empty(); }

    // Clears processed track and its stats when requested by the controller
    void InvalidateTrack();

    /* **************************************** */
    /*           Weather & Fetching             */
    /* **************************************** */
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
    const VisParams& GetVisParams() const { return m_vis_params; }
    void SetVisParams(const VisParams& params) { m_vis_params = params; }

private:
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
