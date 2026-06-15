#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

#include "mr_types_data.h"
#include "mr_globals.h"
#include "mr_gpx_parser.h"

#include "tinyxml2.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

/* Parse timestamp - helper function */
std::time_t MrGpxParser::ParseTimestamp(const char* str)
{
    if (!str) return 0;

    struct tm t = {};
    int matched = sscanf(str, "%d-%d-%dT%d:%d:%d",
                         &t.tm_year, &t.tm_mon, &t.tm_mday,
                         &t.tm_hour, &t.tm_min, &t.tm_sec);

    // TODO: add support for other formats

    if (matched != 6) return 0;

    // adjust read values for struct tm (year from 1900, month from 0)
    t.tm_year -= 1900;
    t.tm_mon  -= 1;

    // convert to UTC epoch for each platform
#ifdef _WIN32
    return _mkgmtime(&t);
#else
    return timegm(&t);
#endif
}

/* Scan GPX file - count elements and extract time range (no Tracks built) */
FileError MrGpxParser::Scan(const std::string& file_path, FileScanStats& out_stats)
{
    tinyxml2::XMLDocument doc;
    tinyxml2::XMLError err = doc.LoadFile(file_path.c_str());

    if (err != tinyxml2::XML_SUCCESS) {
        return (err == tinyxml2::XML_ERROR_FILE_NOT_FOUND) ? FileError::FILE_NOT_FOUND : FileError::XML_MALFORMED;
    }

    tinyxml2::XMLElement* root = doc.RootElement();
    if (!root) {
        return FileError::XML_MALFORMED;
    }

    for (tinyxml2::XMLElement* trk = root->FirstChildElement("trk"); trk; trk = trk->NextSiblingElement("trk"))
    {
        out_stats.tracks_count++;

        for (tinyxml2::XMLElement* seg = trk->FirstChildElement("trkseg"); seg; seg = seg->NextSiblingElement("trkseg"))
        {
            out_stats.segments_count++;

            for (tinyxml2::XMLElement* trkpt = seg->FirstChildElement("trkpt"); trkpt; trkpt = trkpt->NextSiblingElement("trkpt"))
            {
                out_stats.points_count++;

                tinyxml2::XMLElement* time_el = trkpt->FirstChildElement("time");
                const char* time_str = time_el ? time_el->GetText() : nullptr;
                if (!time_str) continue;

                std::time_t ts = ParseTimestamp(time_str);
                if (ts == 0) continue;

                if (out_stats.time_start == 0 || ts < out_stats.time_start) {
                    out_stats.time_start = ts;
                }
                if (ts > out_stats.time_end) {
                    out_stats.time_end = ts;
                }
            }
        }
    }

    if (out_stats.tracks_count == 0) {
        return FileError::NO_TRACKS;
    }

    wxLogMessage("MeteoRewind [GPX]: Scan OK - tracks=%d, segments=%d, points=%d",
                 out_stats.tracks_count, out_stats.segments_count, out_stats.points_count);

    return FileError::OK;
}

/* Main function to parse GPX file */
FileError MrGpxParser::Parse(const std::string& file_path, Tracks& out_tracks, FileParseStats& out_stats)
{
    out_tracks.tracks.clear();

    /* Load GPX file and get root element */
    tinyxml2::XMLDocument doc;
    tinyxml2::XMLError err = doc.LoadFile(file_path.c_str());
    
    if (err != tinyxml2::XML_SUCCESS) {
        wxLogMessage("MeteoRewind [GPX]: (!!!) Cannot Open File: %s", file_path.c_str());
        return (err == tinyxml2::XML_ERROR_FILE_NOT_FOUND) ? FileError::FILE_NOT_FOUND : FileError::XML_MALFORMED;
    }

    tinyxml2::XMLElement* root = doc.RootElement();

    if (!root) {
        wxLogMessage("MeteoRewind [GPX]: (!!!) No Root Element in file");
        return FileError::XML_MALFORMED;
    }


    /* Loop 1 - iterates over all <trk> elements */
    for (tinyxml2::XMLElement* trk = root->FirstChildElement("trk"); trk; trk = trk->NextSiblingElement("trk"))
    {
        Track track;

        // --- <name> ---
        tinyxml2::XMLElement* name_el = trk->FirstChildElement("name");
        const char* raw_name = name_el ? name_el->GetText() : nullptr;
        
        if (raw_name) {
            if (strlen(raw_name) > MAX_TRACK_NAME_LENGTH) {
                wxLogWarning("MeteoRewind [GPX]: Track name too long : %s", raw_name);
                track.name = std::string(raw_name).substr(0, MAX_TRACK_NAME_LENGTH);
            }
            else {
                track.name = raw_name;
            }
        }   
        else {
            track.name = "Track " + std::to_string(out_tracks.tracks.size() + 1);
        }

        /* Loop 2 - iterates over all <trkseg> elements */
        for (tinyxml2::XMLElement* seg = trk->FirstChildElement("trkseg"); seg; seg = seg->NextSiblingElement("trkseg"))
        {
            TrackSegment segment;
            segment.name = "Segment " + std::to_string(track.segments.size() + 1);

            /* Loop 3 - iterates over all <trkpt> elements */
            for (tinyxml2::XMLElement* trkpt = seg->FirstChildElement("trkpt"); trkpt; trkpt = trkpt->NextSiblingElement("trkpt"))
            {
                TrackPoint point;
                out_stats.points_raw++;

                // --- <lat> / <lon> ---
                if (trkpt->QueryDoubleAttribute("lat", &point.lat) != tinyxml2::XML_SUCCESS ||
                    trkpt->QueryDoubleAttribute("lon", &point.lon) != tinyxml2::XML_SUCCESS) {
                    out_stats.skipped_missing_latlon++;
                    continue;
                }

                // check if latitude and longitude are valid
                if (!std::isfinite(point.lat) || !std::isfinite(point.lon) ||
                    point.lat < -90.0  || point.lat > 90.0 ||
                    point.lon < -180.0 || point.lon > 180.0) {
                    out_stats.skipped_invalid_coords++;
                    continue;
                }

                // --- <ele> ---
                tinyxml2::XMLElement* ele = trkpt->FirstChildElement("ele");

                if (ele) {
                    double elevation;
                    if (ele->QueryDoubleText(&elevation) == tinyxml2::XML_SUCCESS) {
                        point.elevation = elevation;
                    }
                }

                // --- <time> ---
                tinyxml2::XMLElement* time_el = trkpt->FirstChildElement("time");
                const char* time_str = time_el ? time_el->GetText() : nullptr;

                if (!time_str) {
                    out_stats.skipped_missing_time++;
                    continue;
                }

                point.timestamp = ParseTimestamp(time_str);

                if (point.timestamp == 0) {
                    out_stats.skipped_time_parse_error++;
                    continue;
                }

                // check for monotonic timestamp
                if (!segment.points.empty()) {
                    if (point.timestamp <= segment.points.back().timestamp) {
                        out_stats.skipped_not_monotonic++;
                        continue;
                    }
                }

                // add: TrackPoint to segment.points
                segment.points.push_back(std::move(point));
                out_stats.points_count++;
            }

            // add: TrackSegment to track.segments
            track.segments.push_back(std::move(segment));
            out_stats.segments_count++;
        }

        // add: Track to out_tracks.tracks - only if track has at least one segment
        if (!track.segments.empty()) {
            out_tracks.tracks.push_back(std::move(track));
            out_stats.tracks_count++;
        }
    }

    /* Check if any tracks were loaded */
    if (out_tracks.tracks.empty()) {
        wxLogMessage("MeteoRewind [GPX]: (!!!) No Tracks Found in File");
        return FileError::NO_TRACKS;
    }


    /* Statistics */
    wxLogMessage("MeteoRewind [GPX]: Parsed OK - tracks=%d, segments=%d, points=%d (raw=%d)",
                 out_stats.tracks_count,
                 out_stats.segments_count,
                 out_stats.points_count,
                 out_stats.points_raw
                );

    wxLogMessage("MeteoRewind [GPX]: Skipped: missing_latlon=%d, invalid_coords=%d, missing_time=%d, time_parse_error=%d, not_monotonic=%d",
                 out_stats.skipped_missing_latlon,
                 out_stats.skipped_invalid_coords,
                 out_stats.skipped_missing_time,
                 out_stats.skipped_time_parse_error,
                 out_stats.skipped_not_monotonic
                );

    return FileError::OK;
}
