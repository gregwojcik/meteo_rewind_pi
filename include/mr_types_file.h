#ifndef _MR_TYPES_FILE_H_
#define _MR_TYPES_FILE_H_

#include <ctime>
#include <vector>
#include <string>

#include "mr_types_data.h"

// `FileError` - errors returned by GPX parser
enum class FileError {
    OK = 0,
    ERR_FILE_NOT_FOUND,
    ERR_FILE_MALFORMED,
    ERR_TRACKS_NOT_FOUND,
    ERR_DUPLICATED_FILE,
    ERR_FILE_LIMIT_REACHED,
    ERR_EXPORT_FAILED,
};

// `FileParseStats` - quick parse to validate file and update UI with basic stats
struct FileParseStats {

    // Point counts (pre & post parsing)
    int pt_raw   = 0;
    int pt_count = 0;

    // Time range
    std::time_t time_min = 0;
    std::time_t time_max = 0;
};

// `FileProcessStats` - processing summary after merging all files
struct FileProcessStats {

    // Point counts (pre & post processing)
    int pt_raw   = 0;
    int pt_count = 0;

    // Segment counts
    int seg_count = 0;

    // Rejection reasons
    int r_duplicated = 0;
    int r_trimmed    = 0;
};

// `FileEntry` - per-file entry managed by the plugin after scanning
struct FileEntry {
    int                     id;         // id assigned by plugin, used for managing file (removal, check toggle)
    std::string             filepath;   // full path to file  
    FileParseStats          stats;      // results of parsing, contains basic stats for UI
    std::vector<TrackPoint> points;     // parsed GPS points
    bool                    is_checked; // flag whether file is selected for processing
};

// `Files` - container for all files managed by plugin
struct Files {
    std::vector<FileEntry> entries;
    std::time_t trim_min = 0;
    std::time_t trim_max = 0;
};

#endif  // _MR_TYPES_FILE_H_
