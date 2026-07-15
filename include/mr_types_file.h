#ifndef _MR_TYPES_FILE_H_
#define _MR_TYPES_FILE_H_

#include <ctime>
#include <string>
#include <vector>

#include "mr_types_data.h"

// `FileOpMode` - file operation types
enum class FileOpMode {
    Parse,
    Process,
    Export
};

// `FileError` - errors returned by GPX parser
enum class FileError {
    OK = 0,
    ERR_FILE_NOT_FOUND,
    ERR_FILE_MALFORMED,
    ERR_TRACKS_NOT_FOUND,
    ERR_DUPLICATED_FILE,
    ERR_FILE_LIMIT_REACHED,
    ERR_OPERATION_IN_PROGRESS,
    ERR_EXPORT_FAILED,
    ERR_OUT_OF_MEMORY,
    ERR_INTERNAL,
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
    int r_duplicated   = 0;
    int r_trimmed      = 0;
    int r_single_point = 0;
};

// `FileEntry` - per-file entry managed by the plugin after scanning
struct FileEntry {
    int                     id = 0;     // id assigned by plugin, used for managing file (removal, check toggle)
    std::string             filepath;   // full path to file  
    FileParseStats          stats;      // results of parsing, contains basic stats for UI
    std::vector<TrackPoint> points;     // parsed GPS points
    bool                    is_checked = true; // flag whether file is selected for processing
};

// `Files` - container for all files managed by plugin
struct Files {
    std::vector<FileEntry> entries;
};

// `FileRequest` - parameters passed to the file worker
struct FileRequest {

    // operation mode (Parse & Process - async, Export - sync)
    FileOpMode mode;

    // parse input
    std::string file_path;

    // process input
    const Files* files = nullptr;
    std::time_t trim_min = 0;
    std::time_t trim_max = 0;
};

// `FileResult` - complete result transferred from file worker to the main thread
struct FileResult {

    // operation outcome
    FileOpMode mode;
    FileError error;

    // parse result
    FileEntry entry;
    // FileParseStats parse_stats; // already in entry.stats

    // process result
    Track track;
    FileProcessStats process_stats;
};

#endif  // _MR_TYPES_FILE_H_
