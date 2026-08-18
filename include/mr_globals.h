#ifndef MR_GLOBALS_H
#define MR_GLOBALS_H

class tpicons;

#define meteo_rewind_POSITION -1
#define ID_NONE -1

// needed for ocpndc.cpp to compile. Normally would be in glChartCanvas.cpp
extern float g_GLMinSymbolLineWidth;

// constants for timers
constexpr int ZOOM_TIMER_DELAY_MS = 150;

// constants for icons
constexpr int PARAM_ICON_SIZE = 24;

// constants for file parser
constexpr size_t MAX_FILE_COUNT = 10;

// constants for weather fetcher
constexpr int FETCH_POOL_SIZE = 4;

// constants for unit conversions
constexpr double PI = 3.14159265358979323846;
constexpr double DEG_TO_RAD = PI / 180.0;
constexpr double RAD_TO_DEG = 180.0 / PI;
constexpr double EARTH_RADIUS_M = 6371000.0;

constexpr double MPS_PER_KT = 1852.0 / 3600.0;
constexpr double MPS_PER_MPH = 1609.344 / 3600.0;
constexpr double M_PER_NM = 1852.0;
constexpr double M_PER_MI = 1609.344;
constexpr double M_PER_FT = 0.3048;
constexpr double MM_PER_IN = 25.4;
constexpr double CM_PER_IN = 2.54;
constexpr double HPA_PER_INHG = 33.86389;
constexpr double HPA_PER_MMHG = 1.333224;

// constants for sampling
constexpr double SAMPLING_TIME_THRESHOLD_S = 3600.0; // 1 hour
constexpr double SAMPLING_DIST_THRESHOLD_M = 9000.0; // 9 km

// constants for stationary (port) detection
constexpr double PORT_TIME_THRESHOLD_S = 43200.0; // 12 hours
constexpr double PORT_DIST_THRESHOLD_M = 463.0;   // 0.25 nautical miles

// constants for segmenting
constexpr double SEGMENTING_TIME_THRESHOLD_S = 14400.0; // 4 hours
constexpr double SEGMENTING_DIST_THRESHOLD_M = 18000.0; // 18 km

// constants for time calculations
constexpr size_t HOUR_SEC = 3600;
constexpr size_t DAY_SEC  = 86400;

#endif // MR_GLOBALS_H
