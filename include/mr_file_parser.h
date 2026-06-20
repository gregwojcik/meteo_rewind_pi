#ifndef _MR_FILE_PARSER_H_
#define _MR_FILE_PARSER_H_

#include "mr_types_data.h"
#include "mr_types_file.h"
#include <string>

class MrFileParser {
public:
    // Parse a single GPX file into an entry's points and basic stats
    FileError Parse(const std::string& file_path, FileEntry& out_entry);

    // Process checked files: merge, sort, deduplicate, trim, segment into a single Track
    FileError Process(const Files& files_data, Track& out_track, FileProcessStats& out_stats, std::time_t trim_min = 0, std::time_t trim_max = 0);

    // Export track to GPX file
    FileError Export(const Track& track, const std::string& file_path);

private:
    /* Helpers */

    // Sort list of points by timestamp ascending
    void SortPointsByTime(std::vector<TrackPoint>& points);

    // Remove duplicated and non-monotonic points from list, returns number of points removed
    int  DeduplicatePoints(std::vector<TrackPoint>& points);

    // Remove points outside of specified time range, returns number of points removed
    int  TrimPointsByTime(std::vector<TrackPoint>& points, std::time_t trim_min, std::time_t trim_max);

    // Split list of points into segments by specified time and distance, returns number of segments created
    int  SegmentPoints(std::vector<TrackPoint>& points, Track& out_track);
};

#endif  // _MR_FILE_PARSER_H_
