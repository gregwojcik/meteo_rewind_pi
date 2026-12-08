#ifndef MR_IMG_ENGINE_H
#define MR_IMG_ENGINE_H

#include <cstddef>
#include <vector>

#include <wx/bitmap.h>
#include <wx/bmpbndl.h>
#include <wx/string.h>

#include "mr_types.h"

class MrImgEngine {
public:
    MrImgEngine();
    ~MrImgEngine();

    void Init(const wxString& plugin_data_dir);

    /* **************************************** */
    /*              Icon Selection              */
    /* **************************************** */
    static bool TryGetVectorIconIndex(VectorParam param, double value, int& out_idx);
    static bool TryGetWeatherCodeIconIndex(int weather_code, bool is_day, int& out_idx);

    /* **************************************** */
    /*            OpenGL Textures               */
    /* **************************************** */
    bool AreTexturesValid() const;
    void InvalidateTextures();
    void PrepareTextures(int img_size);

    /* **************************************** */
    /*         Device Context Bitmaps           */
    /* **************************************** */
    bool AreBitmapsValid() const;
    void InvalidateBitmaps();
    void PrepareBitmaps(int img_size);

    /* **************************************** */
    /*             Prepared Images              */
    /* **************************************** */
    const std::vector<unsigned int>& GetVectorTextures(VectorParam param) const;
    const std::vector<unsigned int>& GetWeatherCodeTextures() const;
    const std::vector<wxBitmap>& GetVectorBitmaps(VectorParam param) const;
    const std::vector<wxBitmap>& GetWeatherCodeBitmaps() const;
    const wxBitmapBundle& GetParamIcon(ScalarParam param) const;
    const wxBitmapBundle& GetParamIcon(VectorParam param) const;
    const wxBitmapBundle& GetWeatherCodeParamIcon() const;

private:
    void PrepareParamIcons();

    unsigned int CreateGLTextureFromSVG(const wxString& file_path, int size);
    void DeleteGLTextures(std::vector<unsigned int>& textures);
    void CreateGLTextures(const char* const files[], size_t file_count, const wxString& dir_name, int texture_size, std::vector<unsigned int>& textures);
    void CreateDCBitmaps(const char* const files[], size_t file_count, const wxString& dir_name, int bitmap_size, std::vector<wxBitmap>& bitmaps);

    wxString m_plugin_data_dir;

    // data validity flags
    bool m_are_textures_valid = false;
    bool m_are_bitmaps_valid = false;

    // containers for OpenGL textures
    std::vector<unsigned int> m_wind_arrow_textures;
    std::vector<unsigned int> m_wave_arrow_textures;
    std::vector<unsigned int> m_curr_arrow_textures;
    std::vector<unsigned int> m_weather_code_textures;

    // containers for device context bitmaps
    std::vector<wxBitmap> m_wind_arrow_bitmaps;
    std::vector<wxBitmap> m_wave_arrow_bitmaps;
    std::vector<wxBitmap> m_curr_arrow_bitmaps;
    std::vector<wxBitmap> m_weather_code_bitmaps;

    std::vector<wxBitmapBundle> m_scalar_param_icons;
    std::vector<wxBitmapBundle> m_vector_param_icons;
    wxBitmapBundle m_weather_code_param_icon;
};

#endif // MR_IMG_ENGINE_H
