#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

#include "mr_gpx_parser.h"
#include "tinyxml2.h"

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

    // load XML file
    tinyxml2::XMLDocument doc;
    tinyxml2::XMLError err = doc.LoadFile(file_path.c_str());
    
    if (err != tinyxml2::XML_SUCCESS) {
        wxLogMessage("MeteoRewind [GPX]: cannot open file: %s", file_path.c_str());
        return (err == tinyxml2::XML_ERROR_FILE_NOT_FOUND) ? GpxParseError::FILE_NOT_FOUND : GpxParseError::XML_MALFORMED;
    }

    // get the root <gpx> element
    tinyxml2::XMLElement* root = doc.RootElement();
    if (!root) {
        wxLogMessage("MeteoRewind [GPX]: no root element");
        return GpxParseError::XML_MALFORMED;
    }

    // iterate <trk> -> <trkseg> -> <trkpt>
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

        for (tinyxml2::XMLElement* seg = trk->FirstChildElement("trkseg"); seg; seg = seg->NextSiblingElement("trkseg"))
        {
            for (tinyxml2::XMLElement* trkpt = seg->FirstChildElement("trkpt"); trkpt; trkpt = trkpt->NextSiblingElement("trkpt"))
            {
                TrackPoint point;

                // <lat> / <lon>
                point.lat = atof(trkpt->Attribute("lat"));
                point.lon = atof(trkpt->Attribute("lon"));

                // <ele>
                tinyxml2::XMLElement* ele = trkpt->FirstChildElement("ele");
                
                if (ele && ele->GetText()) {
                    point.elevation = atof(ele->GetText());
                }

                // <time>
                tinyxml2::XMLElement* time_el = trkpt->FirstChildElement("time");
                
                if (time_el && time_el->GetText()) {
                    const char* time_str = time_el->GetText();
                    point.timestamp = ParseTimestamp(time_str);
                    
                    // extract date and time from <time>
                    if (point.timestamp != 0) {
                        std::string raw_time(time_str);
                        
                        if (raw_time.length() >= 16) {
                            point.date = raw_time.substr(0, 10); // "YYYY-MM-DD"
                            point.time = raw_time.substr(11, 5); // "HH:MM"
                        }
                    }
                }

                // set point id as current size of track.points
                point.point_id = track.points.size();

                // add point to track
                track.points.push_back(point);
            }
        }

        // add track to tracks if it's not empty
        if (!track.points.empty()) {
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
