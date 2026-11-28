#ifndef MR_VIS_ENGINE_H
#define MR_VIS_ENGINE_H

#include <optional>
#include <vector>

#include <wx/bitmap.h>
#include <wx/gdicmn.h>

#include "TexFont.h"

#include "mr_types.h"

class MrImgEngine;
class MrModel;
class MrSettings;
class PlugIn_ViewPort;
class wxDC;

class MrVisEngine {
public:
    MrVisEngine(const MrModel& model, MrImgEngine& img_engine, const MrSettings& settings);
    ~MrVisEngine();

    /* **************************************** */
    /*              Data Lifecycle              */
    /* **************************************** */
    void ResetVisData();

    void InvalidateWeather();
    void InvalidateParams(const VisParams& prev, const VisParams& curr);
    void InvalidateViewport();
    void InvalidateSelection();

    bool ScaleLevelChanged(float prev_scale, float curr_scale) const;

    /* **************************************** */
    /*               Interaction                */
    /* **************************************** */
    std::optional<PointIndex> HitTestPoint(const wxPoint& cursor, double gui_scale) const;
    bool SetHoveredPoint(const std::optional<PointIndex>& point);

private:

    /* **************************************** */
    /*             Data Preparation             */
    /* **************************************** */
    void UpdateVisData(PlugIn_ViewPort& vp, const Track& track, const Weather& weather, const VisParams& params, bool is_progress, float obj_scale);

    void PrepareScalarData(const Track& track, const Weather& weather, const VisParams& params);
    void PrepareVectorData(const Track& track, const Weather& weather, const VisParams& params);
    void PrepareSymbolData(const Track& track, const Weather& weather, const VisParams& params);
    void PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);
    void PrepareSelection(const VisParams& params, float chart_scale, float obj_scale);

    /* **************************************** */
    /*                Rendering                 */
    /* **************************************** */
    void RenderProgressGL(const Track& track, const Weather& weather, float gl_vis_width) const;
    void RenderProgressDC(wxDC& dc, const Track& track, const Weather& weather, int vis_width) const;

    void RenderHoveredPointGL(float obj_scale) const;
    void RenderHoveredPointDC(wxDC& dc, float obj_scale) const;

    void DrawTrackMarkersGL(const Track& track, float track_width) const;
    void DrawTrackMarkersDC(wxDC& dc, const Track& track, int track_width) const;

    void RenderScalarsGL(const std::array<ScalarParam, 2>& scalars, size_t scalar_count, float scalar_offset, float gl_vis_width, float gl_und_width) const;
    void RenderScalarsDC(wxDC& dc, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, double scalar_offset, int vis_width) const;

    void RenderVectorsGL(VectorParam param, const std::vector<unsigned int>& textures, double track_half_width, float obj_scale) const;
    void RenderVectorFallbackGL(VectorParam param, double track_half_width, float obj_scale) const;
    void RenderVectorsDC(wxDC& dc, VectorParam param, const std::vector<wxBitmap>& bitmaps, double track_half_width, float obj_scale) const;
    void RenderVectorFallbackDC(wxDC& dc, VectorParam param, double track_half_width, float obj_scale) const;

    void RenderSymbolGL(const std::vector<unsigned int>& textures, double track_half_width, double normal_sign, float obj_scale) const;
    void RenderSymbolDC(wxDC& dc, const std::vector<wxBitmap>& bitmaps, double track_half_width, double normal_sign, float obj_scale) const;

    void RenderLegendGL(const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals, double gui_scale);
    void RenderLegendDC(wxDC& dc, const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals, double gui_scale);

public:

    /* **************************************** */
    /*              Main Renderers              */
    /* **************************************** */
    void RenderTrackGL(PlugIn_ViewPort& vp, float obj_scale, double gui_scale, bool is_fetching);
    void RenderTrackDC(wxDC& dc, PlugIn_ViewPort& vp, float obj_scale, double gui_scale, bool is_fetching);

private:
    // Plugin data model used by the main renderers
    const MrModel& m_model;

    // Image resources used by the main renderers
    MrImgEngine& m_img_engine;

    // Current user settings used for presentation
    const MrSettings& m_settings;

    // Main vis data structure for rendering
    VisData m_vis_data;

    // Current hover state
    std::optional<PointIndex> m_hovered_point;

    // Flag triggers for data preparation; each flag indicates which part of vis data is outdated
    bool m_is_scalar_valid = false;    // scalar params, weather
    bool m_is_vector_valid = false;    // vector param, weather
    bool m_is_symbol_valid = false;    // weather code, weather
    bool m_is_viewport_valid = false;  // viewport, need for normals
    bool m_is_selection_valid = false; // vector, symbol, chart scale, object scale, zoom end

    // OpenGL font renderer for legend
    TexFontPI m_gl_font;
};

#endif // MR_VIS_ENGINE_H
