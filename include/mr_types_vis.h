#ifndef _MR_TYPES_VIS_H_
#define _MR_TYPES_VIS_H_

#include <wx/string.h>

#include "mr_types_fetch.h"

// `ScalarParam` - visualization parameter for scalar data, should be used with `SCALAR_PARAMS` registry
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

// `VectorParam` - visualization parameter for vector data, should be used with `VECTOR_PARAMS` registry
enum class VectorParam {
    None = 0,
    Wind,
    Wave,
    WindWave,
    Swell,
    OceanCurrent,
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

// `VECTOR_PARAMS` - registry for vector visualization parameters
inline const VisParamDef<VectorParam> VECTOR_PARAMS[] = {
    { VectorParam::None,         wxT("(None)"),        ApiSource::Any    },
    { VectorParam::Wind,         wxT("Wind"),          ApiSource::Basic  },
    { VectorParam::Wave,         wxT("Waves"),         ApiSource::Marine },
    { VectorParam::WindWave,     wxT("Wind Waves"),    ApiSource::Marine },
    { VectorParam::Swell,        wxT("Swell"),         ApiSource::Marine },
    { VectorParam::OceanCurrent, wxT("Ocean Current"), ApiSource::Marine },
};

// `VisParams` - current visualization parameter selections
struct VisParams {
    ScalarParam scalar1      = ScalarParam::None;
    ScalarParam scalar2      = ScalarParam::None;
    VectorParam vector       = VectorParam::None;
    bool        weather_code = false;
};

#endif  // _MR_TYPES_VIS_H_
