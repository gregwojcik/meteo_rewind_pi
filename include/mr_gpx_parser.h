#ifndef _MR_GPX_PARSER_H_
#define _MR_GPX_PARSER_H_

#include "mr_types_data.h"
#include "mr_types_file.h"
#include <string>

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
