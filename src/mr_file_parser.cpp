#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <exception>
#include <memory>
#include <new>

#include "tinyxml2.h"

#include "mr_file_parser.h"
#include "mr_globals.h"
#include "mr_noaa_solar.h"
#include "mr_units.h"
#include "mr_utils.h"

wxDEFINE_EVENT(EVT_FILE_OP_COMPLETE, wxThreadEvent);

/* GPX Weather Fields */

namespace {

struct WeatherDoubleField {

    const char* name;
    const char* unit;

    double WeatherData::* member;
};

struct WeatherIntField {

    const char* name;
    const char* unit;

    int WeatherData::* member;
};

} // namespace

static constexpr const char* METEO_REWIND_REPO = "https://github.com/gregwojcik/meteo_rewind_pi";
static constexpr const char* METEO_REWIND_GPX_SCHEMA = "https://github.com/gregwojcik/meteo_rewind_pi/blob/main/docs/gpx_schemas/v1";

// clang-format off
static constexpr WeatherDoubleField WEATHER_DOUBLE_FIELDS[] = {
    { "temperature_2m",          "°C",  &WeatherData::temperature_2m },
    { "pressure_msl",            "hPa", &WeatherData::pressure_msl },
    { "cloud_cover",             "%",   &WeatherData::cloud_cover },
    { "rain",                    "mm",  &WeatherData::rain },
    { "snowfall",                "cm",  &WeatherData::snowfall },
    { "wind_speed_10m",          "kt",  &WeatherData::wind_speed_10m },
    { "wind_direction_10m",      "°",   &WeatherData::wind_direction_10m },
    { "wind_gusts_10m",          "kt",  &WeatherData::wind_gusts_10m },
    { "wave_height",             "m",   &WeatherData::wave_height },
    { "wave_direction",          "°",   &WeatherData::wave_direction },
    { "wave_period",             "s",   &WeatherData::wave_period },
    { "wind_wave_height",        "m",   &WeatherData::wind_wave_height },
    { "wind_wave_direction",     "°",   &WeatherData::wind_wave_direction },
    { "wind_wave_period",        "s",   &WeatherData::wind_wave_period },
    { "swell_wave_height",       "m",   &WeatherData::swell_wave_height },
    { "swell_wave_direction",    "°",   &WeatherData::swell_wave_direction },
    { "swell_wave_period",       "s",   &WeatherData::swell_wave_period },
    { "sea_surface_temperature", "°C",  &WeatherData::sea_surface_temperature },
    { "sea_level_height_msl",    "m",   &WeatherData::sea_level_height_msl },
    { "ocean_current_velocity",  "kt",  &WeatherData::ocean_current_velocity },
    { "ocean_current_direction", "°",   &WeatherData::ocean_current_direction }
};

static constexpr WeatherIntField WEATHER_INT_FIELDS[] = {
    { "weather_code", "WMO", &WeatherData::weather_code }
};
// clang-format on

MrFileParser::MrFileParser() = default;

MrFileParser::~MrFileParser()
{
    Shutdown();
}

bool MrFileParser::TryParse(wxEvtHandler* owner, ParseOptions parse_opts)
{
    // create file request for parsing
    FileRequest request;
    request.mode = FileOpMode::PARSE;
    request.parse_opts = std::move(parse_opts);

    return TryStart(owner, std::move(request));
}

bool MrFileParser::TryProcess(wxEvtHandler* owner, const Files& files, const Weather& weather, ProcessOptions process_opts)
{
    // create file request for processing
    FileRequest request;
    request.mode = FileOpMode::PROCESS;
    request.files = &files;
    request.weather = &weather;
    request.process_opts = std::move(process_opts);

    return TryStart(owner, std::move(request));
}

bool MrFileParser::TryExport(wxEvtHandler* owner, const Files& files, const Track& track, const Weather& weather, ExportOptions exp_opts)
{
    // create file request for exporting
    FileRequest request;
    request.mode = FileOpMode::EXPORT;
    request.files = &files;
    request.track = &track;
    request.weather = &weather;
    request.export_opts = std::move(exp_opts);

    return TryStart(owner, std::move(request));
}

bool MrFileParser::TryStart(wxEvtHandler* owner, FileRequest request)
{
    // checks if a file operation is already in progress; if not, claims the slot
    if (m_is_working.exchange(true)) {
        wxLogMessage("MeteoRewind: [GPX] INFO: File operation already in progress");
        return false;
    }

    // joins previous worker before starting new
    if (m_worker.joinable()) {
        m_worker.join();
    }

    try {
        m_active_request = request;
        m_worker = std::thread(&MrFileParser::WorkerThread, this, owner, std::move(request));
    }
    catch (const std::exception& e) {
        wxLogMessage("MeteoRewind: [GPX] ERROR: Failed to start worker thread: %s", e.what());
        m_active_request = FileRequest();
        m_is_working = false;
        return false;
    }

    return true;
}

void MrFileParser::FinishFileOp()
{
    m_active_request = FileRequest();
    m_is_working = false;
}

void MrFileParser::Shutdown()
{
    if (m_shutdown_req.exchange(true)) return;

    if (m_worker.joinable()) {
        m_worker.join();
    }

    m_active_request = FileRequest();
    m_is_working = false;
    m_shutdown_req = false;
}

void MrFileParser::WorkerThread(wxEvtHandler* owner, const FileRequest& request)
{
    FileResult result;
    result.mode = request.mode;

    try {
        switch (request.mode) {

            case FileOpMode::PARSE:
                result.error = Parse(request.parse_opts, result.entry, result.weather);
                break;

            case FileOpMode::PROCESS:
                result.error = Process(*request.files, *request.weather, request.process_opts, result.track, result.metrics, result.process_stats);
                break;

            case FileOpMode::EXPORT:
                result.error = Export(*request.files, *request.track, *request.weather, request.export_opts);
                break;

            default:
                break;
        }
    }
    catch (const std::bad_alloc&) {
        result.entry = FileEntry();
        result.weather = std::vector<WeatherRecord>();
        result.track = Track();
        result.metrics = Metrics();
        result.error = FileError::ERR_OUT_OF_MEMORY;
        wxLogMessage("MeteoRewind: [GPX] ERROR: File worker ran out of memory");
    }

    if (m_shutdown_req) return;

    auto complete_evt = std::make_unique<wxThreadEvent>(EVT_FILE_OP_COMPLETE);
    complete_evt->SetPayload(std::make_shared<FileResult>(std::move(result)));
    wxQueueEvent(owner, complete_evt.release());
}

FileError MrFileParser::Parse(const ParseOptions& parse_opts, FileEntry& out_entry, std::vector<WeatherRecord>& out_weather)
{
    out_entry.file_path = parse_opts.path_in;
    out_entry.stats = FileParseStats();
    out_entry.tracks.clear();
    out_weather.clear();

    tinyxml2::XMLDocument doc;
    const tinyxml2::XMLError err = doc.LoadFile(parse_opts.path_in.c_str());

    // check for file error from tinyxml2
    if (err != tinyxml2::XML_SUCCESS) {
        wxLogMessage("MeteoRewind: [GPX] Parse Failed, File: '%s' - error=%d", parse_opts.path_in.c_str(), err);
        return (err == tinyxml2::XML_ERROR_FILE_NOT_FOUND) ? FileError::ERR_FILE_NOT_FOUND : FileError::ERR_FILE_MALFORMED;
    }

    // check for root element
    tinyxml2::XMLElement* root = doc.RootElement();
    if (!root) {
        wxLogMessage("MeteoRewind: [GPX] Parse Failed, File: '%s' - missing root element", parse_opts.path_in.c_str());
        return FileError::ERR_FILE_MALFORMED;
    }

    std::time_t time_min = 0;
    std::time_t time_max = 0;

    /* Loop through all track elements */
    for (tinyxml2::XMLElement* trk = root->FirstChildElement("trk"); trk; trk = trk->NextSiblingElement("trk")) {
        FileTrack track;

        // read & save track name if exists
        const tinyxml2::XMLElement* name_el = trk->FirstChildElement("name");
        if (name_el && name_el->GetText()) {
            track.name = name_el->GetText();
        }

        for (tinyxml2::XMLElement* trkseg = trk->FirstChildElement("trkseg"); trkseg; trkseg = trkseg->NextSiblingElement("trkseg")) {
            TrackSegment segment;

            for (tinyxml2::XMLElement* trkpt = trkseg->FirstChildElement("trkpt"); trkpt; trkpt = trkpt->NextSiblingElement("trkpt")) {
                TrackPoint point;
                out_entry.stats.pt_raw++;

                // <lat> / <lon> & skip invalid points
                if (trkpt->QueryDoubleAttribute("lat", &point.lat) != tinyxml2::XML_SUCCESS
                    || trkpt->QueryDoubleAttribute("lon", &point.lon) != tinyxml2::XML_SUCCESS) {
                    continue;
                }

                if (!std::isfinite(point.lat) || !std::isfinite(point.lon)
                    || point.lat < -90.0 || point.lat > 90.0
                    || point.lon < -180.0 || point.lon > 180.0) {
                    continue;
                }

                point.lat = NormalizeCoordinate(point.lat);
                point.lon = NormalizeCoordinate(point.lon);
                if (point.lon == 180.0) point.lon = -180.0;

                // <time> & skip invalid points
                const tinyxml2::XMLElement* time_el = trkpt->FirstChildElement("time");
                if (!time_el) continue;

                const char* time_str = time_el->GetText();
                if (!time_str) continue;

                point.timestamp = IsoToTimestamp(time_str);
                if (point.timestamp == 0) continue;

                // update global time range
                if ((time_min == 0) || (point.timestamp < time_min)) time_min = point.timestamp;
                if ((time_max == 0) || (point.timestamp > time_max)) time_max = point.timestamp;

                // read weather extension if exists
                WeatherData weather_data;
                if (ReadWeatherExtensions(trkpt, weather_data)) {
                    WeatherRecord record;
                    record.point = point;
                    record.weather = weather_data;
                    out_weather.push_back(record);
                }

                // append valid point; update point count stats
                segment.points.push_back(point);
                out_entry.stats.pt_count++;
            }

            // skip empty segments
            if (segment.points.empty()) continue;

            // append valid segments; update segment count stats
            track.segments.push_back(std::move(segment));
            out_entry.stats.seg_count++;
        }

        // skip empty tracks
        if (track.segments.empty()) continue;

        // append valid tracks; update track count stats
        out_entry.tracks.push_back(std::move(track));
        out_entry.stats.trk_count++;
    }

    /* Handle errors and stats */

    if (out_entry.tracks.empty()) {
        wxLogMessage("MeteoRewind: [GPX] Parse Failed, File: '%s' - no valid points found", parse_opts.path_in.c_str());
        return FileError::ERR_TRACKS_NOT_FOUND;
    }

    // update basic stats for UI
    out_entry.stats.time_min = time_min;
    out_entry.stats.time_max = time_max;

    wxLogMessage("MeteoRewind: [GPX] Parse OK, File: '%s' - trk=%d, seg=%d, points=%d (raw=%d)",
        parse_opts.path_in.c_str(),
        out_entry.stats.trk_count,
        out_entry.stats.seg_count,
        out_entry.stats.pt_count,
        out_entry.stats.pt_raw);

    return FileError::OK;
}

FileError MrFileParser::Process(const Files& files, const Weather& weather, const ProcessOptions& process_opts, Track& out_track, Metrics& out_metrics, FileProcessStats& out_stats)
{
    out_track = Track();
    out_metrics = Metrics();
    out_stats = FileProcessStats();

    std::vector<TrackPoint> all_points;

    // merge all points from selected files
    for (const auto& entry : files.entries) {

        // check if file is selected for processing; skip if not
        if (std::find(process_opts.file_ids.begin(), process_opts.file_ids.end(), entry.file_id) == process_opts.file_ids.end()) continue;

        for (const auto& trk : entry.tracks) {
            for (const auto& seg : trk.segments) {
                out_stats.pt_raw += static_cast<int>(seg.points.size());
                all_points.insert(all_points.end(), seg.points.begin(), seg.points.end());
            }
        }
    }

    /* Track */

    // create chronological order across all selected source tracks
    SortPointsByTime(all_points);

    // remove points with duplicated timestamps, keeps first occurence
    out_stats.r_duplicated += DeduplicatePoints(all_points);

    // remove points outside selected time range
    out_stats.r_trimmed += TrimPointsByTime(all_points, process_opts.trim_min, process_opts.trim_max);

    // split points into segments based on time/dist thresholds (SEGM)
    out_stats.r_single_point += SegmentPoints(all_points, out_track);

    // reduce density of track based on time/dist thresholds (DENS)
    out_stats.r_dense = ReduceTrackDensity(out_track, weather);

    // sample processed track with time/dist thresholds (SMPL / PORT)
    out_stats.pt_sampled = SamplePoints(out_track, weather, out_stats.pt_cached);

    /* Metrics */

    CalculateMetrics(out_track, out_metrics);

    /* Stats */

    // calculate final stats (seg/pt counts)
    out_stats.seg_count = static_cast<int>(out_track.segments.size());
    for (const auto& segment : out_track.segments) {
        out_stats.pt_count += static_cast<int>(segment.points.size());
    }

    wxLogMessage("MeteoRewind: [GPX] Process OK - seg=%d, pt=%d (raw=%d, sampled=%d, cached=%d, r_spike=%d, r_single=%d, r_trim=%d, r_dup=%d, r_dense=%d)",
        out_stats.seg_count,
        out_stats.pt_count,
        out_stats.pt_raw,
        out_stats.pt_sampled,
        out_stats.pt_cached,
        out_stats.r_time_spike,
        out_stats.r_single_point,
        out_stats.r_trimmed,
        out_stats.r_duplicated,
        out_stats.r_dense);

    return FileError::OK;
}

FileError MrFileParser::Export(const Files& files, const Track& track, const Weather& weather, const ExportOptions& exp_opts)
{
    tinyxml2::XMLDocument doc;

    // XML declaration
    doc.InsertFirstChild(doc.NewDeclaration(R"(xml version="1.0" encoding="UTF-8")"));

    // <gpx> root element
    tinyxml2::XMLElement* gpx = doc.NewElement("gpx");
    gpx->SetAttribute("version", "1.1");
    gpx->SetAttribute("creator", "MeteoRewind");
    gpx->SetAttribute("xmlns", "http://www.topografix.com/GPX/1/1");
    doc.InsertEndChild(gpx);

    bool has_weather = false;

    // select export mode and prepare GPX content
    switch (exp_opts.mode) {

        case ExportMode::SOURCE:
            // write all checked source tracks to GPX
            for (const auto& entry : files.entries) {

                if (std::find(exp_opts.file_ids.begin(), exp_opts.file_ids.end(), entry.file_id) == exp_opts.file_ids.end()) continue;

                for (const auto& src_trk : entry.tracks) {
                    WriteExportTrack(doc, gpx, src_trk.name, src_trk.segments, weather, false);
                }
            }
            break;

        case ExportMode::PROCESSED:
            has_weather = WriteExportTrack(doc, gpx, exp_opts.track_name, track.segments, weather, exp_opts.add_weather);
            break;

        default:
            return FileError::ERR_INTERNAL;
    }

    // add plugin's metadata to exported GPX
    WriteExportMetadata(doc, gpx, has_weather);

    // save track to file
    const tinyxml2::XMLError err = doc.SaveFile(exp_opts.path_out.c_str());

    if (err != tinyxml2::XML_SUCCESS) {
        wxLogMessage("MeteoRewind [GPX]: Export failed: %s", exp_opts.path_out.c_str());
        return FileError::ERR_EXPORT_FAILED;
    }

    wxLogMessage("MeteoRewind [GPX]: Export OK, File: %s", exp_opts.path_out.c_str());

    return FileError::OK;
}

/* Writes a single track to the GPX document. */
bool MrFileParser::WriteExportTrack(tinyxml2::XMLDocument& doc, tinyxml2::XMLElement* gpx, const std::string& name, const std::vector<TrackSegment>& segments, const Weather& weather, bool add_weather)
{
    tinyxml2::XMLElement* trk = doc.NewElement("trk");
    bool has_weather = false;

    // add track name if provided ("Processed" mode only)
    if (!name.empty()) {
        tinyxml2::XMLElement* name_el = doc.NewElement("name");
        name_el->SetText(name.c_str());
        trk->InsertEndChild(name_el);
    }

    // loop through all segments and points
    for (const auto& seg : segments) {
        tinyxml2::XMLElement* trkseg = doc.NewElement("trkseg");

        for (const auto& pt : seg.points) {
            tinyxml2::XMLElement* trkpt = doc.NewElement("trkpt");

            // set lat/lon
            trkpt->SetAttribute("lat", FormatCoordinate(pt.lat).c_str());
            trkpt->SetAttribute("lon", FormatCoordinate(pt.lon).c_str());

            // set timestamp in ISO 8601
            const std::string ts = FormatTimestamp(pt.timestamp, "%Y-%m-%dT%H:%M:%SZ");
            tinyxml2::XMLElement* time_el = doc.NewElement("time");
            time_el->SetText(ts.c_str());
            trkpt->InsertEndChild(time_el);

            // write cached weather fields if requested and available
            if (add_weather) {
                const WeatherData* weather_data = weather.Find(pt);
                if ((weather_data) && (WriteWeatherExtensions(doc, trkpt, *weather_data))) {
                    has_weather = true;
                }
            }

            trkseg->InsertEndChild(trkpt);
        }
        trk->InsertEndChild(trkseg);
    }
    gpx->InsertEndChild(trk);

    return has_weather;
}

/* Writes plugin's metadata for exported GPX files. */
void MrFileParser::WriteExportMetadata(tinyxml2::XMLDocument& doc, tinyxml2::XMLElement* gpx, bool has_weather)
{
    tinyxml2::XMLElement* metadata = doc.NewElement("metadata");

    // add plugin's info
    tinyxml2::XMLElement* desc = doc.NewElement("desc");
    desc->SetText(("GPX exported by OpenCPN's plugin MeteoRewind (" + GetPluginVersion() + ")").c_str());
    metadata->InsertEndChild(desc);

    // add plugin's repo
    tinyxml2::XMLElement* link = doc.NewElement("link");
    link->SetAttribute("href", METEO_REWIND_REPO);
    metadata->InsertEndChild(link);

    // add weather units if we write extensions with weather
    if (has_weather) {
        // add namespace & link to MR gpx schema
        gpx->SetAttribute("xmlns:mr", METEO_REWIND_GPX_SCHEMA);

        tinyxml2::XMLElement* extensions = doc.NewElement("extensions");
        tinyxml2::XMLElement* units = doc.NewElement("mr:units");

        for (const auto& field : WEATHER_DOUBLE_FIELDS) {
            units->SetAttribute(field.name, field.unit);
        }
        for (const auto& field : WEATHER_INT_FIELDS) {
            units->SetAttribute(field.name, field.unit);
        }

        extensions->InsertEndChild(units);
        metadata->InsertEndChild(extensions);
    }

    gpx->InsertFirstChild(metadata);
}

/* Writes extensions with weather data for exported GPX files. */
bool MrFileParser::WriteWeatherExtensions(tinyxml2::XMLDocument& doc, tinyxml2::XMLElement* trkpt, const WeatherData& weather)
{
    bool has_fields = false;

    // check if there is any field to export; if not, return early
    for (const auto& field : WEATHER_DOUBLE_FIELDS) {
        if (std::isfinite(weather.*(field.member))) {
            has_fields = true;
            break;
        }
    }
    if (!has_fields) {
        for (const auto& field : WEATHER_INT_FIELDS) {
            if (weather.*(field.member) >= 0) {
                has_fields = true;
                break;
            }
        }
    }

    if (!has_fields) return false;

    tinyxml2::XMLElement* extensions = doc.NewElement("extensions");
    tinyxml2::XMLElement* weather_el = doc.NewElement("mr:weather");

    // write double fields if value is finite
    for (const auto& field : WEATHER_DOUBLE_FIELDS) {
        const double value = weather.*(field.member);
        if (!std::isfinite(value)) continue;

        weather_el->SetAttribute(field.name, value);
    }

    // write int fields if value is non-negative
    for (const auto& field : WEATHER_INT_FIELDS) {
        const int value = weather.*(field.member);
        if (value < 0) continue;

        weather_el->SetAttribute(field.name, value);
    }

    extensions->InsertEndChild(weather_el);
    trkpt->InsertEndChild(extensions);

    return true;
}

/* Reads extensions with weather data from imported GPX files. */
bool MrFileParser::ReadWeatherExtensions(tinyxml2::XMLElement* trkpt, WeatherData& out_weather)
{
    tinyxml2::XMLElement* extensions = trkpt->FirstChildElement("extensions");
    if (!extensions) return false;

    const tinyxml2::XMLElement* weather_el = extensions->FirstChildElement("mr:weather");
    if (!weather_el) return false;

    bool has_fields = false;

    // read existing double fields; invalid vals are left as NaN
    for (const auto& field : WEATHER_DOUBLE_FIELDS) {
        double value = 0.0;
        if (weather_el->QueryDoubleAttribute(field.name, &value) != tinyxml2::XML_SUCCESS) continue;
        if (!std::isfinite(value)) continue;

        out_weather.*(field.member) = value;
        has_fields = true;
    }

    // read existing int fields; invalid vals are left as -1
    for (const auto& field : WEATHER_INT_FIELDS) {
        int value = 0;
        if (weather_el->QueryIntAttribute(field.name, &value) != tinyxml2::XML_SUCCESS) continue;
        if (value < 0) continue;

        out_weather.*(field.member) = value;
        has_fields = true;
    }

    return has_fields;
}

// int MrFileParser::FilterTimeSpikes(std::vector<TrackPoint>& points)
// {
//     const size_t size_before = points.size();
//     size_t write_idx = 0;

//     // rebuild the sequence in place while comparing each point with accepted predecessors
//     for (size_t read_idx = 0; read_idx < points.size(); read_idx++) {
//         const std::time_t curr_time = points[read_idx].timestamp;

//         // get two previous timestamps
//         if ((write_idx >= 2) && (curr_time < points[write_idx - 1].timestamp)) {
//             // current point is a backward spike
//             if (curr_time <= points[write_idx - 2].timestamp) continue;

//             // previous point was a forward spike
//             write_idx--;
//         }

//         if ((write_idx == 1) && (curr_time < points[0].timestamp)) {
//             // current point is a backward spike (forward cannot be detected with just one previous point)
//             continue;
//         }

//         // append valid point to compacted list
//         if (write_idx != read_idx) {
//             points[write_idx] = std::move(points[read_idx]);
//         }
//         write_idx++;
//     }

//     points.resize(write_idx);

//     return static_cast<int>(size_before - points.size());
// }

void MrFileParser::SortPointsByTime(std::vector<TrackPoint>& points)
{
    auto compare_by_time = [](const TrackPoint& a, const TrackPoint& b) {
        return a.timestamp < b.timestamp;
    };

    // preserve source order between points with equal timestamps
    std::stable_sort(points.begin(), points.end(), compare_by_time);
}

int MrFileParser::DeduplicatePoints(std::vector<TrackPoint>& points)
{
    const int size_before = static_cast<int>(points.size());

    auto is_duplicate = [](const TrackPoint& a, const TrackPoint& b) {
        return a.timestamp == b.timestamp;
    };

    // remove adjacent equal timestamps after stable sorting
    auto it = std::unique(points.begin(), points.end(), is_duplicate);
    points.erase(it, points.end());

    return size_before - static_cast<int>(points.size());
}

int MrFileParser::TrimPointsByTime(std::vector<TrackPoint>& points, std::time_t trim_min, std::time_t trim_max)
{
    const int size_before = static_cast<int>(points.size());

    auto is_outside_range = [&](const TrackPoint& pt) {
        return (pt.timestamp < trim_min) || (pt.timestamp >= trim_max);
    };

    auto it = std::remove_if(points.begin(), points.end(), is_outside_range);
    points.erase(it, points.end());

    return size_before - static_cast<int>(points.size());
}

int MrFileParser::SegmentPoints(std::vector<TrackPoint>& points, Track& out_track)
{
    if (points.empty()) return 0;

    int discarded_pts = 0;
    TrackSegment curr_seg;

    // always add first point to segment
    curr_seg.points.push_back(points[0]);

    // check all next points for time/dist thresholds to determine if they belong to the current segment or a new one
    for (size_t i = 1; i < points.size(); i++) {
        const TrackPoint& prev = curr_seg.points.back();
        const TrackPoint& curr = points[i];

        const double time_diff = std::difftime(curr.timestamp, prev.timestamp);
        const double dist_diff = HaversineDistance(prev.lat, prev.lon, curr.lat, curr.lon);

        if (time_diff >= SEGMENTING_TIME_THRESHOLD_S || dist_diff >= SEGMENTING_DIST_THRESHOLD_M) {

            // add segments to track only if they have more than one point
            if (curr_seg.points.size() > 1) {
                out_track.segments.push_back(std::move(curr_seg));
            }
            else {
                discarded_pts += static_cast<int>(curr_seg.points.size());
            }

            curr_seg = TrackSegment();
        }

        curr_seg.points.push_back(points[i]);
    }

    // add last segment to track if it has more than one point
    if (curr_seg.points.size() > 1) {
        out_track.segments.push_back(std::move(curr_seg));
    }
    else {
        discarded_pts += static_cast<int>(curr_seg.points.size());
    }

    return discarded_pts;
}

/* Reduces track density. Uses density thresholds to remove points that are too close in time or space. Applies to tracks with dense GPX points, like Navionics. */
int MrFileParser::ReduceTrackDensity(Track& track, const Weather& weather)
{
    int discarded_pts = 0;

    // loop over all track segments; for each, reduce geometry points
    for (auto& segment : track.segments) {

        auto& old_points = segment.points;
        std::vector<TrackPoint> new_points;
        new_points.reserve(old_points.size());

        // always keep first point in each segment
        new_points.push_back(old_points.front());

        // check interior points relative to the last point kept in the segment
        for (size_t i = 1; i < (old_points.size() - 1); i++) {
            const TrackPoint& prev = new_points.back();
            const TrackPoint& curr = old_points[i];

            // always keep points with cached weather
            if (weather.Find(curr)) {
                new_points.push_back(curr);
                continue;
            }

            const double time_diff = std::difftime(curr.timestamp, prev.timestamp);
            const double dist_diff = HaversineDistance(prev.lat, prev.lon, curr.lat, curr.lon);

            // remove point only when both density thresholds are not reached
            if ((time_diff < DENSITY_TIME_THRESHOLD_S) && (dist_diff < DENSITY_DIST_THRESHOLD_M)) continue;

            new_points.push_back(curr);
        }

        // always keep last point in each segment
        new_points.push_back(old_points.back());

        // update stats and replace segment with new points
        discarded_pts += static_cast<int>(old_points.size() - new_points.size());
        segment.points = std::move(new_points);
    }

    return discarded_pts;
}

int MrFileParser::SamplePoints(Track& track, const Weather& weather, int& cached_count)
{
    auto& sampled_points = track.sampled_points;

    // loop over all track segments
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& seg = track.segments[segment_idx];
        const size_t n = seg.points.size();

        // always select first point in segment
        sampled_points.push_back({segment_idx, 0});
        if (weather.Find(seg.points[0])) ++cached_count;

        // loop over interior points; keep weather cache points, deduplicate prev points with no cache
        for (size_t i = 1; i < (n - 1); i++) {

            const auto& curr_pt = seg.points[i];

            // check if current point has saved weather cache
            if (weather.Find(curr_pt)) {
                const auto& prev_sample = sampled_points.back();

                if (prev_sample.point_idx != 0) {
                    const auto& prev_pt = seg.points[prev_sample.point_idx];

                    // check if prev point has saved weather cache;
                    // if not, deduplicate on half time/distance thresholds
                    if (!weather.Find(prev_pt)) {
                        const double time_diff = std::difftime(curr_pt.timestamp, prev_pt.timestamp);
                        const double dist_diff = HaversineDistance(prev_pt.lat, prev_pt.lon, curr_pt.lat, curr_pt.lon);

                        if ((time_diff < SAMPLING_TIME_THRESHOLD_S / 2.0) && (dist_diff < SAMPLING_DIST_THRESHOLD_M / 2.0)) {
                            sampled_points.pop_back();
                        }
                    }
                }

                // add current point to sampled list
                sampled_points.push_back({segment_idx, i});
                ++cached_count;
                continue;
            }

            const auto& anchor = seg.points[sampled_points.back().point_idx];

            const double time_diff = std::difftime(curr_pt.timestamp, anchor.timestamp);
            const double dist_diff = HaversineDistance(anchor.lat, anchor.lon, curr_pt.lat, curr_pt.lon);

            // pass if wihtin port thresholds
            if ((time_diff < PORT_TIME_THRESHOLD_S) && (dist_diff < PORT_DIST_THRESHOLD_M)) continue;

            // pass if within sampling thresholds
            if ((time_diff < SAMPLING_TIME_THRESHOLD_S) && (dist_diff < SAMPLING_DIST_THRESHOLD_M)) continue;

            // select point if is outside of both port and sampling thresholds
            sampled_points.push_back({segment_idx, i});
        }

        // deduplicate second to last point if in less than half the sampling thresholds and not cached
        const auto& last_pt = seg.points[n - 1];
        const auto& prev_sample = sampled_points.back();

        if (prev_sample.point_idx != 0) {
            const auto& prev_pt = seg.points[prev_sample.point_idx];

            // continue only when not cached
            if (!weather.Find(prev_pt)) {
                const double time_diff = std::difftime(last_pt.timestamp, prev_pt.timestamp);
                const double dist_diff = HaversineDistance(prev_pt.lat, prev_pt.lon, last_pt.lat, last_pt.lon);

                if ((time_diff < SAMPLING_TIME_THRESHOLD_S / 2.0) && (dist_diff < SAMPLING_DIST_THRESHOLD_M / 2.0)) {
                    sampled_points.pop_back();
                }
            }
        }

        // always select last point in segment
        sampled_points.push_back({segment_idx, n - 1});
        if (weather.Find(last_pt)) ++cached_count;
    }

    return static_cast<int>(sampled_points.size());
}

/* Calculates metrics derived from given track.

    Includes:
    - total distance (m)
    - total time (s)
    - boat speed avg / max / pts (kt)
    - course over ground (°)
    - sun elevation (°)

    Takes:
    - `track` - (in): track to calculate metrics from
    - `out_metrics` (out): metrics to be filled with calculated values
*/
void MrFileParser::CalculateMetrics(const Track& track, Metrics& out_metrics)
{
    if (track.segments.empty()) return;

    out_metrics.segments.resize(track.segments.size()); // resize for segments

    double max_speed = 0.0;
    double total_dist = 0.0;
    double total_time = 0.0;

    // loop over all track segments
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {

        const auto& pts = track.segments[segment_idx].points;
        auto& met_pts = out_metrics.segments[segment_idx].points;

        met_pts.resize(pts.size()); // resize for points

        // loop over all track points
        for (size_t i = 0; i < pts.size(); i++) {

            // get prev / curr /next points with boundary checks
            const auto& prev = pts[(i > 0) ? (i - 1) : i];
            const auto& curr = pts[i];
            const auto& next = pts[(i < (pts.size() - 1)) ? (i + 1) : i];

            const double dist_prev = HaversineDistance(prev.lat, prev.lon, curr.lat, curr.lon);
            const double dist_next = HaversineDistance(curr.lat, curr.lon, next.lat, next.lon);

            const double time_diff = std::difftime(next.timestamp, prev.timestamp);

            // calculate speed : take both prev and next distance divided by their combined time
            const double speed = ConvertSpeedUnit((dist_prev + dist_next) / time_diff, SpeedUnit::MPS, SpeedUnit::KT);
            met_pts[i].speed = speed; // set speed to metrics point

            // calculate course : uses prev and next to get initial bearing (here: difference against north)
            const double course = InitialBearing(prev.lat, prev.lon, next.lat, next.lon);
            met_pts[i].course = course; // set course to metrics point

            // calculate sun elevation : depends only on curr position and time
            met_pts[i].sun_elevation = GetSunElevation(curr.lat, curr.lon, curr.timestamp);

            max_speed = std::max(max_speed, speed);
            total_dist += dist_prev;
        }

        total_time += std::difftime(pts.back().timestamp, pts.front().timestamp);
    }

    // save track metrics
    out_metrics.total_dist = total_dist;
    out_metrics.total_time = total_time;

    out_metrics.speed_avg = ConvertSpeedUnit(total_dist / total_time, SpeedUnit::MPS, SpeedUnit::KT);
    out_metrics.speed_max = max_speed;

    wxLogMessage("MeteoRewind: [GPX] Metrics OK - dist=%.1f km, time=%.1f h, avg=%.2f kt, max=%.2f kt",
        ConvertDistUnit(out_metrics.total_dist, DistUnit::M, DistUnit::KM),
        out_metrics.total_time / 3600.0,
        out_metrics.speed_avg,
        out_metrics.speed_max);
}
