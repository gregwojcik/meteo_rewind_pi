#ifndef _MR_GPX_PARSER_H_
#define _MR_GPX_PARSER_H_

#include "mr_types.h"
#include <string>

// FileError - errors returned by GPX parser
enum class FileError {
    OK = 0,
    FILE_NOT_FOUND,
    XML_MALFORMED,
    NO_TRACKS,
    DUPLICATE_FILE,
    LIMIT_REACHED,
};

// FileScanStats - quick scan to validate file and update UI with basic stats
struct FileScanStats {
    int         tracks_count   = 0;
    int         segments_count = 0;
    int         points_count   = 0;
    std::time_t time_start     = 0;
    std::time_t time_end       = 0;
};

// FileParseStats - full parse to populate tracks and return detailed stats
struct FileParseStats {

    // Point counts
    int points_raw   = 0;
    int points_count = 0;

    // Segment counts
    int segments_count = 0;

    // Track counts
    int tracks_count   = 0;

    // Time range
    std::time_t time_start = 0;
    std::time_t time_end   = 0;

    // Rejection reasons
    int skipped_missing_latlon   = 0;
    int skipped_invalid_coords   = 0;
    int skipped_missing_time     = 0;
    int skipped_time_parse_error = 0;
    int skipped_not_monotonic    = 0;
};

class MrGpxParser {
public:
    // Scan gpx file, return basic stats for UI and check if file is valid
    FileError Scan(const std::string& file_path, FileScanStats& out_stats);

    // Parse gpx file, populate tracks and return stats
    FileError Parse(const std::string& file_path, Tracks& out_tracks, FileParseStats& out_stats);

private:
    // Helper to parse timestamp string to std::time_t
    std::time_t ParseTimestamp(const char* str);
};

#endif  // _MR_GPX_PARSER_H_
