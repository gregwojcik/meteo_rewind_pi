#ifndef MR_FILE_PARSER_H
#define MR_FILE_PARSER_H

#include <atomic>
#include <string>
#include <thread>

#include <wx/event.h>

#include "mr_types.h"

namespace tinyxml2 {
class XMLDocument;
class XMLElement;
} // namespace tinyxml2

// Fired once when a file operation finishes; carries shared_ptr<FileResult>
wxDECLARE_EVENT(EVT_FILE_OP_COMPLETE, wxThreadEvent);

class MrFileParser {
public:
    MrFileParser();
    ~MrFileParser();

    // Tries to parse a single GPX file in the worker thread
    bool TryParse(wxEvtHandler* owner, ParseOptions parse_opts);

    // Tries to process selected files in the worker thread
    bool TryProcess(wxEvtHandler* owner, const Files& files, const Weather& weather, ProcessOptions process_opts);

    // Tries to export selected track (source/processed) in the worker thread
    bool TryExport(wxEvtHandler* owner, const Files& files, const Track& track, const Weather& weather, ExportOptions exp_opts);

    // Returns true while a file operation is in progress
    bool IsWorking() const { return m_is_working; }

    // Returns request of the running file operation; valid only while IsWorking()
    const FileRequest& GetActiveRequest() const { return m_active_request; }

    // Releases the logical operation slot after its completion event is handled
    void FinishFileOp();

    // Joins the worker when called; cleans up internal state
    void Shutdown();

private:
    // Worker thread for asynchronous file operations
    std::thread m_worker;

    // Copy of the running operation's request; set on start, cleared on finish
    FileRequest m_active_request;

    /* Flags */
    std::atomic<bool> m_is_working = false;
    std::atomic<bool> m_shutdown_req = false;

    /* Main Methods */

    // Claims the worker slot and starts a prepared file operation
    bool TryStart(wxEvtHandler* owner, FileRequest request);

    // Performs the requested operation and queues its complete result
    void WorkerThread(wxEvtHandler* owner, const FileRequest& request);

    // Parse a single GPX file into raw tracks, weather records and basic stats
    FileError Parse(const ParseOptions& parse_opts, FileEntry& out_entry, std::vector<WeatherRecord>& out_weather);

    // Process selected files: sort, deduplicate, trim, segment, reduce and sample into a single Track; calculate its metrics; empty track is valid when no file IDs are supplied or all points are rejected
    FileError Process(const Files& files, const Weather& weather, const ProcessOptions& process_opts, Track& out_track, Metrics& out_metrics, FileProcessStats& out_stats);

    // Export selected track (source/processed) to a GPX file
    FileError Export(const Files& files, const Track& track, const Weather& weather, const ExportOptions& exp_opts);

    /* Helpers */

    // Write export information and canonical weather units to GPX metadata
    static void WriteExportMetadata(tinyxml2::XMLDocument& doc, tinyxml2::XMLElement* gpx, bool has_weather);

    // Write a single GPX track and return whether any weather extension was added
    static bool WriteExportTrack(tinyxml2::XMLDocument& doc, tinyxml2::XMLElement* gpx, const std::string& name, const std::vector<TrackSegment>& segments, const Weather& weather, bool add_weather);

    // Write available weather fields to a GPX track point
    static bool WriteWeatherExtensions(tinyxml2::XMLDocument& doc, tinyxml2::XMLElement* trkpt, const WeatherData& weather);

    // Read available weather fields from a GPX track point
    static bool ReadWeatherExtensions(tinyxml2::XMLElement* trkpt, WeatherData& out_weather);

    // Remove local forward and backward timestamp spikes, returns number of points removed
    // int FilterTimeSpikes(std::vector<TrackPoint>& points);

    // Stable sort list of points by timestamp ascending
    void SortPointsByTime(std::vector<TrackPoint>& points);

    // Remove points with duplicated timestamps, returns number of points removed
    int DeduplicatePoints(std::vector<TrackPoint>& points);

    // Remove points outside of specified [start, end) time range, returns number of points removed
    int TrimPointsByTime(std::vector<TrackPoint>& points, std::time_t trim_min, std::time_t trim_max);

    // Split list of points into segments by specified time and distance, returns number of points removed
    int SegmentPoints(std::vector<TrackPoint>& points, Track& out_track);

    // Reduce track density; removes close geometry points based on time/dist thresholds; returns number of points removed
    int ReduceTrackDensity(Track& track, const Weather& weather);

    // Select track points using distance and time sampling thresholds
    int SamplePoints(Track& track, const Weather& weather, int& cached_count);

    // Calculate per-point metrics (speed, course, sun elevation) for the final track
    void CalculateMetrics(const Track& track, Metrics& out_metrics);
};

#endif // MR_FILE_PARSER_H
