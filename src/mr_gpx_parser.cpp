#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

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

/* Main function to parse GPX file */
GpxParseError MrGpxParser::Parse(const std::string& file_path, Tracks& out_tracks)
{
    out_tracks.tracks.clear();

    /* Load GPX file and get root element */
    tinyxml2::XMLDocument doc;
    tinyxml2::XMLError err = doc.LoadFile(file_path.c_str());
    
    if (err != tinyxml2::XML_SUCCESS) {
        wxLogMessage("MeteoRewind [GPX]: (!!!) Cannot Open File: %s", file_path.c_str());
        return (err == tinyxml2::XML_ERROR_FILE_NOT_FOUND) ? GpxParseError::FILE_NOT_FOUND : GpxParseError::XML_MALFORMED;
    }

    tinyxml2::XMLElement* root = doc.RootElement();

    if (!root) {
        wxLogMessage("MeteoRewind [GPX]: (!!!) No Root Element in file");
        return GpxParseError::XML_MALFORMED;
    }


    /* Loop 1 - iterates over all <trk> elements */
    for (tinyxml2::XMLElement* trk = root->FirstChildElement("trk"); trk; trk = trk->NextSiblingElement("trk"))
    {
        Track track;

        // get track name if available, if not then create based on actual number of tracks
        tinyxml2::XMLElement* name_el = trk->FirstChildElement("name");
        
        if (name_el && name_el->GetText()) {
            track.name = name_el->GetText();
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

                // --- <lat> / <lon> ---
                if (trkpt->QueryDoubleAttribute("lat", &point.lat) != tinyxml2::XML_SUCCESS ||
                    trkpt->QueryDoubleAttribute("lon", &point.lon) != tinyxml2::XML_SUCCESS) {
                    wxLogWarning("MeteoRewind [GPX]: (!) Skipping point : (missing lat/lon)");
                    continue;
                }

                // check if latitude and longitude are valid
                if (!std::isfinite(point.lat) || !std::isfinite(point.lon) ||
                    point.lat < -90.0  || point.lat > 90.0 ||
                    point.lon < -180.0 || point.lon > 180.0) {
                    wxLogWarning("MeteoRewind [GPX]: (!) Skipping point : (invalid coordinates: lat=%f, lon=%f)", point.lat, point.lon);
                    continue;
                }

                // --- <ele> ---
                tinyxml2::XMLElement* ele = trkpt->FirstChildElement("ele");

                if (ele && (ele->QueryDoubleText(&point.elevation) != tinyxml2::XML_SUCCESS)) {
                    wxLogWarning("MeteoRewind [GPX]: No Value : (elevation - leaving as NaN)");
                }

                // --- <time> ---
                tinyxml2::XMLElement* time_el = trkpt->FirstChildElement("time");
                const char* time_str = time_el ? time_el->GetText() : nullptr;

                if (!time_str) {
                    wxLogWarning("MeteoRewind [GPX]: (!) Skipping point : (missing time)");
                    continue;
                }

                point.timestamp = ParseTimestamp(time_str);

                if (point.timestamp == 0) {
                    wxLogWarning("MeteoRewind [GPX]: (!) Skipping point : (time parse error)");
                    continue;
                }

                // add: TrackPoint to segment.points
                segment.points.push_back(std::move(point));
            }

            // add: TrackSegment to track.segments
            track.segments.push_back(std::move(segment));
        }

        // add: Track to out_tracks.tracks - only if track has at least one segment
        if (!track.segments.empty()) {
            out_tracks.tracks.push_back(std::move(track));
        }
    }

    // check if any tracks were loaded
    if (out_tracks.tracks.empty()) {
        wxLogMessage("MeteoRewind [GPX]: no tracks found in file");
        return GpxParseError::NO_TRACKS;
    }

    // log summary
    int total_pts = 0;
    for (const Track& t : out_tracks.tracks)
        total_pts += static_cast<int>(t.points.size());

    wxLogMessage("MeteoRewind [GPX]: loaded %d track(s), %d point(s) from %s",
                 static_cast<int>(out_tracks.tracks.size()),
                 total_pts,
                 file_path.c_str());

    return GpxParseError::OK;
}
