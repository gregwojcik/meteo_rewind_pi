#ifndef _MR_GPX_PARSER_H_
#define _MR_GPX_PARSER_H_

#include "mr_types.h"
#include <string>

enum class GpxParseError {
    OK = 0,
    FILE_NOT_FOUND,
    XML_MALFORMED,
    NO_TRACKS,
};

class MrGpxParser {
public:
    GpxParseError Parse(const std::string& file_path, Tracks& out_tracks, GpxParseStats& out_stats);

private:
    std::time_t ParseTimestamp(const char* str);
};

#endif  // _MR_GPX_PARSER_H_
