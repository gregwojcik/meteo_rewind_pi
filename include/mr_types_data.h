#ifndef _MR_TYPES_DATA_H_
#define _MR_TYPES_DATA_H_

#include <ctime>
#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

// `WeatherData` - interpolated weather parameters for a single track point
struct WeatherData {

    // Historical - atmospheric
    double temperature_2m          = std::numeric_limits<double>::quiet_NaN();
    double pressure_msl            = std::numeric_limits<double>::quiet_NaN();
    double cloud_cover             = std::numeric_limits<double>::quiet_NaN();
    double precipitation           = std::numeric_limits<double>::quiet_NaN();
    int    weather_code            = -1;

    // Historical - wind
    double wind_speed_10m          = std::numeric_limits<double>::quiet_NaN();
    double wind_direction_10m      = std::numeric_limits<double>::quiet_NaN();
    double wind_gusts_10m          = std::numeric_limits<double>::quiet_NaN();

    // Marine - waves
    double wave_height             = std::numeric_limits<double>::quiet_NaN();
    double wave_direction          = std::numeric_limits<double>::quiet_NaN();
    double wave_period             = std::numeric_limits<double>::quiet_NaN();
    double wind_wave_height        = std::numeric_limits<double>::quiet_NaN();
    double wind_wave_direction     = std::numeric_limits<double>::quiet_NaN();
    double swell_wave_height       = std::numeric_limits<double>::quiet_NaN();
    double swell_wave_direction    = std::numeric_limits<double>::quiet_NaN();

    // Marine - currents
    double ocean_current_velocity  = std::numeric_limits<double>::quiet_NaN();
    double ocean_current_direction = std::numeric_limits<double>::quiet_NaN();
};

// `TrackPoint` - a single GPS point
struct TrackPoint {

    // Populated by GPX Parser
    double      lat        = std::numeric_limits<double>::quiet_NaN();
    double      lon        = std::numeric_limits<double>::quiet_NaN();
    double      elevation  = std::numeric_limits<double>::quiet_NaN();
    std::time_t timestamp  = 0;

    // Populated by Network Fetcher
    bool is_land     = false;
    bool is_relevant = false;
    int  utc_offset_seconds = 0;

    // Populated by interpolated API weather data (nullptr = no data)
    std::unique_ptr<WeatherData> weather;

    // Populated on user click for meteogram charts (empty = not fetched)
    std::vector<WeatherData> meteogram;
};

// `TrackSegment` - an ordered collection of TrackPoints from a single GPX <trkseg> element
struct TrackSegment {
    std::string name;
    std::vector<TrackPoint> points;
};

// `Track` - a named route from a GPX <trk> element, has one or more segments
struct Track {
    std::string name;
    std::vector<TrackSegment> segments;
};

// `Tracks` - top-level container for all tracks parsed from a GPX file
struct Tracks {
    std::vector<Track> tracks;

    // Number of points marked as relevant, used for visualization & estimates, updated after sampling
    int relevant_count = 0;
};

#endif  // _MR_TYPES_DATA_H_
