#ifndef _MR_GPX_PARSER_H_
#define _MR_GPX_PARSER_H_

#include "mr_types.h"
#include <string>

class MrGpxParser {
public:
    bool Parse(const std::string& file_path, Tracks& out_tracks);

private:
    std::time_t ParseTimestamp(const char* str);
};

#endif  // _MR_GPX_PARSER_H_
