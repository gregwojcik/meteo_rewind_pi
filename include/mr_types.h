#ifndef MR_TYPES_H
#define MR_TYPES_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <wx/string.h>


/* **************************************** */
/*             Common Types                 */
/* **************************************** */

// `UnitPreset` - predefined sets of user-facing units
enum class UnitPreset {
    Nautical,
    Metric,
    Imperial,
    Custom
};

// `TempUnit` - supported temperature units
enum class TempUnit {
    CELSIUS,
    FAHRENHEIT
};

// `SpeedUnit` - supported speed units
enum class SpeedUnit {
    KMPH,
    MPS,
    KT,
    MPH
};

// `DistUnit` - supported horizontal distance units
enum class DistUnit {
    M,
    KM,
    NM,
    MI
};

// `HeightUnit` - supported vertical length units
enum class HeightUnit {
    M,
    FT
};

// `RainUnit` - supported rainfall units
enum class RainUnit {
    MM,
    INCH
};

// `SnowUnit` - supported snowfall units
enum class SnowUnit {
    CM,
    INCH
};

// `PressUnit` - supported atmospheric pressure units
enum class PressUnit {
    HPA,
    INHG,
    MMHG
};

// `ApiSource` - API source selected for a fetch request and visualization
enum class ApiSource {
    Any,
    Basic,
    Marine
};


/* **************************************** */
/*             Weather Data                 */
/* **************************************** */

// `WeatherData` - interpolated weather parameters for a single track point
struct WeatherData {

    // Historical - atmospheric
    double temperature_2m          = std::numeric_limits<double>::quiet_NaN();  // deg C
    double pressure_msl            = std::numeric_limits<double>::quiet_NaN();  // hPa
    double cloud_cover             = std::numeric_limits<double>::quiet_NaN();  // %
    double rain                    = std::numeric_limits<double>::quiet_NaN();  // mm
    double snowfall                = std::numeric_limits<double>::quiet_NaN();  // cm

    // Historical - weather code
    int    weather_code            = -1;                                        // WMO code
    int    is_day                  = -1;                                        // 0/1 flag

    // Historical - wind
    double wind_speed_10m          = std::numeric_limits<double>::quiet_NaN();  // kt
    double wind_direction_10m      = std::numeric_limits<double>::quiet_NaN();  // deg
    double wind_gusts_10m          = std::numeric_limits<double>::quiet_NaN();  // kt

    // Marine - waves
    double wave_height             = std::numeric_limits<double>::quiet_NaN();  // m
    double wave_direction          = std::numeric_limits<double>::quiet_NaN();  // deg
    double wave_period             = std::numeric_limits<double>::quiet_NaN();  // s
    double wind_wave_height        = std::numeric_limits<double>::quiet_NaN();  // m
    double wind_wave_direction     = std::numeric_limits<double>::quiet_NaN();  // deg
    double wind_wave_period        = std::numeric_limits<double>::quiet_NaN();  // s
    double swell_wave_height       = std::numeric_limits<double>::quiet_NaN();  // m
    double swell_wave_direction    = std::numeric_limits<double>::quiet_NaN();  // deg
    double swell_wave_period       = std::numeric_limits<double>::quiet_NaN();  // s

    // Marine - ocean
    double sea_surface_temperature = std::numeric_limits<double>::quiet_NaN();  // deg C
    double sea_level_height_msl    = std::numeric_limits<double>::quiet_NaN();  // m
    double ocean_current_velocity  = std::numeric_limits<double>::quiet_NaN();  // kt
    double ocean_current_direction = std::numeric_limits<double>::quiet_NaN();  // deg
};

// `TrackPoint` - a single GPS point
struct TrackPoint {

    // Populated by GPX Parser
    double      lat        = std::numeric_limits<double>::quiet_NaN();
    double      lon        = std::numeric_limits<double>::quiet_NaN();
    std::time_t timestamp  = 0;

    // Populated by Network Fetcher
    bool is_land     = false;
    bool is_relevant = false;
    int  utc_offset_seconds = 0;

    // Populated by Network Fetcher, indicates if weather/meteogram data is complete for this point
    bool is_weather_complete = false;
    bool is_meteogram_complete = false;

    // Populated by interpolated API weather data (empty = no data)
    std::optional<WeatherData> weather;

    // Populated on user click for meteogram charts (empty = not fetched)
    std::vector<WeatherData> meteogram;
};

// `TrackSegment` - an ordered collection of TrackPoints forming a continuous path
struct TrackSegment {
    std::vector<TrackPoint> points;
};

// `Track` - a single combined route, split into segments by time/distance gaps
struct Track {
    std::vector<TrackSegment> segments;

    // Number of points marked as relevant, used for visualization & estimates, updated after sampling
    int relevant_count = 0;
};

// `TrackPointIndex` - identifies a track point by its segment and point indices
struct TrackPointIndex {
    size_t segment_idx = 0;
    size_t point_idx = 0;

    bool operator==(const TrackPointIndex& other) const
    {
        return (segment_idx == other.segment_idx) && (point_idx == other.point_idx);
    }
};


/* **************************************** */
/*            File Operations               */
/* **************************************** */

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


/* **************************************** */
/*            Fetch Operations              */
/* **************************************** */

// `FetchMode` - determines the fetch strategy used by WorkerThread
enum class FetchMode {
    Track,
    Meteogram
};

// `FetchError` - errors returned by API fetcher
enum class FetchError {
    OK = 0,
    ERR_PARTIAL_FETCH,
    ERR_ALL_FAILED,
    ERR_CONNECTION,
    ERR_CANCELLED,
    ERR_INTERNAL
};

// `FetchPoint` - a single point scheduled for API fetch; built by the controller
struct FetchPoint {

    // track point index used to update the model
    TrackPointIndex index;

    // point data for URL
    double      lat;
    double      lon;
    std::time_t timestamp;
};

// `FetchRequest` - parameters for a fetch operation
struct FetchRequest {

    FetchMode mode;

    // APIs to query, in requested fetch order
    std::vector<ApiSource> sources;

    // points to process; for Meteogram mode contains exactly one point
    std::vector<FetchPoint> points;
};

// `DataFetchStats` - statistics of API fetching operation
struct DataFetchStats {

    // point counts
    int pt_total = 0;

    // fetch results
    int fetch_success = 0;
    int fetch_partial = 0;
    int fetch_failed  = 0;

    // failure reasons
    int  f_curl  = 0;
    int  f_http  = 0;
    int  f_parse = 0;

    // fatal curl_multi failure for the current fetch operation
    bool f_multi = false;
};

// `FetchPayload` - payload transferred from worker to main thread for every fetched point
struct FetchPayload {

    // track point index in the track
    TrackPointIndex index;

    // weather/meteogram completeness state for the point (empty = not fetched)
    std::optional<bool> is_weather_complete;
    std::optional<bool> is_meteogram_complete;

    // interpolated weather for the point (empty if not present)
    std::optional<WeatherData> weather;

    // meteogram data for charts (empty if not present)
    std::vector<WeatherData> meteogram;
};

// `FetchResult` - result payload transferred from worker to main thread once at the end of fetch
struct FetchResult {

    FetchMode mode;

    FetchError error;

    DataFetchStats stats;
};


/* **************************************** */
/*           Visualization Types            */
/* **************************************** */

// `ScalarParam` - visualization parameter for scalar data, should be used with `SCALAR_PARAMS` registry
enum class ScalarParam {
    None = 0,
    Temperature,
    WindSpeed,
    WindGusts,
    SeaLevelPressure,
    CloudCover,
    Rain,
    Snowfall,
    WaveHeight,
    WavePeriod,
    WindWaveHeight,
    WindWavePeriod,
    SwellWaveHeight,
    SwellWavePeriod,
    SeaSurfaceTemperature,
    SeaLevelHeightMSL,
    OceanCurrentVelocity,
};

// `VectorParam` - visualization parameter for vector data, should be used with `VECTOR_PARAMS` registry
enum class VectorParam {
    None = 0,
    Wind,
    Wave,
    WindWave,
    Swell,
    OceanCurrent,
};

// `VisColor` - RGBA color used by visualization renderers
struct VisColor {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};

// `VisGradient` - scalar value and its corresponding gradient color
struct VisGradient {
    double   value = std::numeric_limits<double>::quiet_NaN();
    VisColor color = { 255, 255, 255, 255 };
};

// `VisPoint` - visualization data for a single track point
struct VisPoint {

    // viewport data; updated after viewport change
    double x = 0.0;
    double y = 0.0;
    double normal_x = 0.0;
    double normal_y = 0.0;

    // scalar data; updated after scalar selection or track change
    std::array<VisColor, 2> scalar_colors = { VisColor{ 255, 255, 255, 255 }, VisColor{ 255, 255, 255, 255 } };

    // vector data; updated after vector selection or track change
    double vector_val = std::numeric_limits<double>::quiet_NaN();
    double vector_dir = std::numeric_limits<double>::quiet_NaN();
    int vector_icon_idx = -1;

    // symbol data; updated after symbol selection or track change
    int symbol_icon_idx = -1;

    // point selection after spacing and overlap filtering
    bool is_selected = false;
};

// `VisRange` - continuous range of points with given scalar data availability
struct VisRange {
    size_t first_idx = 0;
    size_t last_idx  = 0;
    bool   has_data  = false;
};

// `VisSegment` - prepared visualization data for one TrackSegment
struct VisSegment {

    // ordered list of points for rendering
    std::vector<VisPoint> points;

    // scalar availability ranges for current scalars
    std::array<std::vector<VisRange>, 2> scalar_ranges;
};

// `VisData` - prepared visualization data for entire `Track`; updated after track, param selection or viewport change
struct VisData {

    // ordered list of segments for rendering
    std::vector<VisSegment> segments;

    // relevant track point indices used for hit testing
    std::vector<TrackPointIndex> relevant_points;

    // min/max values for current scalar params
    std::array<double, 2> scalar_min_vals = { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN() };
    std::array<double, 2> scalar_max_vals = { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN() };
};

// `VisParamDef` - definition entry for a visualization parameter
template <typename T>
struct VisParamDef {
    T             id;
    const wxChar* label;
    ApiSource     source;
};

// `SCALAR_PARAMS` - registry for scalar visualization parameters
inline const VisParamDef<ScalarParam> SCALAR_PARAMS[] = {
    { ScalarParam::None,                  wxT("(None)"),               ApiSource::Any    },
    { ScalarParam::Temperature,           wxT("Temperature (Air)"),    ApiSource::Basic  },
    { ScalarParam::SeaSurfaceTemperature, wxT("Temperature (Sea)"),    ApiSource::Marine },
    { ScalarParam::WindSpeed,             wxT("Wind Speed"),           ApiSource::Basic  },
    { ScalarParam::WindGusts,             wxT("Wind Gusts"),           ApiSource::Basic  },
    { ScalarParam::SeaLevelPressure,      wxT("Pressure (Sea)"),       ApiSource::Basic  },
    { ScalarParam::CloudCover,            wxT("Cloud Cover"),          ApiSource::Basic  },
    { ScalarParam::Rain,                  wxT("Rain"),                 ApiSource::Basic  },
    { ScalarParam::Snowfall,              wxT("Snow"),                 ApiSource::Basic  },
    { ScalarParam::WaveHeight,            wxT("Wave Height (All)"),    ApiSource::Marine },
    { ScalarParam::WavePeriod,            wxT("Wave Period (All)"),    ApiSource::Marine },
    { ScalarParam::WindWaveHeight,        wxT("Wind Wave Height"),     ApiSource::Marine },
    { ScalarParam::WindWavePeriod,        wxT("Wind Wave Period"),     ApiSource::Marine },
    { ScalarParam::SwellWaveHeight,       wxT("Swell Wave Height"),    ApiSource::Marine },
    { ScalarParam::SwellWavePeriod,       wxT("Swell Wave Period"),    ApiSource::Marine },
    { ScalarParam::SeaLevelHeightMSL,     wxT("Sea Level (MSL)"),      ApiSource::Marine },
    { ScalarParam::OceanCurrentVelocity,  wxT("Ocean Current (Vel.)"), ApiSource::Marine },
};

// `VECTOR_PARAMS` - registry for vector visualization parameters
inline const VisParamDef<VectorParam> VECTOR_PARAMS[] = {
    { VectorParam::None,         wxT("(None)"),        ApiSource::Any    },
    { VectorParam::Wind,         wxT("Wind"),          ApiSource::Basic  },
    { VectorParam::Wave,         wxT("Waves (All)"),   ApiSource::Marine },
    { VectorParam::WindWave,     wxT("Wind Wave"),     ApiSource::Marine },
    { VectorParam::Swell,        wxT("Swell Wave"),    ApiSource::Marine },
    { VectorParam::OceanCurrent, wxT("Ocean Current"), ApiSource::Marine },
};

// `VisParams` - current visualization parameter selections
struct VisParams {
    ScalarParam scalar1      = ScalarParam::None;
    ScalarParam scalar2      = ScalarParam::None;
    VectorParam vector       = VectorParam::None;
    bool        weather_code = false;

    size_t GetScalarCount() const { return (scalar1 != ScalarParam::None) + (scalar2 != ScalarParam::None); }
    size_t GetVectorCount() const { return vector != VectorParam::None; }
    size_t GetSymbolCount() const { return weather_code; }
};

#endif  // MR_TYPES_H
