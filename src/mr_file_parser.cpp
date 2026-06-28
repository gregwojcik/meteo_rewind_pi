#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

#include "mr_file_parser.h"
#include "mr_globals.h"
#include "mr_utils.h"

#include "tinyxml2.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

FileError MrFileParser::Parse(const std::string& file_path, FileEntry& out_entry)
{
    out_entry.stats = FileParseStats();
    out_entry.points.clear();

    tinyxml2::XMLDocument doc;
    tinyxml2::XMLError err = doc.LoadFile(file_path.c_str());

    // check for file error from tinyxml2
    if (err != tinyxml2::XML_SUCCESS) {
        wxLogMessage("MeteoRewind [GPX]: Parse Failed, File: '%s' - error=%d", file_path, err);
        return (err == tinyxml2::XML_ERROR_FILE_NOT_FOUND) ? FileError::ERR_FILE_NOT_FOUND : FileError::ERR_FILE_MALFORMED;
    }

    // check for root element
    tinyxml2::XMLElement* root = doc.RootElement();
    if (!root) {
        wxLogMessage("MeteoRewind [GPX]: Parse Failed, File: '%s' - missing root element", file_path);
        return FileError::ERR_FILE_MALFORMED;
    }

    /* Loop through all track elements */
    for (tinyxml2::XMLElement* trk = root->FirstChildElement("trk"); trk; trk = trk->NextSiblingElement("trk"))
    {
        for (tinyxml2::XMLElement* trkseg = trk->FirstChildElement("trkseg"); trkseg; trkseg = trkseg->NextSiblingElement("trkseg"))
        {
            for (tinyxml2::XMLElement* trkpt = trkseg->FirstChildElement("trkpt"); trkpt; trkpt = trkpt->NextSiblingElement("trkpt"))
            {
                TrackPoint point;
                out_entry.stats.pt_raw++;

                // <lat> / <lon> & skip invalid points
                if (trkpt->QueryDoubleAttribute("lat", &point.lat) != tinyxml2::XML_SUCCESS ||
                    trkpt->QueryDoubleAttribute("lon", &point.lon) != tinyxml2::XML_SUCCESS) {
                    continue;
                }

                if (!std::isfinite(point.lat) || !std::isfinite(point.lon) ||
                    point.lat < -90.0  || point.lat > 90.0 ||
                    point.lon < -180.0 || point.lon > 180.0) {
                    continue;
                }

                // <time> & skip invalid points, filter time spikes
                tinyxml2::XMLElement* time_el = trkpt->FirstChildElement("time");
                if (!time_el) continue;

                const char* time_str = time_el->GetText();
                if (!time_str) continue;

                point.timestamp = IsoToTimestamp(time_str);
                if (point.timestamp == 0) continue;

                // time spike filtering
                size_t pts = out_entry.points.size();
                if (pts >= 2) {
                    // get two previous timestmps
                    std::time_t t_prev_1 = out_entry.points.back().timestamp;
                    std::time_t t_prev_2 = out_entry.points[pts - 2].timestamp;

                    if (point.timestamp < t_prev_1) {
                        if (point.timestamp > t_prev_2) {
                            // t_prev_1 was a forward spike
                            out_entry.points.pop_back();
                        } else {
                            // current point is a backward spike
                            continue; 
                        }
                    }
                }
                else if (pts == 1) {
                    if (point.timestamp < out_entry.points.back().timestamp) {
                        // current point is a backward spike (forward cannot be detected with just one previous point)
                        continue;
                    }
                }

                // append valid point to list
                out_entry.points.push_back(std::move(point));
            }
        }
    }

    /* Handle errors and stats */

    if (out_entry.points.empty()) {
        wxLogMessage("MeteoRewind [GPX]: Parse Failed, File: '%s' - no valid points found", file_path);
        return FileError::ERR_TRACKS_NOT_FOUND;
    }

    // update basic stats for UI
    out_entry.stats.pt_count = (int)out_entry.points.size();
    out_entry.stats.time_min = out_entry.points.front().timestamp;
    out_entry.stats.time_max = out_entry.points.back().timestamp;

    wxLogMessage("MeteoRewind [GPX]: Parse OK, File: '%s' - points=%d (raw=%d), time=%ld-%ld",
        file_path,
        out_entry.stats.pt_count,
        out_entry.stats.pt_raw,
        out_entry.stats.time_min,
        out_entry.stats.time_max);

    return FileError::OK;
}

FileError MrFileParser::Process(const Files& files_data, Track& out_track, FileProcessStats& out_stats, std::time_t trim_min, std::time_t trim_max)
{
    out_track = Track();
    out_stats = FileProcessStats();

    std::vector<TrackPoint> all_points;

    // get total number of points to reserve memory
    size_t pts = 0;
    for (const auto& entry : files_data.entries) {
        if (entry.is_checked) {
            pts += entry.points.size();
        }
    }
    all_points.reserve(pts);

    // join all points from checked files into flat vector
    for (const auto& entry : files_data.entries) {
        if (!entry.is_checked) continue;
        
        for (const auto& pt : entry.points) {
            TrackPoint p;
            p.lat = pt.lat;
            p.lon = pt.lon;
            p.timestamp = pt.timestamp;
            all_points.push_back(std::move(p));
        }
    }

    out_stats.pt_raw = (int)all_points.size();

    // sort all points by timestamp
    SortPointsByTime(all_points);

    // deduplicate and trim by time range, update stats
    out_stats.r_duplicated = DeduplicatePoints(all_points);
    out_stats.r_trimmed = TrimPointsByTime(all_points, trim_min, trim_max);

    // check if any points remain after processing
    if (all_points.empty()) {
        wxLogMessage("MeteoRewind [GPX]: Process Failed: No points remain after trimming.");
        return FileError::ERR_TRACKS_NOT_FOUND;
    }

    // segment points into `TrackSegments` and discard single-point segments
    out_stats.r_single_point = SegmentPoints(all_points, out_track);

    // check if any segments remain
    if (out_track.segments.empty()) {
        wxLogMessage("MeteoRewind [GPX]: Process Failed: No valid multi-point segments remain.");
        return FileError::ERR_TRACKS_NOT_FOUND;
    }

    // update stats
    out_stats.seg_count = static_cast<int>(out_track.segments.size());
    out_stats.pt_count = static_cast<int>(all_points.size()) - out_stats.r_single_point;

    wxLogMessage("MeteoRewind [GPX]: Process OK - segments=%d, points=%d (raw=%d, r_single_pt=%d, r_trimmed=%d, r_duplicated=%d)",
                 out_stats.seg_count,
                 out_stats.pt_count,
                 out_stats.pt_raw,
                 out_stats.r_single_point,
                 out_stats.r_trimmed,
                 out_stats.r_duplicated);

    return FileError::OK;
}

FileError MrFileParser::Export(const Track& track, const std::string& file_path)
{
    if (track.segments.empty()) {
        wxLogMessage("MeteoRewind [GPX]: Export Failed: No tracks to export.");
        return FileError::ERR_TRACKS_NOT_FOUND;
    }

    tinyxml2::XMLDocument doc;

    // XML declaration
    doc.InsertFirstChild(doc.NewDeclaration("xml version=\"1.0\" encoding=\"UTF-8\""));

    // <gpx> root element
    tinyxml2::XMLElement* gpx = doc.NewElement("gpx");
    gpx->SetAttribute("version", "1.1");
    gpx->SetAttribute("creator", "MeteoRewind");
    gpx->SetAttribute("xmlns", "http://www.topografix.com/GPX/1/1");
    doc.InsertEndChild(gpx);

    tinyxml2::XMLElement* trk = doc.NewElement("trk");

    for (const auto& seg : track.segments) {
        tinyxml2::XMLElement* trkseg = doc.NewElement("trkseg");

        for (const auto& pt : seg.points) {
            tinyxml2::XMLElement* trkpt = doc.NewElement("trkpt");

            // set lat/lon
            trkpt->SetAttribute("lat", pt.lat);
            trkpt->SetAttribute("lon", pt.lon);

            // set timestamp in ISO 8601
            std::string ts = TimestampToIso(pt.timestamp, "%Y-%m-%dT%H:%M:%SZ");
            tinyxml2::XMLElement* time_el = doc.NewElement("time");
            time_el->SetText(ts.c_str());
            trkpt->InsertEndChild(time_el);

            trkseg->InsertEndChild(trkpt);
        }
        trk->InsertEndChild(trkseg);
    }
    gpx->InsertEndChild(trk);

    // save track to file
    tinyxml2::XMLError err = doc.SaveFile(file_path.c_str());

    if (err != tinyxml2::XML_SUCCESS) {
        wxLogMessage("MeteoRewind [GPX]: Export failed: %s", file_path.c_str());
        return FileError::ERR_EXPORT_FAILED;
    }

    wxLogMessage("MeteoRewind [GPX]: Export OK, File: %s", file_path.c_str());

    return FileError::OK;
}

void MrFileParser::SortPointsByTime(std::vector<TrackPoint>& points)
{
    auto compare_by_time = [](const TrackPoint& a, const TrackPoint& b) {
        return a.timestamp < b.timestamp;
    };

    std::sort(points.begin(), points.end(), compare_by_time);
}

int MrFileParser::DeduplicatePoints(std::vector<TrackPoint>& points)
{
    int size_before = (int)points.size();

    auto is_duplicate = [](const TrackPoint& a, const TrackPoint& b) {
        return a.timestamp == b.timestamp;
    };

    auto it = std::unique(points.begin(), points.end(), is_duplicate);
    points.erase(it, points.end());

    return size_before - (int)points.size();
}

int MrFileParser::TrimPointsByTime(std::vector<TrackPoint>& points, std::time_t trim_min, std::time_t trim_max)
{
    int size_before = (int)points.size();

    auto is_outside_range = [&](const TrackPoint& pt) {
        if ((pt.timestamp < trim_min) || (pt.timestamp > trim_max)) {
            return true;
        }
        return false;
    };

    auto it = std::remove_if(points.begin(), points.end(), is_outside_range);
    points.erase(it, points.end());

    return size_before - (int)points.size();
}

int MrFileParser::SegmentPoints(std::vector<TrackPoint>& points, Track& out_track)
{
    if (points.empty()) return 0;

    int discarded_pts = 0;
    TrackSegment curr_seg;

    // always add first point to segment
    curr_seg.points.push_back(std::move(points[0]));

    // check all next points for time/dist thresholds to determine if they belong to the current segment or a new one
    for (size_t i = 1; i < points.size(); i++) {
        const TrackPoint& prev = curr_seg.points.back();
        const TrackPoint& curr = points[i];

        double time_diff = std::difftime(curr.timestamp, prev.timestamp);
        double dist_diff = HaversineDistance(prev.lat, prev.lon, curr.lat, curr.lon);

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

        curr_seg.points.push_back(std::move(points[i]));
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
