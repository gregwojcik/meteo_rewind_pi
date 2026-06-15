#ifndef _MR_TYPES_VIS_H_
#define _MR_TYPES_VIS_H_

#include <wx/string.h>

// `ApiSource` - categorizes parameters by their API source for UI filtering
enum class ApiSource {
    Any,
    Basic, // Open-Meteo Historical Weather API (/v1/archive)
    Marine // Open-Meteo Marine API (/v1/marine)
};

// `ScalarParam` - visualization parameter for scalar data, should be used with `ScalarParams` registry
enum class ScalarParam {
    None = 0,
    Temperature,
    WindSpeed,
    WindGusts,
    SeaLevelPressure,
    CloudCover,
    Precipitation,
    WaveHeight,
    WavePeriod,
    WindWaveHeight,
    SwellWaveHeight,
    OceanCurrentVelocity,
};

// `VectorParam` - visualization parameter for vector data, should be used with `VectorParams` registry
enum class VectorParam {
    None = 0,
    WindDirection,
    WaveDirection,
    WindWaveDirection,
    SwellWaveDirection,
    OceanCurrentDirection,
};

// `ScalarParams` - definition entry for a scalar visualization parameter
struct ScalarParams {
    ScalarParam   id;
    const wxChar* label;
    ApiSource     source;
};

// `VectorParams` - definition entry for a vector visualization parameter
struct VectorParams {
    VectorParam   id;
    const wxChar* label;
    ApiSource     source;
};

// `SCALAR_PARAMS` - registry for scalar visualization parameters
inline const ScalarParams SCALAR_PARAMS[] = {
    { ScalarParam::None,                 wxT("(None)"),                 ApiSource::Any    },
    { ScalarParam::Temperature,          wxT("Temperature"),            ApiSource::Basic  },
    { ScalarParam::WindSpeed,            wxT("Wind Speed"),             ApiSource::Basic  },
    { ScalarParam::WindGusts,            wxT("Wind Gusts"),             ApiSource::Basic  },
    { ScalarParam::SeaLevelPressure,     wxT("Sea Level Pressure"),     ApiSource::Basic  },
    { ScalarParam::CloudCover,           wxT("Cloud Cover"),            ApiSource::Basic  },
    { ScalarParam::Precipitation,        wxT("Precipitation"),          ApiSource::Basic  },
    { ScalarParam::WaveHeight,           wxT("Wave Height"),            ApiSource::Marine },
    { ScalarParam::WavePeriod,           wxT("Wave Period"),            ApiSource::Marine },
    { ScalarParam::WindWaveHeight,       wxT("Wind Wave Height"),       ApiSource::Marine },
    { ScalarParam::SwellWaveHeight,      wxT("Swell Wave Height"),      ApiSource::Marine },
    { ScalarParam::OceanCurrentVelocity, wxT("Ocean Current Velocity"), ApiSource::Marine },
};
inline const int SCALAR_PARAMS_COUNT = sizeof(SCALAR_PARAMS) / sizeof(SCALAR_PARAMS[0]);

// `VECTOR_PARAMS` - registry for vector visualization parameters
inline const VectorParams VECTOR_PARAMS[] = {
    { VectorParam::None,                  wxT("(None)"),                  ApiSource::Any    },
    { VectorParam::WindDirection,         wxT("Wind Direction"),          ApiSource::Basic  },
    { VectorParam::WaveDirection,         wxT("Wave Direction"),          ApiSource::Marine },
    { VectorParam::WindWaveDirection,     wxT("Wind Wave Direction"),     ApiSource::Marine },
    { VectorParam::SwellWaveDirection,    wxT("Swell Wave Direction"),    ApiSource::Marine },
    { VectorParam::OceanCurrentDirection, wxT("Ocean Current Direction"), ApiSource::Marine },
};
inline const int VECTOR_PARAMS_COUNT = sizeof(VECTOR_PARAMS) / sizeof(VECTOR_PARAMS[0]);

// `VisParams` - current visualization parameter selections
struct VisParams {
    ScalarParam scalar1      = ScalarParam::None;
    ScalarParam scalar2      = ScalarParam::None;
    VectorParam vector       = VectorParam::None;
    bool        weather_code = false;
};

#endif  // _MR_TYPES_VIS_H_
