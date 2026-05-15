#ifndef _MR_GPX_PARSER_H_
#define _MR_GPX_PARSER_H_

#include "mr_types.h"
#include <string>

// GpxParseError - runtime errors returned by GPX parser
enum class GpxParseError {
    OK = 0,
    FILE_NOT_FOUND,
    XML_MALFORMED,
    NO_TRACKS,
};

// GpxParseStats - statistics of single GPX file parsing
struct GpxParseStats {

    // Point counts
    int points_raw   = 0;
    int points_count = 0;

    // Segment counts
    int segments_count = 0;

    // Track counts
    int tracks_count   = 0;

    // Rejection reasons
    int skipped_missing_latlon   = 0;
    int skipped_invalid_coords   = 0;
    int skipped_missing_time     = 0;
    int skipped_time_parse_error = 0;
    int skipped_not_monotonic    = 0;
};

class MrGpxParser {
public:
    // parse gpx file, populate tracks and return stats
    GpxParseError Parse(const std::string& file_path, Tracks& out_tracks, GpxParseStats& out_stats);

private:
    // helper to parse timestamp string to std::time_t
    std::time_t ParseTimestamp(const char* str);
};

#endif  // _MR_GPX_PARSER_H_
