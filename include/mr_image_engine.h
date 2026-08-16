#ifndef MR_IMAGE_ENGINE_H
#define MR_IMAGE_ENGINE_H

#include "mr_types.h"

#include <cstddef>
#include <wx/bitmap.h>
#include <wx/string.h>

#include <vector>

class MrImageEngine {
public:
    MrImageEngine();
    ~MrImageEngine();

    void Init(const wxString& plugin_data_dir);

    /* **************************************** */
    /*              Icon Selection              */
    /* **************************************** */
    static bool TryGetVectorIconIndex(VectorParam param, double value, int& out_idx);
    static bool TryGetWeatherCodeIconIndex(int weather_code, int is_day, int& out_idx);

    /* **************************************** */
    /*            OpenGL Textures               */
    /* **************************************** */
    bool AreTexturesValid() const;
    void InvalidateTextures();
    void PrepareTextures(int image_size);

    /* **************************************** */
    /*         Device Context Bitmaps           */
    /* **************************************** */
    bool AreBitmapsValid() const;
    void InvalidateBitmaps();
    void PrepareBitmaps(int image_size);

    /* **************************************** */
    /*             Prepared Images              */
    /* **************************************** */
    const std::vector<unsigned int>& GetVectorTextures(VectorParam param) const;
    const std::vector<unsigned int>& GetWeatherCodeTextures() const;
    const std::vector<wxBitmap>& GetWeatherCodeBitmaps() const;

private:
    unsigned int CreateGLTextureFromSVG(const wxString& file_path, int size);
    void DeleteGLTextures(std::vector<unsigned int>& textures);
    void CreateGLTextures(const char* const files[], size_t file_count, const wxString& dir_name, int texture_size, std::vector<unsigned int>& textures);

    wxString m_plugin_data_dir;

    bool m_are_textures_valid = false;
    bool m_are_bitmaps_valid = false;

    std::vector<unsigned int> m_wind_arrow_textures;
    std::vector<unsigned int> m_wave_arrow_textures;
    std::vector<unsigned int> m_curr_arrow_textures;
    std::vector<unsigned int> m_weather_code_textures;

    std::vector<wxBitmap> m_weather_code_bitmaps;
};

#endif // MR_IMAGE_ENGINE_H
