#ifndef _MR_TYPES_H_
#define _MR_TYPES_H_

#include <ctime>
#include <cmath>
#include <limits>
#include <vector>

// WeatherData - interpolated weather parameters for a single track point.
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

// Weather24h - historical weather data for a 24-hour period for a track point.
struct Weather24h {

    std::vector<std::time_t> times;

    // Historical - atmospheric
    std::vector<double> temperature_2m;
    std::vector<double> pressure_msl;
    std::vector<double> cloud_cover;
    std::vector<double> precipitation;
    std::vector<int> weather_code;

    // Historical - wind
    std::vector<double> wind_speed_10m;
    std::vector<double> wind_direction_10m;
    std::vector<double> wind_gusts_10m;

    // Marine - waves
    std::vector<double> wave_height;
    std::vector<double> wave_direction;
    std::vector<double> wave_period;
    std::vector<double> wind_wave_height;
    std::vector<double> wind_wave_direction;
    std::vector<double> swell_wave_height;
    std::vector<double> swell_wave_direction;

    // Marine - currents
    std::vector<double> ocean_current_velocity;
    std::vector<double> ocean_current_direction;

    // UTC offset in seconds from API timezone response or longitude
    int utc_offset_seconds = 0;
};

// TrackPoint - a single GPS point.
struct TrackPoint {

    // Populated by GPX Parser
    size_t      point_id   = 0;
    double      lat        = std::numeric_limits<double>::quiet_NaN();
    double      lon        = std::numeric_limits<double>::quiet_NaN();
    double      elevation  = std::numeric_limits<double>::quiet_NaN();
    std::time_t timestamp  = 0;
    std::string date       = "";
    std::string time       = "";

    // Populated by Network Fetcher
    bool is_land     = false;  
    bool is_relevant = false; 

    // Populated by interpolated API weather data
    WeatherData weather;
    bool        has_weather = false;

    // Populated on user click
    Weather24h  weather_24h;
    bool        has_24h = false;
};

// Track - ordered collection of TrackPoints from a GPX <trk> element. <trkseg> and <trkpt> are flattened.
struct Track {
    std::string name;
    std::vector<TrackPoint> points;
};

// Tracks - container for all tracks from a GPX file.
struct Tracks {
    std::vector<Track> tracks;
};

#endif  // _MR_TYPES_H_
