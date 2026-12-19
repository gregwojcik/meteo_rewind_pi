#ifndef MR_TYPES_H
#define MR_TYPES_H

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

#include <wx/string.h>

// clang-format off

/* **************************************** */
/*             Common Types                 */
/* **************************************** */

// `TrackPoint` - represents a single track point
struct TrackPoint {

    double lat = std::numeric_limits<double>::quiet_NaN();
    double lon = std::numeric_limits<double>::quiet_NaN();

    std::time_t timestamp = 0;

    bool operator==(const TrackPoint& other) const
    {
        return (lat == other.lat)
            && (lon == other.lon)
            && (timestamp == other.timestamp);
    }
};

// `PointIndex` - identifies a track point by its segment and point indices
struct PointIndex {

    size_t segment_idx = 0;
    size_t point_idx = 0;

    bool operator==(const PointIndex& other) const
    {
        return (segment_idx == other.segment_idx) && (point_idx == other.point_idx);
    }

    template <typename T>
    const auto& GetPoint(const T& data) const
    {
        return data.segments[segment_idx].points[point_idx];
    }
};

// `TrackSegment` - collection of TrackPoints forming a continuous path
struct TrackSegment {

    std::vector<TrackPoint> points;
};

// `Track` - a single combined route, split into segments by time/distance gaps
struct Track {

    std::vector<TrackSegment> segments;
    std::vector<PointIndex> sampled_points;
};

// `MetricsPoint` - data derived from a single track point; matches `TrackPoint`
struct MetricsPoint {

    double speed  = std::numeric_limits<double>::quiet_NaN();  // kt
    double course = std::numeric_limits<double>::quiet_NaN();  // [0°, 360°)

    double sun_elevation = std::numeric_limits<double>::quiet_NaN();  // [-90°, 90°]
};

// `MetricsSegment` - collection of `MetricsPoint`s; matches `TrackSegment`
struct MetricsSegment {

    std::vector<MetricsPoint> points;
};

// `Metrics` - data derived from the track; computed on process, used for vis; matches `Track`
struct Metrics {

    std::vector<MetricsSegment> segments;

    double total_dist = std::numeric_limits<double>::quiet_NaN();  // m
    double total_time = std::numeric_limits<double>::quiet_NaN();  // s

    double speed_avg = std::numeric_limits<double>::quiet_NaN();  // kt
    double speed_max = std::numeric_limits<double>::quiet_NaN();  // kt
};

// `WeatherData` - interpolated weather parameters for a single track point
struct WeatherData {

    // Historical - atmospheric
    double temperature_2m          = std::numeric_limits<double>::quiet_NaN();  // °C
    double pressure_msl            = std::numeric_limits<double>::quiet_NaN();  // hPa
    double cloud_cover             = std::numeric_limits<double>::quiet_NaN();  // %
    double rain                    = std::numeric_limits<double>::quiet_NaN();  // mm
    double snowfall                = std::numeric_limits<double>::quiet_NaN();  // cm

    // Historical - weather code
    int    weather_code            = -1;                                        // WMO code

    // Historical - wind
    double wind_speed_10m          = std::numeric_limits<double>::quiet_NaN();  // kt
    double wind_direction_10m      = std::numeric_limits<double>::quiet_NaN();  // °
    double wind_gusts_10m          = std::numeric_limits<double>::quiet_NaN();  // kt

    // Marine - waves
    double wave_height             = std::numeric_limits<double>::quiet_NaN();  // m
    double wave_direction          = std::numeric_limits<double>::quiet_NaN();  // °
    double wave_period             = std::numeric_limits<double>::quiet_NaN();  // s
    double wind_wave_height        = std::numeric_limits<double>::quiet_NaN();  // m
    double wind_wave_direction     = std::numeric_limits<double>::quiet_NaN();  // °
    double wind_wave_period        = std::numeric_limits<double>::quiet_NaN();  // s
    double swell_wave_height       = std::numeric_limits<double>::quiet_NaN();  // m
    double swell_wave_direction    = std::numeric_limits<double>::quiet_NaN();  // °
    double swell_wave_period       = std::numeric_limits<double>::quiet_NaN();  // s

    // Marine - ocean
    double sea_surface_temperature = std::numeric_limits<double>::quiet_NaN();  // °C
    double sea_level_height_msl    = std::numeric_limits<double>::quiet_NaN();  // m
    double ocean_current_velocity  = std::numeric_limits<double>::quiet_NaN();  // kt
    double ocean_current_direction = std::numeric_limits<double>::quiet_NaN();  // °
};

// `Weather` - session weather cache keyed by canonical track points
class Weather {
public:
    const WeatherData* Find(const TrackPoint& point) const;
    void Insert(TrackPoint point, WeatherData data);
    std::size_t Size() const { return m_weather.size(); }

private:
    struct PointHash {
        std::size_t operator()(const TrackPoint& point) const;

    private:
        static std::size_t Mix(std::size_t hash);
    };

    // Weather data cache; <K-TrackPoint, V-WeatherData>, hashed with PointHash
    std::unordered_map<TrackPoint, WeatherData, PointHash> m_weather;
};

// `WeatherRecord` - complete weather data associated with a canonical point
struct WeatherRecord {

    TrackPoint  point;
    WeatherData weather;
};


/* **************************************** */
/*            File Operations               */
/* **************************************** */

// `FileOpMode` - file operation types
enum class FileOpMode : std::uint8_t {
    NONE = 0,
    PARSE,
    PROCESS,
    EXPORT
};

// `ExportMode` - geometry source used for GPX export
enum class ExportMode : std::uint8_t {
    NONE = 0,
    SOURCE,
    PROCESSED
};

// `FileError` - errors returned by GPX parser
enum class FileError : std::uint8_t {
    OK = 0,
    ERR,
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

    // Segment/track counts
    int seg_count = 0;
    int trk_count = 0;

    // Time range
    std::time_t time_min = 0;
    std::time_t time_max = 0;
};

// `FileProcessStats` - processing summary after merging all files
struct FileProcessStats {

    // Point counts (pre & post processing)
    int pt_raw     = 0;
    int pt_count   = 0;
    int pt_sampled = 0;
    int pt_cached  = 0;

    // Segment counts
    int seg_count = 0;

    // Rejection reasons
    int r_time_spike   = 0;
    int r_duplicated   = 0;
    int r_trimmed      = 0;
    int r_single_point = 0;
    int r_dense        = 0;
};

// `FileTrack` - a single parsed GPX track with its name and segments
struct FileTrack {
    std::string               name;
    std::vector<TrackSegment> segments;
};

// `FileEntry` - per-file entry managed by the plugin after scanning
struct FileEntry {

    // File identifiers
    int         file_id = 0;
    std::string file_path;

    // File parse result
    std::vector<FileTrack> tracks;
    FileParseStats         stats;
};

// `Files` - container for all files managed by plugin
struct Files {
    std::vector<FileEntry> entries;
};

// `ParseOptions` - input parameters for parse mode
struct ParseOptions {
    std::string path_in;
};

// `ProcessOptions` - input parameters for process mode
struct ProcessOptions {

    std::vector<int> file_ids;

    std::time_t trim_min = 0;
    std::time_t trim_max = 0;
};

// `ExportOptions` - input parameters for export mode
struct ExportOptions {

    // Export source (source/processed track)
    ExportMode mode = ExportMode::NONE;

    std::vector<int> file_ids;

    std::string path_out;

    // Export options
    std::string track_name;
    bool add_weather = false;
};

// `FileRequest` - parameters passed to the file worker
struct FileRequest {

    // File operation mode (parse/process/export)
    FileOpMode mode = FileOpMode::NONE;

    // Operation inputs
    ParseOptions   parse_opts;
    ProcessOptions process_opts;
    ExportOptions  export_opts;

    // Pointers to data for process & export
    const Files* files = nullptr;
    const Track* track = nullptr;
    const Weather* weather = nullptr;
};

// `FileResult` - complete result transferred from file worker to the main thread
struct FileResult {

    // operation outcome
    FileOpMode mode = FileOpMode::NONE;
    FileError error = FileError::ERR;

    // parse result
    FileEntry entry;
    // FileParseStats parse_stats; // already in entry.stats
    std::vector<WeatherRecord> weather;

    // process result
    Track track;
    Metrics metrics;
    FileProcessStats process_stats;
};


/* **************************************** */
/*            Fetch Operations              */
/* **************************************** */

// `FetchError` - errors returned by API fetcher
enum class FetchError : std::uint8_t {
    OK = 0,
    ERR,
    ERR_PARTIAL,
    ERR_ALL_FAILED,
    ERR_CONNECTION,
    ERR_CANCELLED,
    ERR_INTERNAL
};

// `FetchRequest` - parameters for a fetch operation
struct FetchRequest {

    std::vector<TrackPoint> points;
};

// `DataFetchStats` - statistics of API fetching operation
struct DataFetchStats {

    // point counts
    int pt_total = 0;

    // fetch results
    int pt_ok  = 0;
    int pt_err = 0;

    // failure reasons
    int  f_curl  = 0;
    int  f_http  = 0;
    int  f_parse = 0;

    // fatal curl_multi failure for the current fetch operation
    bool f_multi = false;
};

// `FetchResult` - result payload transferred from worker to main thread once at the end of fetch
struct FetchResult {

    FetchError error = FetchError::ERR;
    DataFetchStats stats;
};


/* **************************************** */
/*           Visualization Types            */
/* **************************************** */

// `ScalarParam` - visualization parameter for scalar data, should be used with `SCALAR_PARAMS` registry
enum class ScalarParam : std::uint8_t {
    NONE = 0,
    TEMPERATURE,
    WIND_SPEED,
    WIND_GUSTS,
    SEA_LEVEL_PRESSURE,
    CLOUD_COVER,
    RAIN,
    SNOWFALL,
    WAVE_HEIGHT,
    WAVE_PERIOD,
    WIND_WAVE_HEIGHT,
    WIND_WAVE_PERIOD,
    SWELL_WAVE_HEIGHT,
    SWELL_WAVE_PERIOD,
    SEA_SURFACE_TEMPERATURE,
    SEA_LEVEL_HEIGHT_MSL,
    OCEAN_CURRENT_VELOCITY,
    BOAT_SPEED,
    WIND_ANGLE,
    SUN_ELEVATION,
};

// `VectorParam` - visualization parameter for vector data, should be used with `VECTOR_PARAMS` registry
enum class VectorParam : std::uint8_t {
    NONE = 0,
    WIND,
    WAVE,
    WIND_WAVE,
    SWELL,
    OCEAN_CURRENT,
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

    // viewport data; updated on viewport change
    float x = 0.0f;
    float y = 0.0f;
    float normal_x = 0.0f;
    float normal_y = 0.0f;

    // scalar data; updated on scalar param selection or weather change
    std::array<VisColor, 2> scalar_colors = { VisColor{ 255, 255, 255, 255 }, VisColor{ 255, 255, 255, 255 } };
};

// `VisSample` - vector and symbol data for a single sampled point; follows `Track::sampled_points`
struct VisSample {

    PointIndex index;

    // vector data; updated on vector param selection or weather change
    double vector_dir      = std::numeric_limits<double>::quiet_NaN();
    int    vector_icon_idx = -1;

    // symbol data; updated on symbol param selection or weather change
    int    symbol_icon_idx = -1;

    // selection status for rendering; updated on selection change (spacing and overlap detection)
    bool   is_selected = false;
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

// `VisTrack` - prepared visualization data for entire `Track`; updated after track, param selection or viewport change
struct VisTrack {

    // ordered list of segments for rendering
    std::vector<VisSegment> segments;

    // sampled points with vector and symbol data; used for icons, progress points and hit testing
    std::vector<VisSample> samples;

    // min/max values for current scalar params
    std::array<double, 2> scalar_min_vals = { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN() };
    std::array<double, 2> scalar_max_vals = { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN() };
};

// `VisParamDef` - definition entry for a visualization parameter
template <typename T>
struct VisParamDef {
    T             id;
    const wxChar* label;
};

// `SCALAR_PARAMS` - registry for scalar visualization parameters
inline const VisParamDef<ScalarParam> SCALAR_PARAMS[] = {
    { ScalarParam::NONE,                    wxT("(None)")               },
    { ScalarParam::TEMPERATURE,             wxT("Temperature (Air)")    },
    { ScalarParam::SEA_SURFACE_TEMPERATURE, wxT("Temperature (Sea)")    },
    { ScalarParam::WIND_SPEED,              wxT("Wind Speed")           },
    { ScalarParam::WIND_GUSTS,              wxT("Wind Gusts")           },
    { ScalarParam::SEA_LEVEL_PRESSURE,      wxT("Pressure (Sea)")       },
    { ScalarParam::CLOUD_COVER,             wxT("Cloud Cover")          },
    { ScalarParam::RAIN,                    wxT("Rain")                 },
    { ScalarParam::SNOWFALL,                wxT("Snow")                 },
    { ScalarParam::WAVE_HEIGHT,             wxT("Wave Height (All)")    },
    { ScalarParam::WAVE_PERIOD,             wxT("Wave Period (All)")    },
    { ScalarParam::WIND_WAVE_HEIGHT,        wxT("Wind Wave Height")     },
    { ScalarParam::WIND_WAVE_PERIOD,        wxT("Wind Wave Period")     },
    { ScalarParam::SWELL_WAVE_HEIGHT,       wxT("Swell Wave Height")    },
    { ScalarParam::SWELL_WAVE_PERIOD,       wxT("Swell Wave Period")    },
    { ScalarParam::SEA_LEVEL_HEIGHT_MSL,    wxT("Sea Level (MSL)")      },
    { ScalarParam::OCEAN_CURRENT_VELOCITY,  wxT("Ocean Current (Vel.)") },
    { ScalarParam::BOAT_SPEED,              wxT("Boat Speed")           },
    { ScalarParam::WIND_ANGLE,              wxT("Wind Angle")           },
    { ScalarParam::SUN_ELEVATION,           wxT("Sun Elevation")        },
};

// `VECTOR_PARAMS` - registry for vector visualization parameters
inline const VisParamDef<VectorParam> VECTOR_PARAMS[] = {
    { VectorParam::NONE,          wxT("(None)")        },
    { VectorParam::WIND,          wxT("Wind")          },
    { VectorParam::WAVE,          wxT("Waves (All)")   },
    { VectorParam::WIND_WAVE,     wxT("Wind Wave")     },
    { VectorParam::SWELL,         wxT("Swell Wave")    },
    { VectorParam::OCEAN_CURRENT, wxT("Ocean Current") },
};

// `VisParams` - current visualization parameter selections
struct VisParams {
    ScalarParam scalar1      = ScalarParam::NONE;
    ScalarParam scalar2      = ScalarParam::NONE;
    VectorParam vector       = VectorParam::NONE;
    bool        weather_code = false;

    size_t GetScalarCount() const { return static_cast<size_t>(scalar1 != ScalarParam::NONE) + static_cast<size_t>(scalar2 != ScalarParam::NONE); }
    size_t GetVectorCount() const { return static_cast<size_t>(vector != VectorParam::NONE); }
    size_t GetSymbolCount() const { return static_cast<size_t>(weather_code); }
};

#endif  // MR_TYPES_H
