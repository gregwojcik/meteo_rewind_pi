#ifndef MR_GLOBALS_H
#define MR_GLOBALS_H

// Toolbar icon constants
constexpr int TOOLBAR_PLUGIN_POSITION = -1;
constexpr int PLUGIN_ICON_SIZE = 64;

// Constants for timers
constexpr int ZOOM_TIMER_DELAY_MS = 150;
constexpr int PROCESS_TIMER_INTERVAL_MS = 1000;

// Constants for icons
constexpr int PARAM_ICON_SIZE = 24;

// Constants for file parser
constexpr size_t MAX_FILE_COUNT = 10;

// Constants for weather fetcher
constexpr int FETCH_POOL_SIZE = 4;

// Constants for unit conversions
constexpr double PI = 3.14159265358979323846; // NOLINT(misc-confusable-identifiers)
constexpr double DEG_TO_RAD = PI / 180.0;
constexpr double RAD_TO_DEG = 180.0 / PI;
constexpr double EARTH_RADIUS_M = 6371000.0;

// Constants for sampling (base + port)
constexpr double SAMPLING_TIME_THRESHOLD_S = 3600.0; // 1 hour
constexpr double SAMPLING_DIST_THRESHOLD_M = 9000.0; // 9 km
constexpr double PORT_TIME_THRESHOLD_S = 43200.0;    // 12 hours
constexpr double PORT_DIST_THRESHOLD_M = 463.0;      // 0.25 nautical miles

// Constants for segmenting
constexpr double SEGMENTING_TIME_THRESHOLD_S = 14400.0; // 4 hours
constexpr double SEGMENTING_DIST_THRESHOLD_M = 18000.0; // 18 km

// Constants for density reduction
constexpr double DENSITY_TIME_THRESHOLD_S = 30.0; // 30 seconds
constexpr double DENSITY_DIST_THRESHOLD_M = 24.0; // 24 meters

// Constants for sun events (sun elevation in degrees, lower limits)
constexpr double SUN_DAY_LIMIT_DEG = -0.833;                  // sunrise/sunset
constexpr double SUN_CIVIL_TWILIGHT_LIMIT_DEG = -6.0;         // civil dawn/dusk
constexpr double SUN_NAUTICAL_TWILIGHT_LIMIT_DEG = -12.0;     // nautical dawn/dusk
constexpr double SUN_ASTRONOMICAL_TWILIGHT_LIMIT_DEG = -18.0; // astronomical dawn/dusk

// Compass labels (clockwise from north, each 22.5°)
constexpr const char* COMPASS_LABELS[] = {
    "N", "NNE", "NE", "ENE",
    "E", "ESE", "SE", "SSE",
    "S", "SSW", "SW", "WSW",
    "W", "WNW", "NW", "NNW"};

// Constants for time calculations
constexpr size_t MINUTE_SEC = 60;
constexpr size_t HOUR_SEC = 3600;
constexpr size_t DAY_SEC = 86400;

// UTC offsets (in minutes) available for time display; ascending, real-world only
constexpr int UTC_OFFSETS_MINS[] = {
    -720, -660, -600, -570, -540, -480, -420, -360, -300, -240, -210, -180, -150, -120, -60,
    0,
    60, 120, 180, 210, 240, 270, 300, 330, 345, 360, 390, 420, 480, 525, 540, 570, 600, 630, 660, 720, 765, 780, 825, 840};

#endif // MR_GLOBALS_H
