#ifndef _MR_TYPES_FILE_H_
#define _MR_TYPES_FILE_H_

#include <ctime>
#include <vector>

#include <wx/string.h>

// `FileError` - errors returned by GPX parser
enum class FileError {
    OK = 0,
    FILE_NOT_FOUND,
    XML_MALFORMED,
    NO_TRACKS,
    DUPLICATE_FILE,
    LIMIT_REACHED,
};

// `FileScanStats` - quick scan to validate file and update UI with basic stats
struct FileScanStats {
    int         tracks_count   = 0;
    int         segments_count = 0;
    int         points_count   = 0;
    std::time_t time_start     = 0;
    std::time_t time_end       = 0;
};

// `FileParseStats` - full parse to populate tracks and return detailed stats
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

// `FileEntry` - per-file entry managed by the plugin after scanning
struct FileEntry {
    int           id;                   // id assigned by plugin, used for managing file (removal, check toggle)
    wxString      filepath;             // full path to file  
    FileScanStats scan_res;             // results of quick scan, contains basic stats for UI
    bool          scan_ok    = false;   // flag whether scan was successful
    bool          is_checked = true;    // flag whether file is selected for processing
};

// `Files` - container for all files managed by plugin
struct Files {
    std::vector<FileEntry> entries;
    std::time_t trim_start = 0;
    std::time_t trim_end   = 0;
};

#endif  // _MR_TYPES_FILE_H_
