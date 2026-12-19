#include <cmath>
#include <iterator>

#include <wx/filename.h>
#include <wx/image.h>
#include <wx/log.h>

#include "ocpn_plugin.h"

#include "mr_globals.h"
#include "mr_img_engine.h"

#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>
#include <GL/glext.h>

namespace {

/* **************************************** */
/*               File Paths                 */
/* **************************************** */

constexpr const char* WIND_ARROW_FILES[] = {
    "wind_0.svg",
    "wind_2.svg",
    "wind_5.svg",
    "wind_10.svg",
    "wind_15.svg",
    "wind_20.svg",
    "wind_25.svg",
    "wind_30.svg",
    "wind_35.svg",
    "wind_40.svg",
    "wind_45.svg",
    "wind_50.svg",
    "wind_55.svg",
    "wind_60.svg",
    "wind_65.svg",
    "wind_70.svg",
    "wind_75.svg",
    "wind_80.svg",
    "wind_85.svg",
    "wind_90.svg",
    "wind_95.svg",
    "wind_100.svg",
    "wind_inf.svg",
};

constexpr const char* WAVE_ARROW_FILES[] = {
    "wave_0.svg",
    "wave_1.svg",
    "wave_2.svg",
    "wave_3.svg",
    "wave_4.svg",
    "wave_6.svg",
    "wave_8.svg",
    "wave_inf.svg",
};

constexpr const char* CURR_ARROW_FILES[] = {
    "curr_0.svg",
    "curr_02.svg",
    "curr_1.svg",
    "curr_2.svg",
    "curr_3.svg",
    "curr_inf.svg",
};

/* Icons for weather code; when paired, first icon is night, then day */
constexpr const char* WEATHER_CODE_FILES[] = {
    "wi-night-clear.svg",
    "wi-day-sunny.svg",
    "wi-night-alt-partly-cloudy.svg",
    "wi-day-sunny-overcast.svg",
    "wi-night-alt-cloudy.svg",
    "wi-day-cloudy.svg",
    "wi-cloudy.svg",
    "wi-night-fog.svg",
    "wi-day-fog.svg",
    "wi-night-alt-sprinkle.svg",
    "wi-day-sprinkle.svg",
    "wi-night-alt-sleet.svg",
    "wi-day-sleet.svg",
    "wi-night-alt-rain.svg",
    "wi-day-rain.svg",
    "wi-night-alt-rain-mix.svg",
    "wi-day-rain-mix.svg",
    "wi-night-alt-snow.svg",
    "wi-day-snow.svg",
    "wi-snowflake-cold.svg",
    "wi-night-alt-showers.svg",
    "wi-day-showers.svg",
    "wi-night-alt-thunderstorm.svg",
    "wi-day-thunderstorm.svg",
    "wi-night-alt-sleet-storm.svg",
    "wi-day-sleet-storm.svg",
};

/* Parameter icons are ordered by the corresponding enum values. */
constexpr const char* SCALAR_PARAM_ICON_FILES[] = {
    "none.svg",
    "temperature_2m.svg",
    "wind_speed_10m.svg",
    "wind_gusts_10m.svg",
    "pressure_msl.svg",
    "cloud_cover.svg",
    "rain.svg",
    "snowfall.svg",
    "wave_height.svg",
    "wave_period.svg",
    "wind_wave_height.svg",
    "wind_wave_period.svg",
    "swell_wave_height.svg",
    "swell_wave_period.svg",
    "sea_surface_temperature.svg",
    "sea_level_height_msl.svg",
    "ocean_current_velocity.svg",
    "boat_speed.svg",
    "wind_angle.svg",
    "none.svg", // sun elevation; no icon yet
};

constexpr const char* VECTOR_PARAM_ICON_FILES[] = {
    "none.svg",
    "wind_direction_10m.svg",
    "wave_direction.svg",
    "wind_wave_direction.svg",
    "swell_wave_direction.svg",
    "ocean_current_direction.svg",
};

static_assert(std::size(SCALAR_PARAM_ICON_FILES) == (static_cast<size_t>(ScalarParam::SUN_ELEVATION) + 1));
static_assert(std::size(VECTOR_PARAM_ICON_FILES) == (static_cast<size_t>(VectorParam::OCEAN_CURRENT) + 1));


/* **************************************** */
/*              Icon Selection              */
/* **************************************** */

/* Returns index of wind icon (0 - 22) to use based on speed (kt). */
size_t GetWindIconIndex(double speed_kt)
{
    if (speed_kt < 0.5) return 0;
    if (speed_kt < 2.5) return 1;
    if (speed_kt < 7.5) return 2;
    if (speed_kt < 12.5) return 3;
    if (speed_kt < 17.5) return 4;
    if (speed_kt < 22.5) return 5;
    if (speed_kt < 27.5) return 6;
    if (speed_kt < 32.5) return 7;
    if (speed_kt < 37.5) return 8;
    if (speed_kt < 42.5) return 9;
    if (speed_kt < 47.5) return 10;
    if (speed_kt < 52.5) return 11;
    if (speed_kt < 57.5) return 12;
    if (speed_kt < 62.5) return 13;
    if (speed_kt < 67.5) return 14;
    if (speed_kt < 72.5) return 15;
    if (speed_kt < 77.5) return 16;
    if (speed_kt < 82.5) return 17;
    if (speed_kt < 87.5) return 18;
    if (speed_kt < 92.5) return 19;
    if (speed_kt < 97.5) return 20;
    if (speed_kt < 102.5) return 21;

    return 22;
}

/* Returns index of wave icon (0 - 7) to use based on wave height (m). */
size_t GetWaveIconIndex(double height_m)
{
    if (height_m < 0.5) return 0;
    if (height_m < 1.5) return 1;
    if (height_m < 2.5) return 2;
    if (height_m < 3.5) return 3;
    if (height_m < 5.0) return 4;
    if (height_m < 7.0) return 5;
    if (height_m < 9.0) return 6;

    return 7;
}

/* Returns index of current icon (0 - 5) to use based on current speed (kt). */
size_t GetCurrentIconIndex(double speed_kt)
{
    if (speed_kt < 0.1) return 0;
    if (speed_kt < 0.7) return 1;
    if (speed_kt < 1.5) return 2;
    if (speed_kt < 2.5) return 3;
    if (speed_kt < 3.5) return 4;

    return 5;
}

} // namespace


MrImgEngine::MrImgEngine() = default;

MrImgEngine::~MrImgEngine()
{
    DeleteGLTextures(m_wind_arrow_textures);
    DeleteGLTextures(m_wave_arrow_textures);
    DeleteGLTextures(m_curr_arrow_textures);
    DeleteGLTextures(m_weather_code_textures);
}

/* Inits image engine; sets plugin data directory and prepares icon set for parameters. */
void MrImgEngine::Init(const wxString& plugin_data_dir)
{
    m_plugin_data_dir = plugin_data_dir;
    PrepareParamIcons();
}


/* **************************************** */
/*          Parameter Icons                 */
/* **************************************** */

void MrImgEngine::PrepareParamIcons()
{
    wxFileName icon_dir(m_plugin_data_dir, wxEmptyString);
    icon_dir.AppendDir(wxT("data"));
    icon_dir.AppendDir(wxT("params"));

    const auto load_icon = [&icon_dir](const char* filename) {
        wxFileName file_path = icon_dir;
        file_path.SetFullName(wxString::FromUTF8(filename));

        const wxBitmapBundle icon = wxBitmapBundle::FromSVGFile(
            file_path.GetFullPath(),
            wxSize(PARAM_ICON_SIZE, PARAM_ICON_SIZE));
        if (!icon.IsOk()) {
            wxLogMessage("MeteoRewind: [IMG] ERROR: Failed to load parameter icon '%s'", file_path.GetFullPath());
        }

        return icon;
    };

    const wxBitmapBundle none_icon = load_icon("none.svg");

    m_scalar_param_icons.resize(std::size(SCALAR_PARAM_ICON_FILES));
    m_scalar_param_icons[0] = none_icon;
    for (size_t i = 1; i < std::size(SCALAR_PARAM_ICON_FILES); i++) {
        m_scalar_param_icons[i] = load_icon(SCALAR_PARAM_ICON_FILES[i]);
    }

    m_vector_param_icons.resize(std::size(VECTOR_PARAM_ICON_FILES));
    m_vector_param_icons[0] = none_icon;
    for (size_t i = 1; i < std::size(VECTOR_PARAM_ICON_FILES); i++) {
        m_vector_param_icons[i] = load_icon(VECTOR_PARAM_ICON_FILES[i]);
    }

    m_weather_code_param_icon = load_icon("weather_code.svg");
}


/* **************************************** */
/*              Icon Selection              */
/* **************************************** */

/* Maps vector parameter and value to an icon index. */
bool MrImgEngine::TryGetVectorIconIndex(VectorParam param, double value, int& out_idx)
{
    out_idx = -1;
    if (!std::isfinite(value)) return false;

    switch (param) {
        case VectorParam::WIND:
            out_idx = static_cast<int>(GetWindIconIndex(value));
            break;

        case VectorParam::WAVE:
        case VectorParam::WIND_WAVE:
        case VectorParam::SWELL:
            out_idx = static_cast<int>(GetWaveIconIndex(value));
            break;

        case VectorParam::OCEAN_CURRENT:
            out_idx = static_cast<int>(GetCurrentIconIndex(value));
            break;

        default:
            return false;
    }

    return true;
}

/* Maps Open-Meteo weather code and daylight state to a weather icon index. */
bool MrImgEngine::TryGetWeatherCodeIconIndex(int weather_code, bool is_day, int& out_idx)
{
    out_idx = -1;
    // night variants come first in the icon table, day variants follow
    const int day_offset = (is_day) ? 1 : 0;

    switch (weather_code) {
        case 0:  out_idx = 0 + day_offset; break;
        case 1:  out_idx = 2 + day_offset; break;
        case 2:  out_idx = 4 + day_offset; break;
        case 3:  out_idx = 6; break;
        case 45:
        case 48: out_idx = 7 + day_offset; break;
        case 51:
        case 53:
        case 55: out_idx = 9 + day_offset; break;
        case 56:
        case 57: out_idx = 11 + day_offset; break;
        case 61:
        case 63:
        case 65: out_idx = 13 + day_offset; break;
        case 66:
        case 67: out_idx = 15 + day_offset; break;
        case 71:
        case 73:
        case 75: out_idx = 17 + day_offset; break;
        case 77: out_idx = 19; break;
        case 80:
        case 81:
        case 82: out_idx = 20 + day_offset; break;
        case 85:
        case 86: out_idx = 17 + day_offset; break;
        case 95: out_idx = 22 + day_offset; break;
        case 96:
        case 99: out_idx = 24 + day_offset; break;
        default:
            return false;
    }

    return true;
}


/* **************************************** */
/*            OpenGL Textures               */
/* **************************************** */

bool MrImgEngine::AreTexturesValid() const
{
    return m_are_textures_valid;
}

void MrImgEngine::InvalidateTextures()
{
    m_are_textures_valid = false;
}

/* Loads an SVG file and creates an OpenGL texture.

Takes:
    - `file_path` - path to the SVG file
    - `size` - size of the texture in pixels (width and height)

Returns:
    - `texture` - OpenGL texture ID
*/
unsigned int MrImgEngine::CreateGLTextureFromSVG(const wxString& file_path, int size)
{
    // rasterize SVG from file
    const wxBitmap bitmap = GetBitmapFromSVGFile(file_path, size, size);
    if (!bitmap.IsOk()) {
        wxLogMessage("MeteoRewind: [IMG] ERROR: Failed to load SVG texture '%s'", file_path);
        return 0;
    }

    // check image transparency
    const wxImage img = bitmap.ConvertToImage();
    if ((!img.IsOk()) || (!img.HasAlpha())) {
        wxLogMessage("MeteoRewind: [IMG] ERROR: SVG texture has no transparency '%s'", file_path);
        return 0;
    }

    // get opacity mask from image
    const unsigned char* opacity = img.GetAlpha();

    // create OpenGL texture
    unsigned int texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLint unpack_alignment = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack_alignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, size, size, 0, GL_ALPHA, GL_UNSIGNED_BYTE, opacity);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack_alignment);

    return texture;
}

/* Deletes OpenGL textures.

Takes:
    - `textures` - vector of OpenGL texture IDs to delete
*/
void MrImgEngine::DeleteGLTextures(std::vector<unsigned int>& textures)
{
    if (textures.empty()) return;

    glDeleteTextures(static_cast<GLsizei>(textures.size()), textures.data());
    textures.clear();
}

/* Loads SVG files and creates OpenGL textures.

    Takes:
    - `files` - array of SVG file names
    - `file_count` - number of files in array
    - `dir_name` - name of the directory of SVG files
    - `texture_size` - size used to rasterize SVG files
    - `textures` - vector to store the created OpenGL texture IDs

    Updates:
    - `textures` - vector for OpenGL texture IDs
*/
void MrImgEngine::CreateGLTextures(const char* const files[], size_t file_count, const wxString& dir_name, int texture_size, std::vector<unsigned int>& textures)
{
    // skip if textures already fully loaded
    if (textures.size() == file_count) return;

    // prepare for loading new textures
    DeleteGLTextures(textures);
    textures.reserve(file_count);

    // locate directory of SVG set
    wxFileName texture_dir(m_plugin_data_dir, wxEmptyString);
    texture_dir.AppendDir(wxT("data"));
    texture_dir.AppendDir(dir_name);

    // create OpenGL textures for all SVGs
    for (size_t i = 0; i < file_count; i++) {
        wxFileName file_path = texture_dir;
        file_path.SetFullName(wxString::FromUTF8(files[i]));

        const unsigned int texture = CreateGLTextureFromSVG(file_path.GetFullPath(), texture_size);
        if (texture == 0) {
            DeleteGLTextures(textures);
            return;
        }

        textures.push_back(texture);
    }
}

/* Prepares all textures for the requested image size. */
void MrImgEngine::PrepareTextures(int img_size)
{
    DeleteGLTextures(m_wind_arrow_textures);
    DeleteGLTextures(m_wave_arrow_textures);
    DeleteGLTextures(m_curr_arrow_textures);
    DeleteGLTextures(m_weather_code_textures);

    CreateGLTextures(WIND_ARROW_FILES, std::size(WIND_ARROW_FILES), wxT("wind"), img_size, m_wind_arrow_textures);
    CreateGLTextures(WAVE_ARROW_FILES, std::size(WAVE_ARROW_FILES), wxT("wave"), img_size, m_wave_arrow_textures);
    CreateGLTextures(CURR_ARROW_FILES, std::size(CURR_ARROW_FILES), wxT("current"), img_size, m_curr_arrow_textures);
    CreateGLTextures(WEATHER_CODE_FILES, std::size(WEATHER_CODE_FILES), wxT("weather_code"), img_size, m_weather_code_textures);

    m_are_textures_valid = true;
}


/* **************************************** */
/*         Device Context Bitmaps           */
/* **************************************** */

bool MrImgEngine::AreBitmapsValid() const
{
    return m_are_bitmaps_valid;
}

void MrImgEngine::InvalidateBitmaps()
{
    m_are_bitmaps_valid = false;
}

/* Loads SVG files and creates device context bitmaps. */
void MrImgEngine::CreateDCBitmaps(const char* const files[], size_t file_count, const wxString& dir_name, int bitmap_size, std::vector<wxBitmap>& bitmaps)
{
    wxFileName bitmap_dir(m_plugin_data_dir, wxEmptyString);
    bitmap_dir.AppendDir(wxT("data"));
    bitmap_dir.AppendDir(dir_name);

    std::vector<wxBitmap> loaded;
    loaded.reserve(file_count);

    for (size_t i = 0; i < file_count; i++) {
        wxFileName file_path = bitmap_dir;
        file_path.SetFullName(wxString::FromUTF8(files[i]));

        const wxBitmap bitmap = GetBitmapFromSVGFile(file_path.GetFullPath(), bitmap_size, bitmap_size);
        if (!bitmap.IsOk()) {
            wxLogMessage("MeteoRewind: [IMG] ERROR: Failed to load SVG bitmap '%s'", file_path.GetFullPath());
            bitmaps.clear();
            return;
        }

        loaded.push_back(bitmap);
    }

    bitmaps.swap(loaded);
}

/* Prepares all device context bitmaps for the requested image size. */
void MrImgEngine::PrepareBitmaps(int img_size)
{
    CreateDCBitmaps(WIND_ARROW_FILES, std::size(WIND_ARROW_FILES), wxT("wind"), img_size, m_wind_arrow_bitmaps);
    CreateDCBitmaps(WAVE_ARROW_FILES, std::size(WAVE_ARROW_FILES), wxT("wave"), img_size, m_wave_arrow_bitmaps);
    CreateDCBitmaps(CURR_ARROW_FILES, std::size(CURR_ARROW_FILES), wxT("current"), img_size, m_curr_arrow_bitmaps);
    CreateDCBitmaps(WEATHER_CODE_FILES, std::size(WEATHER_CODE_FILES), wxT("weather_code"), img_size, m_weather_code_bitmaps);

    m_are_bitmaps_valid = true;
}


/* **************************************** */
/*             Prepared Images              */
/* **************************************** */

const std::vector<unsigned int>& MrImgEngine::GetVectorTextures(VectorParam param) const
{
    switch (param) {
        case VectorParam::WIND:
            return m_wind_arrow_textures;

        case VectorParam::WAVE:
        case VectorParam::WIND_WAVE:
        case VectorParam::SWELL:
            return m_wave_arrow_textures;

        case VectorParam::OCEAN_CURRENT:
            return m_curr_arrow_textures;

        default: {
            static const std::vector<unsigned int> empty;
            return empty;
        }
    }
}

const std::vector<unsigned int>& MrImgEngine::GetWeatherCodeTextures() const
{
    return m_weather_code_textures;
}

const std::vector<wxBitmap>& MrImgEngine::GetVectorBitmaps(VectorParam param) const
{
    switch (param) {
        case VectorParam::WIND:
            return m_wind_arrow_bitmaps;

        case VectorParam::WAVE:
        case VectorParam::WIND_WAVE:
        case VectorParam::SWELL:
            return m_wave_arrow_bitmaps;

        case VectorParam::OCEAN_CURRENT:
            return m_curr_arrow_bitmaps;

        default: {
            static const std::vector<wxBitmap> empty;
            return empty;
        }
    }
}

const std::vector<wxBitmap>& MrImgEngine::GetWeatherCodeBitmaps() const
{
    return m_weather_code_bitmaps;
}

const wxBitmapBundle& MrImgEngine::GetParamIcon(ScalarParam param) const
{
    return m_scalar_param_icons[static_cast<size_t>(param)];
}

const wxBitmapBundle& MrImgEngine::GetParamIcon(VectorParam param) const
{
    return m_vector_param_icons[static_cast<size_t>(param)];
}

const wxBitmapBundle& MrImgEngine::GetWeatherCodeParamIcon() const
{
    return m_weather_code_param_icon;
}
